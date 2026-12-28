#include "service/AppService.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <vector>

#include "algo/AStar.h"
#include "algo/Kruskal.h"
#include "algo/TopK.h"
#include "algo/Tsp.h"
#include "algo/TimeRoute.h"
#include "core/Heap.h"
#include "core/Huffman.h"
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

// ---------------- 日记 CSV / 文本工具 ----------------
// 文本里的反斜杠/换行先转义，保证一条日记在 CSV 里仍是一行；读取时再还原。
std::string escapeDiaryText(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out.push_back(c);
    }
    return out;
}

std::string unescapeDiaryText(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 >= s.size()) {
            out.push_back(s[i]);
            continue;
        }
        const char n = s[++i];
        if (n == 'n') out.push_back('\n');
        else if (n == 'r') out.push_back('\r');
        else if (n == '\\') out.push_back('\\');
        else {
            out.push_back('\\');
            out.push_back(n);
        }
    }
    return out;
}

std::string diaryCsvField(const std::string& s) {
    bool quote = false;
    for (char c : s) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            quote = true;
            break;
        }
    }
    if (!quote) return s;
    std::string out;
    out.push_back('"');
    for (char c : s) {
        if (c == '"') out += "\"\"";
        else out.push_back(c);
    }
    out.push_back('"');
    return out;
}

std::vector<std::string> splitDiaryCsv(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    cur.push_back('"');
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                cur.push_back(c);
            }
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

bool readDiaryLines(const std::string& path, std::vector<std::string>& out) {
    out.clear();
    std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
    if (!in) return false;
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) {
            first = false;
            if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
            if (line.rfind("id,", 0) == 0) continue;  // 表头
        }
        if (!line.empty()) out.push_back(line);
    }
    return true;
}

long long nowSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

std::string lowerAsciiCopy(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

bool containsIgnoreCase(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    return lowerAsciiCopy(hay).find(lowerAsciiCopy(needle)) != std::string::npos;
}

int popcount8(int v) {
    int c = 0;
    for (int i = 0; i < 8; ++i) c += (v >> i) & 1;
    return c;
}

}  // namespace

bool AppService::load(const std::string& dir, std::string* err) {
    dataDir_.clear();
    userIndex_.clear();
    loginStates_.clear();
    diaries_.clear();
    diaryIndex_.clear();
    nextDiaryId_ = 1;
    const bool ok = store_.load(dir, err);
    if (ok) {
        dataDir_ = dir;
        buildWorldScene();
        buildIndexes();
        buildUserIndex();
        loadDiaries();
    }
    return ok;
}

void AppService::buildWorldScene() {
    if (store_.scenes().empty()) return;
    for (const SceneData& scene : store_.scenes()) {
        if (scene.meta.type == "大地图") return;  // 防止重复构造
    }

    std::vector<std::string> lines;
    if (!readDiaryLines(dataDir_ + "/world_origins.csv", lines)) return;

    struct Origin {
        double lat = 0.0;
        double lon = 0.0;
    };
    const int regularScenes = static_cast<int>(store_.scenes().size());
    Vector<Origin> origins;
    origins.resize(static_cast<std::size_t>(regularScenes));
    Vector<unsigned char> seen;
    seen.resize(static_cast<std::size_t>(regularScenes), 0);
    for (const std::string& line : lines) {
        const std::vector<std::string> c = splitDiaryCsv(line);
        if (c.size() < 3) continue;
        const int id = std::atoi(c[0].c_str());
        if (id < 1 || id > regularScenes) continue;
        Origin o;
        o.lat = std::atof(c[1].c_str());
        o.lon = std::atof(c[2].c_str());
        if (o.lat == 0.0 && o.lon == 0.0) continue;
        origins[static_cast<std::size_t>(id - 1)] = o;
        seen[static_cast<std::size_t>(id - 1)] = 1;
    }
    for (int i = 0; i < regularScenes; ++i) {
        if (!seen[static_cast<std::size_t>(i)]) return;
    }

    // 统一投影到北京附近的一个平面（米）；不修改各景点的本地道路图。
    SceneData world;
    world.meta.id = 211;
    world.meta.name = "大地图 · 全国景点连通";
    world.meta.type = "大地图";
    world.meta.heat = 0.0;
    world.meta.rating = 0.0;
    const double lat0 = 39.9;
    const double lon0 = 116.4;
    const double kx = 111320.0 * std::cos(lat0 * 3.14159265358979323846 / 180.0);
    const double ky = 110540.0;
    double minx = 1e18, miny = 1e18, maxx = -1e18, maxy = -1e18;
    Vector<double> xs, ys;
    xs.reserve(static_cast<std::size_t>(regularScenes));
    ys.reserve(static_cast<std::size_t>(regularScenes));
    int nextPoiId = 1;
    for (int i = 0; i < regularScenes; ++i) {
        const SceneData& src = store_.scenes()[static_cast<std::size_t>(i)];
        for (const Poi& p : src.pois) {
            if (p.id >= nextPoiId) nextPoiId = p.id + 1;
        }
    }
    for (int i = 0; i < regularScenes; ++i) {
        const SceneData& src = store_.scenes()[static_cast<std::size_t>(i)];
        const Origin& o = origins[static_cast<std::size_t>(i)];
        const double x = (o.lon - lon0) * kx;
        const double y = -(o.lat - lat0) * ky;
        xs.push_back(x);
        ys.push_back(y);
        if (x < minx) minx = x;
        if (x > maxx) maxx = x;
        if (y < miny) miny = y;
        if (y > maxy) maxy = y;
        world.graph.addNode(static_cast<float>(x), static_cast<float>(y), 0);

        Poi p;
        p.id = nextPoiId + i;
        p.sceneId = world.meta.id;
        p.cat = 1;  // 入口作为“景点”点状 POI，世界图不复制景点内部设施
        p.nodeId = i;
        p.name = src.meta.name;
        p.x = static_cast<float>(x);
        p.y = static_cast<float>(y);
        p.heat = src.meta.heat;
        p.rating = src.meta.rating;
        world.pois.push_back(std::move(p));
    }
    world.meta.startNode = 0;  // 颐和园入口（id=1）

    // 全连接边 → Kruskal。边只是“入口连通示意”，不是实测道路；真实内部路线仍用各场景图。
    Vector<KruskalEdge> pairs;
    pairs.reserve(static_cast<std::size_t>(regularScenes) * static_cast<std::size_t>(regularScenes - 1) / 2);
    for (int i = 0; i < regularScenes; ++i) {
        for (int j = i + 1; j < regularScenes; ++j) {
            KruskalEdge e;
            e.u = i;
            e.v = j;
            e.w = std::hypot(xs[static_cast<std::size_t>(i)] - xs[static_cast<std::size_t>(j)],
                             ys[static_cast<std::size_t>(i)] - ys[static_cast<std::size_t>(j)]);
            pairs.push_back(e);
        }
    }
    Vector<KruskalEdge> mst;
    kruskalMst(regularScenes, pairs, mst);
    if (static_cast<int>(mst.size()) != regularScenes - 1) return;
    for (const KruskalEdge& e : mst) {
        Edge ed;
        ed.len = static_cast<float>(e.w);
        ed.v0 = 1.2f;
        ed.cong = 1.0f;
        ed.vehMask = static_cast<std::uint8_t>(kWalk | kBike);
        ed.roadType = 1;
        world.graph.addEdge(e.u, e.v, ed);
        world.graph.addEdge(e.v, e.u, ed);
    }
    // 默认视野取 0.5%–99.5% 分位，避免 1 个 490 km 外的远端点把北京主体压成一堆点；
    // 远端节点仍保留在图和 Kruskal 连通中，滚轮缩小即可看到。
    Vector<double> sx = xs, sy = ys;
    for (std::size_t i = 1; i < sx.size(); ++i) {  // 210 个数，手写插入排序即可
        const double v = sx[i];
        std::size_t j = i;
        while (j > 0 && sx[j - 1] > v) {
            sx[j] = sx[j - 1];
            --j;
        }
        sx[j] = v;
    }
    for (std::size_t i = 1; i < sy.size(); ++i) {
        const double v = sy[i];
        std::size_t j = i;
        while (j > 0 && sy[j - 1] > v) {
            sy[j] = sy[j - 1];
            --j;
        }
        sy[j] = v;
    }
    const std::size_t lo = sx.empty() ? 0 : static_cast<std::size_t>(regularScenes * 0.005);
    const std::size_t hi = sx.empty() ? 0 : static_cast<std::size_t>(regularScenes * 0.995);
    const std::size_t loY = sy.empty() ? 0 : static_cast<std::size_t>(regularScenes * 0.005);
    const std::size_t hiY = sy.empty() ? 0 : static_cast<std::size_t>(regularScenes * 0.995);
    world.meta.viewMinX = static_cast<float>(sx[lo] - 2000.0);
    world.meta.viewMaxX = static_cast<float>(sx[hi] + 2000.0);
    world.meta.viewMinY = static_cast<float>(sy[loY] - 2000.0);
    world.meta.viewMaxY = static_cast<float>(sy[hiY] + 2000.0);
    world.meta.hasView = true;
    (void)minx;
    (void)miny;
    (void)maxx;
    (void)maxy;
    store_.scenes().push_back(std::move(world));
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
        std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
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
    std::ofstream out(std::filesystem::u8path(path), std::ios::binary | std::ios::app);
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
    if (!byTime) return ds::aStarDistance(sc.graph, fromNode, toNode, maskOfMode(mode));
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

// ---------------------------------------------------------------- 日记 F10–F14

void AppService::loadDiaries() {
    diaries_.clear();
    diaryIndex_.clear();
    nextDiaryId_ = 1;
    if (dataDir_.empty()) return;
    std::vector<std::string> lines;
    if (!readDiaryLines(dataDir_ + "/diaries.csv", lines)) return;
    const int kMaxTags = (1 << kInterestCount) - 1;
    for (const std::string& ln : lines) {
        const std::vector<std::string> c = splitDiaryCsv(ln);
        if (c.size() < 9) continue;
        Diary d;
        d.id = std::atoi(c[0].c_str());
        d.userId = std::atoi(c[1].c_str());
        d.sceneId = std::atoi(c[2].c_str());
        d.title = c[3];
        d.text = unescapeDiaryText(c[4]);
        d.media = c[5];
        d.heat = std::max(0, std::atoi(c[6].c_str()));
        d.scoreSum = std::max(0, std::atoi(c[7].c_str()));
        d.scoreCnt = std::max(0, std::atoi(c[8].c_str()));
        if (d.scoreCnt == 0) d.scoreSum = 0;
        d.createdAt = c.size() > 9 ? std::atoll(c[9].c_str()) : 0;
        d.tags = c.size() > 10 ? (std::atoi(c[10].c_str()) & kMaxTags) : 0;
        d.comp = c.size() > 11 ? trimCopy(c[11]) : std::string();
        if (d.id <= 0 || d.title.empty()) continue;
        if (d.comp.empty() && !d.text.empty()) {
            d.comp = base64Encode(huffmanCompress(d.text));
        } else if (!d.comp.empty() && d.text.empty()) {
            d.text = huffmanDecompress(base64Decode(d.comp));
        }
        diaries_.push_back(d);
        if (d.id >= nextDiaryId_) nextDiaryId_ = d.id + 1;
    }
    rebuildDiaryIndex();
}

bool AppService::writeDiaries(std::string* err) const {
    if (dataDir_.empty()) {
        if (err) *err = "数据目录未加载";
        return false;
    }
    const std::string path = dataDir_ + "/diaries.csv";
    std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
    if (!out) {
        if (err) *err = "无法写入 diaries.csv";
        return false;
    }
    out << "id,userId,sceneId,title,text,media,heat,scoreSum,scoreCnt,createdAt,tags,comp\n";
    for (const Diary& d : diaries_) {
        out << d.id << ',' << d.userId << ',' << d.sceneId << ','
            << diaryCsvField(d.title) << ','
            << diaryCsvField(escapeDiaryText(d.text)) << ','
            << diaryCsvField(d.media) << ','
            << d.heat << ',' << d.scoreSum << ',' << d.scoreCnt << ','
            << d.createdAt << ',' << d.tags << ','
            << diaryCsvField(d.comp) << '\n';
    }
    if (!out.good()) {
        if (err) *err = "写入 diaries.csv 失败";
        return false;
    }
    return true;
}

void AppService::rebuildDiaryIndex() {
    diaryIndex_.clear();
    for (const Diary& d : diaries_) diaryIndex_.add(d.id, d.title, d.text);
}

Diary* AppService::diaryPtr(int diaryId) {
    for (Diary& d : diaries_) {
        if (d.id == diaryId) return &d;
    }
    return nullptr;
}

int AppService::diaryIndexById(int diaryId) const {
    for (std::size_t i = 0; i < diaries_.size(); ++i) {
        if (diaries_[i].id == diaryId) return static_cast<int>(i);
    }
    return -1;
}

const Diary* AppService::diaryById(int diaryId) const {
    for (const Diary& d : diaries_) {
        if (d.id == diaryId) return &d;
    }
    return nullptr;
}

int AppService::sceneIndexById(int sceneId) const {
    for (int i = 0; i < sceneCount(); ++i) {
        if (store_.scenes()[static_cast<std::size_t>(i)].meta.id == sceneId) return i;
    }
    return -1;
}

int AppService::userIndexById(int userId) const {
    for (int i = 0; i < userCount(); ++i) {
        if (store_.users()[static_cast<std::size_t>(i)].id == userId) return i;
    }
    return -1;
}

std::string AppService::userNameById(int userId) const {
    const int idx = userIndexById(userId);
    return idx >= 0 ? store_.users()[static_cast<std::size_t>(idx)].name : std::string("未知用户");
}

bool AppService::canModifyDiary(int actorUserIndex, int diaryId) const {
    if (actorUserIndex < 0 || actorUserIndex >= userCount()) return false;
    const Diary* d = diaryById(diaryId);
    if (!d) return false;
    const User& u = store_.users()[static_cast<std::size_t>(actorUserIndex)];
    return u.id == d->userId || u.role == "admin";
}

void AppService::sortDiaryIds(Vector<int>& ids, int sortKey) const {
    auto avg = [this](int id) {
        const Diary* d = diaryById(id);
        return d ? d->avgScore() : 0.0;
    };
    auto heat = [this](int id) {
        const Diary* d = diaryById(id);
        return d ? d->heat : 0;
    };
    auto scene = [this](int id) {
        const Diary* d = diaryById(id);
        return d ? d->sceneId : 0;
    };
    auto created = [this](int id) {
        const Diary* d = diaryById(id);
        return d ? d->createdAt : 0LL;
    };
    // 核心排序用自研二叉堆完成（不调用 std::sort）：
    // 把所有 id 入堆，再按“优先级”逐个弹出，等价于一次堆排序。
    auto before = [&](int a, int b) {
        if (sortKey == kDiaryByDestination) {
            if (scene(a) != scene(b)) return scene(a) < scene(b);
            if (heat(a) != heat(b)) return heat(a) > heat(b);
            if (avg(a) != avg(b)) return avg(a) > avg(b);
        } else if (sortKey == kDiaryByHeat) {
            if (heat(a) != heat(b)) return heat(a) > heat(b);
            if (avg(a) != avg(b)) return avg(a) > avg(b);
        } else if (sortKey == kDiaryByScore) {
            if (avg(a) != avg(b)) return avg(a) > avg(b);
            if (heat(a) != heat(b)) return heat(a) > heat(b);
        } else {
            if (created(a) != created(b)) return created(a) > created(b);
            if (heat(a) != heat(b)) return heat(a) > heat(b);
        }
        return a < b;
    };
    Heap<int, decltype(before)> heap(before);
    for (int id : ids) heap.push(id);
    ids.clear();
    ids.reserve(heap.size());
    while (!heap.empty()) ids.push_back(heap.pop());
}

void AppService::listDiaries(int sortKey, int k, Vector<int>& outIds) const {
    outIds.clear();
    Vector<int> ids;
    ids.reserve(diaries_.size());
    for (const Diary& d : diaries_) ids.push_back(d.id);
    sortDiaryIds(ids, sortKey);
    if (k > 0 && static_cast<int>(ids.size()) > k) ids.resize(static_cast<std::size_t>(k));
    outIds = ids;
}

void AppService::listUserDiaries(int userId, int sortKey, int k, Vector<int>& outIds) const {
    outIds.clear();
    Vector<int> ids;
    for (const Diary& d : diaries_) {
        if (d.userId == userId) ids.push_back(d.id);
    }
    sortDiaryIds(ids, sortKey);
    if (k > 0 && static_cast<int>(ids.size()) > k) ids.resize(static_cast<std::size_t>(k));
    outIds = ids;
}

bool AppService::findDiaryByName(const std::string& title, int& outId) const {
    outId = -1;
    if (title.empty()) return false;
    int id = -1;
    if (!diaryIndex_.findByName(title, id)) return false;
    const Diary* d = diaryById(id);
    if (!d || d->title != title) return false;
    outId = id;
    return true;
}

void AppService::searchDiaries(const std::string& rawQuery, int k, Vector<int>& outIds) const {
    outIds.clear();
    if (k <= 0) return;
    const std::string q = trimCopy(rawQuery);
    if (q.empty()) return;
    Vector<int> cand;
    diaryIndex_.searchIds(q, cand);
    Vector<int> hits;
    for (int id : cand) {
        const Diary* d = diaryById(id);
        if (!d) continue;
        if (containsIgnoreCase(d->title + "\n" + d->text, q)) hits.push_back(id);
    }
    sortDiaryIds(hits, kDiaryByHeat);
    if (static_cast<int>(hits.size()) > k) hits.resize(static_cast<std::size_t>(k));
    outIds = hits;
}

void AppService::recommendDiaries(int userIndex, int k, Vector<int>& outIds) const {
    outIds.clear();
    if (k <= 0 || diaries_.empty()) return;
    int mask = 0;
    if (userIndex >= 0 && userIndex < userCount()) {
        mask = store_.users()[static_cast<std::size_t>(userIndex)].interests & ((1 << kInterestCount) - 1);
    }
    struct Item {
        int id;
        double score;
    };
    auto build = [&](int useMask) {
        Vector<Item> items;
        for (const Diary& d : diaries_) {
            if (useMask != 0 && (d.tags & useMask) == 0) continue;
            const double score = d.avgScore() * 100.0 +
                                 std::log10(static_cast<double>(d.heat) + 1.0) * 40.0 +
                                 popcount8(d.tags & useMask) * 4.0;
            items.push_back({d.id, score});
        }
        return items;
    };
    Vector<Item> items = build(mask);
    if (items.empty() && mask != 0) items = build(0);
    // F14 只需要 Top-K：用自研小顶堆（ds::topK）维护 K 个，不调用 std::sort。
    // key 把 id 纳入比较：同分时 id 小的优先，结果与原来的“分数降序、id 升序”一致。
    struct ItemKey {
        double score;
        int id;
        bool operator<(const ItemKey& o) const {
            if (score != o.score) return score < o.score;
            return id > o.id;
        }
        bool operator>(const ItemKey& o) const { return o < *this; }
    };
    auto key = [](const Item& it) { return ItemKey{it.score, it.id}; };
    Vector<Item> top;
    ds::topK(items, k, key, top);
    outIds.reserve(top.size());
    for (const Item& it : top) outIds.push_back(it.id);
}

int AppService::addDiary(int userId, const Diary& in, std::string* err) {
    if (err) err->clear();
    if (userIndexById(userId) < 0) {
        if (err) *err = "作者账号不存在";
        return -1;
    }
    const std::string title = trimCopy(in.title);
    if (title.empty()) {
        if (err) *err = "日记标题不能为空";
        return -1;
    }
    if (title.size() > 160 || title.find('\n') != std::string::npos ||
        title.find('\r') != std::string::npos) {
        if (err) *err = "标题过长或包含换行";
        return -1;
    }
    if (sceneIndexById(in.sceneId) < 0) {
        if (err) *err = "目的地场景不存在";
        return -1;
    }
    if (in.media.size() > 1000 || in.media.find('\n') != std::string::npos ||
        in.media.find('\r') != std::string::npos) {
        if (err) *err = "媒体路径不合法";
        return -1;
    }
    Diary d = in;
    d.id = nextDiaryId_++;
    d.userId = userId;
    d.title = title;
    d.text = in.text;
    d.media = trimCopy(in.media);
    d.heat = std::max(0, in.heat);
    d.scoreSum = std::max(0, in.scoreSum);
    d.scoreCnt = std::max(0, in.scoreCnt);
    if (d.scoreCnt == 0) d.scoreSum = 0;
    d.createdAt = in.createdAt > 0 ? in.createdAt : nowSeconds();
    d.tags = in.tags & ((1 << kInterestCount) - 1);
    d.comp = base64Encode(huffmanCompress(d.text));
    diaries_.push_back(d);
    diaryIndex_.add(d.id, d.title, d.text);
    if (!writeDiaries(err)) {
        diaryIndex_.remove(d.id, d.title, d.text);
        diaries_.pop_back();
        --nextDiaryId_;
        return -1;
    }
    return d.id;
}

bool AppService::updateDiary(int actorUserIndex, int diaryId, const Diary& in, std::string* err) {
    if (err) err->clear();
    Diary* d = diaryPtr(diaryId);
    if (!d) {
        if (err) *err = "日记不存在";
        return false;
    }
    if (!canModifyDiary(actorUserIndex, diaryId)) {
        if (err) *err = "只能编辑自己的日记（管理员除外）";
        return false;
    }
    const std::string title = trimCopy(in.title);
    if (title.empty()) {
        if (err) *err = "日记标题不能为空";
        return false;
    }
    if (title.size() > 160 || title.find('\n') != std::string::npos ||
        title.find('\r') != std::string::npos) {
        if (err) *err = "标题过长或包含换行";
        return false;
    }
    if (sceneIndexById(in.sceneId) < 0) {
        if (err) *err = "目的地场景不存在";
        return false;
    }
    if (in.media.size() > 1000 || in.media.find('\n') != std::string::npos ||
        in.media.find('\r') != std::string::npos) {
        if (err) *err = "媒体路径不合法";
        return false;
    }
    const Diary backup = *d;
    Diary updated = *d;
    updated.title = title;
    updated.text = in.text;
    updated.media = trimCopy(in.media);
    updated.sceneId = in.sceneId;
    updated.tags = in.tags & ((1 << kInterestCount) - 1);
    updated.comp = base64Encode(huffmanCompress(updated.text));
    diaryIndex_.remove(backup.id, backup.title, backup.text);
    *d = updated;
    diaryIndex_.add(updated.id, updated.title, updated.text);
    if (!writeDiaries(err)) {
        *d = backup;
        diaryIndex_.remove(updated.id, updated.title, updated.text);
        diaryIndex_.add(backup.id, backup.title, backup.text);
        return false;
    }
    return true;
}

bool AppService::deleteDiary(int actorUserIndex, int diaryId, std::string* err) {
    if (err) err->clear();
    if (!canModifyDiary(actorUserIndex, diaryId)) {
        if (err) *err = "只能删除自己的日记（管理员除外）";
        return false;
    }
    const int idx = diaryIndexById(diaryId);
    if (idx < 0) {
        if (err) *err = "日记不存在";
        return false;
    }
    const Diary backup = diaries_[static_cast<std::size_t>(idx)];
    diaryIndex_.remove(backup.id, backup.title, backup.text);
    for (int i = idx; i + 1 < static_cast<int>(diaries_.size()); ++i) {
        diaries_[static_cast<std::size_t>(i)] = diaries_[static_cast<std::size_t>(i + 1)];
    }
    diaries_.pop_back();
    if (!writeDiaries(err)) {
        diaries_.push_back(backup);
        diaryIndex_.add(backup.id, backup.title, backup.text);
        return false;
    }
    return true;
}

void AppService::viewDiary(int diaryId) {
    Diary* d = diaryPtr(diaryId);
    if (!d) return;
    ++d->heat;
    writeDiaries(nullptr);
}

bool AppService::rateDiary(int diaryId, int score, std::string* err) {
    if (err) err->clear();
    Diary* d = diaryPtr(diaryId);
    if (!d) {
        if (err) *err = "日记不存在";
        return false;
    }
    if (score < 1 || score > 5) {
        if (err) *err = "评分需在 1–5 之间";
        return false;
    }
    d->scoreSum += score;
    ++d->scoreCnt;
    if (!writeDiaries(err)) {
        d->scoreSum -= score;
        --d->scoreCnt;
        return false;
    }
    return true;
}

bool AppService::compressAllDiaries(std::string* err) {
    if (err) err->clear();
    for (Diary& d : diaries_) {
        if (!d.text.empty()) {
            d.comp = base64Encode(huffmanCompress(d.text));
        } else {
            d.comp.clear();
        }
    }
    return writeDiaries(err);
}

bool AppService::decompressDiary(int diaryId, std::string& outText, std::string* err) const {
    if (err) err->clear();
    outText.clear();
    const Diary* d = diaryById(diaryId);
    if (!d) {
        if (err) *err = "日记不存在";
        return false;
    }
    if (d->comp.empty()) {
        outText = d->text;
        return true;
    }
    const std::string packed = base64Decode(d->comp);
    outText = huffmanDecompress(packed);
    if (outText.empty() && !d->text.empty()) {
        if (err) *err = "压缩存档损坏，无法还原";
        return false;
    }
    return true;
}

std::string AppService::importMedia(const std::string& srcPath, std::string* err) {
    if (err) err->clear();
    namespace fs = std::filesystem;
    if (dataDir_.empty()) {
        if (err) *err = "数据目录未加载";
        return std::string();
    }
    std::error_code ec;
    const fs::path src = fs::u8path(srcPath);
    if (!fs::exists(src, ec) || !fs::is_regular_file(src, ec)) {
        if (err) *err = "源文件不存在";
        return std::string();
    }
    const fs::path dir = fs::u8path(dataDir_) / "media";
    fs::create_directories(dir, ec);
    if (ec) {
        if (err) *err = "无法创建 media 目录";
        return std::string();
    }
    std::string ext = src.extension().string();
    if (ext.size() > 10) ext = ext.substr(0, 10);
    for (char& c : ext) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '.')) {
            c = '_';
        }
    }
    if (ext.empty()) ext = ".bin";
    static int seq = 0;
    const std::string name = "media_" + std::to_string(nowSeconds()) + "_" +
                             std::to_string(++seq) + ext;
    fs::copy_file(src, dir / name, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        if (err) *err = "复制媒体文件失败";
        return std::string();
    }
    return "media/" + name;
}

}  // namespace ds
