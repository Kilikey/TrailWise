#include "service/AppService.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <random>

#include "algo/TopK.h"
#include "algo/Tsp.h"
#include "algo/TimeRoute.h"
#include "core/Sha256.h"

namespace ds {

const char* AppService::catName(int cat) { return ds::categoryName(cat); }

const char* AppService::modeName(int mode) {
    switch (mode) {
        case 1: return "自行车";
        case 2: return "电瓶车";
        case 3: return "混合";
        default: return "步行";
    }
}

namespace {

std::uint8_t maskOfMode(int mode) {
    switch (mode) {
        case 1: return kBike;
        case 2: return kShuttle;
        default: return kWalk;
    }
}

std::string trimCopy(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

long long nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

std::string randomSaltHex() {
    std::random_device rd;
    const auto seed = static_cast<unsigned long long>(rd()) ^
                      static_cast<unsigned long long>(
                          std::chrono::high_resolution_clock::now().time_since_epoch().count());
    std::mt19937_64 gen(seed);
    static const char* kHex = "0123456789abcdef";
    std::string s;
    s.reserve(16);
    for (int i = 0; i < 16; ++i) s.push_back(kHex[gen() & 0x0fu]);
    return s;
}

std::string interestsToText(int mask) {
    std::string out;
    for (int b = 0; b < kInterestCount; ++b) {
        if ((mask & (1 << b)) == 0) continue;
        if (!out.empty()) out.push_back(';');
        out += interestName(b);
    }
    return out;
}

}  // namespace

bool AppService::load(const std::string& dir, std::string* err) {
    dataDir_.clear();
    userIndex_.clear();
    loginStates_.clear();
    const bool ok = store_.load(dir, err);
    if (ok) {
        dataDir_ = dir;
        buildIndexes();
        buildUserIndex();
    }
    return ok;
}

void AppService::buildIndexes() {
    indexes_.clear();
    indexes_.reserve(store_.scenes().size());
    for (const SceneData& sc : store_.scenes()) {
        SceneIndex idx;
        idx.build(sc);
        indexes_.push_back(std::move(idx));
    }
    recommendCache_.clear();
    recommendCache_.resize(store_.scenes().size());
    heatVersion_.clear();
    heatVersion_.resize(store_.scenes().size(), 0);
}

void AppService::buildUserIndex() {
    userIndex_.clear();
    for (std::size_t i = 0; i < store_.users().size(); ++i) {
        userIndex_[store_.users()[i].name] = static_cast<int>(i);
    }
}

void AppService::search(int sceneIndex, const std::string& query, int cat, int k,
                        Vector<int>& outPoiIds) const {
    searchSort(sceneIndex, query, cat, 0, k, outPoiIds);
}

void AppService::searchSort(int sceneIndex, const std::string& query, int cat, int sortKey, int k,
                            Vector<int>& outPoiIds) const {
    outPoiIds.clear();
    if (sceneIndex < 0 || sceneIndex >= static_cast<int>(indexes_.size())) return;
    indexes_[static_cast<std::size_t>(sceneIndex)].query(query, cat, k, sortKey, outPoiIds);
}

void AppService::nearby(int sceneIndex, int centerNode, double radius, int k,
                        Vector<NearbyHit>& out) const {
    nearby(sceneIndex, centerNode, radius, k, 0, out);
}

void AppService::nearby(int sceneIndex, int centerNode, double radius, int k, int cat,
                        Vector<NearbyHit>& out) const {
    out.clear();
    if (sceneIndex < 0 || sceneIndex >= sceneCount()) return;
    const SceneData& sc = scene(sceneIndex);

    const NearbyResult nr = ds::nearby(sc.graph, centerNode, radius, kWalk);

    // 顶点 -> 最近距离（只在本次调用内使用）
    Vector<double> nodeDist;
    nodeDist.resize(static_cast<std::size_t>(sc.graph.nodeCount()), 1e18);
    for (std::size_t i = 0; i < nr.nodes.size(); ++i) {
        if (nr.dist[i] < nodeDist[nr.nodes[i]]) nodeDist[nr.nodes[i]] = nr.dist[i];
    }

    Vector<NearbyHit> hits;
    for (std::size_t i = 0; i < sc.pois.size(); ++i) {
        const Poi& p = sc.pois[i];
        if (p.nodeId < 0 || p.nodeId >= sc.graph.nodeCount()) continue;
        if (cat == 0) {
            // 不指定类别时只列服务设施；显式查类别时也允许 1–4 类建筑
            if (p.cat >= 1 && p.cat <= 4) continue;
        } else if (p.cat != cat) {
            continue;
        }
        const double d = nodeDist[p.nodeId];
        if (d < 1e17) hits.push_back({static_cast<int>(i), d});
    }

    auto score = [](const NearbyHit& h) { return -h.dist; };  // 距离越小分越高
    Vector<NearbyHit> picked;
    topK(hits, k, score, picked);
    out = picked;
}

void AppService::recommend(int sceneIndex, int userIndex, int k, Vector<int>& outPoiIds) const {
    outPoiIds.clear();
    if (userIndex < 0 || userIndex >= userCount()) return;
    recommendByMask(sceneIndex, store_.users()[static_cast<std::size_t>(userIndex)].interests, 0, k,
                    outPoiIds);
}

void AppService::recommendByMask(int sceneIndex, int interestMask, int catFilter, int k,
                                 Vector<int>& outPoiIds) const {
    outPoiIds.clear();
    if (sceneIndex < 0 || sceneIndex >= sceneCount() || k <= 0) return;

    const int mask = interestMask & ((1 << kInterestCount) - 1);
    const int cat = (catFilter >= 1 && catFilter <= SceneIndex::kMaxCat) ? catFilter : 0;
    const int version = heatVersion_[static_cast<std::size_t>(sceneIndex)];

    // 推荐缓存：同一场景下 (mask, cat, k, 热度版本) 相同就直接返回；
    // bumpHeat 会递增版本号，下一次调用才重算（惰性重算，避免每次查询都全量扫描）。
    RecommendCache& cache = recommendCache_[static_cast<std::size_t>(sceneIndex)];
    if (cache.valid && cache.version == version && cache.mask == mask && cache.cat == cat &&
        cache.k == k) {
        outPoiIds = cache.ids;
        return;
    }

    Bitmap cand;
    indexes_[static_cast<std::size_t>(sceneIndex)].interestCandidates(mask, cat, cand);
    if (cand.count() > 0) {
        const SceneData& sc = scene(sceneIndex);
        struct Item {
            int id;
            double score;
        };
        Vector<Item> items;
        items.reserve(cand.count());
        cand.forEachSet([&sc, &items](std::size_t i) {
            const Poi& p = sc.pois[i];
            const double score = p.rating * 100.0 + std::log10(p.heat + 1.0) * 40.0;
            items.push_back({static_cast<int>(i), score});
        });
        auto key = [](const Item& it) { return it.score; };
        Vector<Item> top;
        topK(items, k, key, top);
        outPoiIds.reserve(top.size());
        for (const Item& it : top) outPoiIds.push_back(it.id);
    }

    cache.valid = true;
    cache.version = version;
    cache.mask = mask;
    cache.cat = cat;
    cache.k = k;
    cache.ids = outPoiIds;
}

void AppService::bumpHeat(int sceneIndex, int poiIndex, double delta) {
    if (sceneIndex < 0 || sceneIndex >= sceneCount()) return;
    if (poiIndex < 0 || poiIndex >= static_cast<int>(store_.scenes()[static_cast<std::size_t>(sceneIndex)].pois.size())) return;
    Poi& p = store_.scenes()[static_cast<std::size_t>(sceneIndex)].pois[static_cast<std::size_t>(poiIndex)];
    p.heat = std::max(0.0, p.heat + delta);
    if (sceneIndex < static_cast<int>(heatVersion_.size())) {
        ++heatVersion_[static_cast<std::size_t>(sceneIndex)];
    }
}

int AppService::login(const std::string& rawName, const std::string& password, std::string* err) {
    if (err) err->clear();
    const std::string name = trimCopy(rawName);
    if (name.empty() || password.empty()) {
        if (err) *err = "请输入用户名和密码";
        return -1;
    }
    const int* idxPtr = userIndex_.find(name);
    if (!idxPtr) {
        if (err) *err = "用户名或密码错误";
        return -1;
    }
    const int idx = *idxPtr;
    const User& u = store_.users()[static_cast<std::size_t>(idx)];

    LoginState& st = loginStates_[name];
    const long long now = nowMs();
    if (st.lockUntilMs > now) {
        const long long remain = (st.lockUntilMs - now + 999) / 1000;
        if (err) *err = "尝试次数过多，请 " + std::to_string(remain) + " 秒后再试";
        return -1;
    }
    if (st.lockUntilMs != 0 && st.lockUntilMs <= now) {
        st.fails = 0;
        st.lockUntilMs = 0;
    }

    if (sha256Hex(u.salt + password) != u.hash) {
        ++st.fails;
        if (st.fails >= kMaxLoginAttempts) {
            st.fails = 0;
            st.lockUntilMs = now + static_cast<long long>(kLoginLockSeconds) * 1000LL;
            if (err) *err = "尝试次数过多，请 " + std::to_string(kLoginLockSeconds) + " 秒后再试";
        } else if (err) {
            *err = "用户名或密码错误";
        }
        return -1;
    }

    st.fails = 0;
    st.lockUntilMs = 0;
    return idx;
}

bool AppService::appendUserRow(const User& u, std::string* err) const {
    if (dataDir_.empty()) {
        if (err) *err = "用户数据目录未加载";
        return false;
    }
    const std::string path = dataDir_ + "/users.csv";
    bool newFile = true;
    bool needNewline = false;
    {
        std::ifstream in(path, std::ios::binary);
        if (in) {
            in.seekg(0, std::ios::end);
            const std::streamoff sz = in.tellg();
            newFile = sz <= 0;
            if (!newFile) {
                in.seekg(-1, std::ios::end);
                char last = 0;
                in.get(last);
                needNewline = last != '\n';
            }
        }
    }
    std::ofstream out(path, std::ios::binary | std::ios::app);
    if (!out) {
        if (err) *err = "无法写入 users.csv";
        return false;
    }
    if (newFile) out << "id,name,salt,hash,interests,role\n";
    else if (needNewline) out << "\n";
    out << u.id << ',' << u.name << ',' << u.salt << ',' << u.hash << ','
        << interestsToText(u.interests) << ',' << u.role << '\n';
    out.flush();
    if (!out) {
        if (err) *err = "写入 users.csv 失败";
        return false;
    }
    return true;
}

int AppService::registerUser(const std::string& rawName, const std::string& password, int interests,
                             std::string* err) {
    if (err) err->clear();
    const std::string name = trimCopy(rawName);
    if (name.empty()) {
        if (err) *err = "用户名不能为空";
        return -1;
    }
    if (name.size() > 60) {
        if (err) *err = "用户名过长";
        return -1;
    }
    for (char c : name) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            if (err) *err = "用户名不能包含逗号、引号或换行";
            return -1;
        }
    }
    if (userIndex_.contains(name)) {
        if (err) *err = "用户名已存在";
        return -1;
    }
    if (password.size() < 6) {
        if (err) *err = "密码至少 6 位";
        return -1;
    }
    if (dataDir_.empty()) {
        if (err) *err = "用户数据目录未加载";
        return -1;
    }
    const int mask = (interests < 0 ? 0 : interests) & ((1 << kInterestCount) - 1);
    int newId = 1;
    for (const User& u : store_.users()) {
        if (u.id >= newId) newId = u.id + 1;
    }

    User u;
    u.id = newId;
    u.name = name;
    u.salt = randomSaltHex();
    u.hash = sha256Hex(u.salt + password);
    u.interests = mask;
    u.role = "user";
    if (!appendUserRow(u, err)) return -1;

    store_.users().push_back(u);
    const int idx = userCount() - 1;
    userIndex_[name] = idx;
    return idx;
}

int AppService::categoryForName(const std::string& name) {
    if (name.empty()) return 0;
    for (int c = 1; c <= 22; ++c) {
        if (std::string(categoryName(c)) == name) return c;
    }
    for (int c = 1; c <= 22; ++c) {
        const std::string cn = categoryName(c);
        if (cn.size() >= name.size() && cn.compare(0, name.size(), name) == 0) return c;
    }
    return 0;
}

RouteResult AppService::route(int sceneIndex, int fromNode, int toNode, int mode, bool byTime) const {
    if (sceneIndex < 0 || sceneIndex >= sceneCount()) return RouteResult{};
    const SceneData& sc = scene(sceneIndex);
    return ds::route(sc.graph, fromNode, toNode, maskOfMode(mode), byTime);
}

RouteResult AppService::routeTime(int sceneIndex, int fromNode, int toNode, int mode,
                                  int departSlice) const {
    RouteResult empty;
    if (sceneIndex < 0 || sceneIndex >= sceneCount()) return empty;
    if (mode < 0 || mode > 3) return empty;
    const SceneData& sc = scene(sceneIndex);
    if (mode == 3) {
        // 站点：乘车点 POI（cat=17）最近的道路顶点
        Vector<unsigned char> isStation;
        isStation.resize(static_cast<std::size_t>(sc.graph.nodeCount()), 0);
        for (const Poi& p : sc.pois) {
            if (p.cat == 17 && p.nodeId >= 0 && p.nodeId < sc.graph.nodeCount()) {
                isStation[static_cast<std::size_t>(p.nodeId)] = 1;
            }
        }
        return ds::routeMixed(sc.graph, fromNode, toNode, departSlice, sc.congestion, isStation);
    }
    return ds::routeTime(sc.graph, fromNode, toNode, mode, departSlice, sc.congestion);
}

TourResult AppService::tour(int sceneIndex, int fromNode, const Vector<int>& targets, int mode,
                            int departSlice, int algorithm) const {
    TourResult res;
    if (sceneIndex < 0 || sceneIndex >= sceneCount()) {
        res.error = "场景下标越界";
        return res;
    }
    if (mode < 0 || mode > 3) {
        res.error = "交通方式无效";
        return res;
    }
    if (algorithm < kTourAuto || algorithm > kTourNN2Opt) {
        res.error = "TSP 算法无效";
        return res;
    }
    const SceneData& sc = scene(sceneIndex);
    if (fromNode < 0 || fromNode >= sc.graph.nodeCount()) {
        res.error = "起点无效";
        return res;
    }
    if (targets.empty()) {
        res.error = "请至少选择一个目标地点";
        return res;
    }
    if (targets.size() > 18) {
        res.error = "目标地点过多（最多 18 个）";
        return res;
    }

    const int k = static_cast<int>(targets.size());
    if (algorithm == kTourBrute && k > 8) {
        res.error = "全排列仅支持 ≤ 8 个目标";
        return res;
    }
    if (algorithm == kTourHeldKarp && k > 14) {
        res.error = "Held-Karp 仅支持 ≤ 14 个目标";
        return res;
    }
    if (algorithm == kTourBranchBound && k > 18) {
        res.error = "分支限界仅支持 ≤ 18 个目标";
        return res;
    }
    Vector<int> nodes;
    nodes.reserve(static_cast<std::size_t>(k + 1));
    nodes.push_back(fromNode);
    for (std::size_t i = 0; i < targets.size(); ++i) {
        const int t = targets[i];
        if (t < 0 || t >= static_cast<int>(sc.pois.size())) {
            res.error = "目标地点下标无效";
            return res;
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (targets[j] == t) {
                res.error = "目标地点重复";
                return res;
            }
        }
        const int nd = sc.pois[static_cast<std::size_t>(t)].nodeId;
        if (nd < 0 || nd >= sc.graph.nodeCount()) {
            res.error = "目标地点不可达（没有吸附道路节点）";
            return res;
        }
        nodes.push_back(nd);
    }

    const int n = k + 1;
    Vector<double> cost;
    cost.resize(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), 0.0);
    Vector<RouteResult> legs;
    legs.resize(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            RouteResult r = routeTime(sceneIndex, nodes[static_cast<std::size_t>(i)],
                                      nodes[static_cast<std::size_t>(j)], mode, departSlice);
            if (!r.ok) {
                res.error = "存在不可达路段，请更换交通方式或减少目标";
                return res;
            }
            cost[static_cast<std::size_t>(i) * static_cast<std::size_t>(n) +
                 static_cast<std::size_t>(j)] = r.time;
            legs[static_cast<std::size_t>(i) * static_cast<std::size_t>(n) +
                 static_cast<std::size_t>(j)] = r;
        }
    }

    TspResult tsp = tspSolve(cost, n, algorithm);
    if (!tsp.error.empty()) {
        res.error = tsp.error;
        return res;
    }
    if (static_cast<int>(tsp.order.size()) != k) {
        res.error = "TSP 未给出完整访问顺序";
        return res;
    }

    // gap：精确算法为 0；近似算法在 k≤14 时对比 Held-Karp 最优值，否则对比下界
    double refCost = 0.0;
    bool refOptimal = false;
    double gap = 0.0;
    if (tsp.exact) {
        refCost = tsp.cost;
        refOptimal = true;
        gap = 0.0;
    } else if (tsp.algorithm == kTourNN2Opt) {
        if (k <= 14) {
            const TspResult opt = tspSolve(cost, n, kTourHeldKarp);
            if (opt.error.empty()) {
                refCost = opt.cost;
                refOptimal = true;
            } else {
                refCost = tspLowerBound(cost, n);
                refOptimal = false;
            }
        } else {
            refCost = tspLowerBound(cost, n);
            refOptimal = false;
        }
        gap = refCost > 1e-9 ? (tsp.cost - refCost) / refCost : 0.0;
        if (gap < 0.0) gap = 0.0;
    } else {
        // 分支限界被节点上限截断：返回当前最好解，gap 相对下界
        refCost = tspLowerBound(cost, n);
        refOptimal = false;
        gap = refCost > 1e-9 ? (tsp.cost - refCost) / refCost : 0.0;
        if (gap < 0.0) gap = 0.0;
    }

    res.ok = true;
    res.algorithm = tsp.algorithm;
    res.exact = tsp.exact;
    res.capped = tsp.capped;
    res.cost = tsp.cost;
    res.gap = gap;
    res.referenceCost = refCost;
    res.referenceIsOptimal = refOptimal;
    res.order.reserve(static_cast<std::size_t>(k));
    res.nodes.push_back(fromNode);
    int cur = 0;
    double totalLen = 0.0;
    double totalTime = 0.0;
    auto appendLeg = [&](const RouteResult& leg) {
        for (const RouteSegment& seg : leg.segments) res.segments.push_back(seg);
        totalLen += leg.length;
        totalTime += leg.time;
        for (std::size_t i = 1; i < leg.nodes.size(); ++i) {
            res.nodes.push_back(leg.nodes[i]);
        }
    };
    for (int pos : tsp.order) {
        const int nxt = pos + 1;
        res.order.push_back(targets[static_cast<std::size_t>(pos)]);
        appendLeg(legs[static_cast<std::size_t>(cur) * static_cast<std::size_t>(n) +
                       static_cast<std::size_t>(nxt)]);
        cur = nxt;
    }
    appendLeg(legs[static_cast<std::size_t>(cur) * static_cast<std::size_t>(n)]);
    res.length = totalLen;
    res.time = totalTime;
    return res;
}

}  // namespace ds
