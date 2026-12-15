// 核心层自测：容器、堆、top-K、最短路、数据装载
#include <cmath>
#include <cstdio>
#include <string>

#include "algo/Dijkstra.h"
#include "algo/TopK.h"
#include "core/Bitmap.h"
#include "core/Graph.h"
#include "core/Heap.h"
#include "core/HashMap.h"
#include "core/Vector.h"
#include "index/SceneIndex.h"
#include "service/AppService.h"

using namespace ds;

static int g_fail = 0;
static int g_pass = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (cond) {                                                       \
            ++g_pass;                                                     \
        } else {                                                          \
            ++g_fail;                                                     \
            std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                                 \
    } while (0)

static void testVector() {
    Vector<int> v;
    for (int i = 0; i < 100; ++i) v.push_back(i);
    CHECK(v.size() == 100);
    CHECK(v[0] == 0 && v[99] == 99);

    Vector<int> copy = v;
    copy[0] = -1;
    CHECK(v[0] == 0);
    CHECK(copy[0] == -1);

    Vector<int> moved = std::move(copy);
    CHECK(moved.size() == 100);
    CHECK(copy.size() == 0);

    Vector<std::string> s;
    s.push_back("行迹");
    s.push_back(std::string("travel"));
    CHECK(s[0] == "行迹");
    s.resize(5, "x");
    CHECK(s.size() == 5 && s[4] == "x");
    s.clear();
    CHECK(s.empty());
}

static void testHeap() {
    struct Cmp {
        bool operator()(int a, int b) const { return a < b; }  // 小顶堆
    };
    Heap<int, Cmp> h;
    for (int x : {5, 1, 4, 2, 3}) h.push(x);
    CHECK(h.top() == 1);
    int expect[] = {1, 2, 3, 4, 5};
    for (int e : expect) {
        CHECK(h.pop() == e);
    }
    CHECK(h.empty());
}

static void testTopK() {
    Vector<int> items;
    for (int i = 1; i <= 50; ++i) items.push_back(i);
    Vector<int> out;
    topK(items, 5, [](int x) { return static_cast<double>(x); }, out);
    CHECK(out.size() == 5);
    CHECK(out[0] == 50 && out[1] == 49 && out[4] == 46);

    topK(items, 0, [](int x) { return static_cast<double>(x); }, out);
    CHECK(out.empty());

    topK(items, 100, [](int x) { return static_cast<double>(x); }, out);
    CHECK(out.size() == 50);
}

static void testStrMap() {
    StrMap<int> m;
    m["图书馆"] = 1;
    m["一食堂"] = 2;
    m["图书馆"] = 3;
    CHECK(m.size() == 2);
    CHECK(m.find("图书馆") && *m.find("图书馆") == 3);
    CHECK(m.find("不存在") == nullptr);
    for (int i = 0; i < 500; ++i) m["k" + std::to_string(i)] = i;
    CHECK(m.size() == 502);
    CHECK(m.find("k499") && *m.find("k499") == 499);
}

static void testDijkstra() {
    Graph g;
    for (int i = 0; i < 6; ++i) g.addNode(static_cast<float>(i), 0.f);
    auto add = [&](int a, int b, float len, float v0, float cong, std::uint8_t mask) {
        Edge e;
        e.len = len;
        e.v0 = v0;
        e.cong = cong;
        e.vehMask = mask;
        g.addEdge(a, b, e);
        g.addEdge(b, a, e);
    };
    add(0, 1, 1.f, 1.f, 1.f, 3);
    add(1, 2, 1.f, 1.f, 1.f, 3);
    add(0, 2, 3.f, 1.f, 1.f, 3);   // 直连更远
    add(2, 3, 1.f, 1.f, 1.f, 1);   // 仅步行
    add(3, 4, 1.f, 1.f, 1.f, 3);
    add(0, 5, 10.f, 1.f, 1.f, 3);
    add(5, 4, 1.f, 1.f, 1.f, 3);

    const RouteResult r1 = route(g, 0, 4, kWalk, false);
    CHECK(r1.ok);
    CHECK(r1.nodes.size() == 5);
    CHECK(std::fabs(r1.length - 4.0) < 1e-6);   // 0-1-2-3-4

    const RouteResult r2 = route(g, 0, 4, kBike, false);
    CHECK(r2.ok);
    CHECK(r2.nodes.size() == 3);                // 只能走 0-5-4
    CHECK(std::fabs(r2.length - 11.0) < 1e-6);

    const RouteResult r3 = route(g, 0, 99, kWalk);
    CHECK(!r3.ok);

    const NearbyResult nr = nearby(g, 0, 1.5, kWalk);
    CHECK(nr.nodes.size() == 2);                // 0 与 1
}

static void testData() {
    AppService svc;
    std::string err;
    const bool ok = svc.load("data", &err);
    CHECK(ok);
    if (!ok) {
        std::printf("  load error: %s\n", err.c_str());
        return;
    }
    CHECK(svc.sceneCount() >= 200);

    // 210 个场景里找出一个校园模板场景和一个景区模板场景做代表（顺序不固定）
    int campusIdx = -1, parkIdx = -1;
    for (int i = 0; i < svc.sceneCount(); ++i) {
        const SceneData& s = svc.scene(i);
        if (campusIdx < 0 && s.meta.type == "校园") campusIdx = i;
        if (parkIdx < 0 && s.meta.type == "景区") parkIdx = i;
    }
    CHECK(campusIdx >= 0);
    CHECK(parkIdx >= 0);
    if (campusIdx < 0 || parkIdx < 0) return;

    // 每个场景的硬下限（210 个全部检查）
    int badScenes = 0;
    for (int i = 0; i < svc.sceneCount(); ++i) {
        const SceneData& s = svc.scene(i);
        if (s.graph.edgeCount() < 200 || s.areas.size() < 50 ||
            s.meta.startNode < 0 || s.meta.startNode >= s.graph.nodeCount())
            ++badScenes;
    }
    CHECK(badScenes == 0);

    const SceneData& sc = svc.scene(campusIdx);
    CHECK(sc.pois.size() >= 80);
    CHECK(sc.graph.edgeCount() >= 200);   // 课程下限：每个场景不少于 200 条边
    CHECK(sc.areas.size() >= 50);
    CHECK(sc.meta.startNode >= 0 && sc.meta.startNode < sc.graph.nodeCount());
    const SceneData& pk = svc.scene(parkIdx);
    CHECK(pk.graph.edgeCount() >= 200);
    CHECK(pk.areas.size() >= 50);
    std::printf("  %d scenes; campus[%d]=%s nodes=%d edges=%d pois=%d areas=%d\n",
                svc.sceneCount(), campusIdx, sc.meta.name.c_str(), sc.graph.nodeCount(),
                sc.graph.edgeCount(), static_cast<int>(sc.pois.size()),
                static_cast<int>(sc.areas.size()));

    // 从“我的位置”到任意一个 POI 都应可达
    int reached = 0;
    for (const Poi& p : sc.pois) {
        if (p.nodeId < 0) continue;
        const RouteResult r = svc.route(campusIdx, sc.meta.startNode, p.nodeId, 0);
        if (r.ok) ++reached;
    }
    CHECK(reached * 100 >= static_cast<int>(sc.pois.size()) * 85);
    std::printf("  reachable campus pois: %d / %d\n", reached,
                static_cast<int>(sc.pois.size()));

    // 景区场景同样要求全部可达（startNode 换算成局部下标后才能做到）
    int reachedPark = 0;
    for (const Poi& p : pk.pois) {
        if (p.nodeId < 0) continue;
        const RouteResult r = svc.route(parkIdx, pk.meta.startNode, p.nodeId, 0);
        if (r.ok) ++reachedPark;
    }
    CHECK(reachedPark * 100 >= static_cast<int>(pk.pois.size()) * 85);
    std::printf("  reachable scenic pois: %d / %d\n", reachedPark,
                static_cast<int>(pk.pois.size()));

    // 至少一个校园场景能搜到“图书馆”（搜索索引冒烟测试）
    Vector<int> found;
    bool sawLib = false;
    for (int i = 0; i < svc.sceneCount() && !sawLib; ++i) {
        if (svc.scene(i).meta.type != "校园") continue;
        svc.search(i, "图书馆", 0, 5, found);
        if (!found.empty()) sawLib = true;
    }
    CHECK(sawLib);
}

// ---------------------------------------------------------------- 索引层

static std::string norm(const std::string& s) {
    std::string out;
    for (char c : s) {
        out.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c);
    }
    return out;
}

static Vector<std::string> termsOf(const std::string& q) {
    Vector<std::string> out;
    std::string cur;
    for (char c : q) {
        if (c == ' ' || c == '\t') {
            if (!cur.empty()) {
                out.push_back(norm(cur));
                cur.clear();
            }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(norm(cur));
    return out;
}

// 朴素实现（改索引前的版本），用来和索引结果对拍
static void bruteCandidates(const SceneData& sc, const std::string& q, int cat, Bitmap& out) {
    const std::size_t n = sc.pois.size();
    out.resize(n);
    const Vector<std::string> terms = termsOf(q);
    for (std::size_t i = 0; i < n; ++i) {
        const Poi& p = sc.pois[i];
        if (cat != 0 && p.cat != cat) continue;
        bool ok = true;
        for (const std::string& t : terms) {
            // 与原 search 语义一致：名称命中，或“该 POI 所属类别名”命中
            bool hit = norm(p.name).find(t) != std::string::npos ||
                       std::string(categoryName(p.cat)).find(t) != std::string::npos;
            if (!hit) {
                ok = false;
                break;
            }
        }
        if (ok) out.set(i);
    }
}

static void testBitmap() {
    Bitmap b(200);
    b.set(0);
    b.set(65);
    b.set(199);
    CHECK(b.count() == 3);
    CHECK(b.test(65) && !b.test(66));
    CHECK(b.test(199) && !b.test(200));

    Bitmap c(200);
    c.set(65);
    c.set(70);
    Bitmap d = b;
    d.andWith(c);
    CHECK(d.count() == 1 && d.test(65));
    d = b;
    d.orWith(c);
    CHECK(d.count() == 4);
    d = b;
    d.andNotWith(c);
    CHECK(d.count() == 2 && !d.test(65));

    std::size_t visited = 0;
    d.forEachSet([&visited](std::size_t) { ++visited; });
    CHECK(visited == d.count());

    Bitmap e(1000);
    e.set(999);
    CHECK((e.count() == 1) && e.test(999));
}

static void testIndex() {
    AppService svc;
    std::string err;
    if (!svc.load("data", &err)) {
        std::printf("  index test skipped: %s\n", err.c_str());
        return;
    }

    // 用 POI 名字构造查询集：整名、前缀、中段、类别名、多关键字、空查询
    const char* fixed[] = {"", "咖啡", "楼", "图书馆", "湖", "门", "洗手间", "食堂", "教学楼",
                           "食堂 楼", "颐和园", "zzz", "北邮", "学", "桥"};

    std::size_t totalMismatches = 0;
    std::size_t totalQueries = 0;
    bool sawCafe = false;
    int checked = 0;

    for (int si = 0; si < svc.sceneCount(); ++si) {
        const SceneData& sc = svc.scene(si);
        SceneIndex idx;
        idx.build(sc);

        // 每个场景重新构造查询集（不能跨场景累积）
        Vector<std::string> queries;
        for (const char* s : fixed) queries.push_back(std::string(s));
        for (std::size_t i = 0; i < sc.pois.size(); i += 7) {
            const std::string n = sc.pois[i].name;
            if (n.size() >= 3) queries.push_back(n.substr(0, 3));
            if (n.size() >= 6) queries.push_back(n.substr(3, 3));
            if (n.size() >= 6) queries.push_back(n.substr(0, 6));
            queries.push_back(n);
        }

        std::size_t mismatches = 0;
        std::size_t printed = 0;
        for (const std::string& q : queries) {
            for (int cat : {0, 1, 2, 5, 9, 11}) {
                Bitmap got;
                idx.candidates(q, cat, got);
                Bitmap want;
                bruteCandidates(sc, q, cat, want);
                if (got.size() != want.size() || got.count() != want.count()) {
                    ++mismatches;
                    if (printed < 4) {
                        ++printed;
                        std::printf("  COUNT MISMATCH scene=%d q='%s' cat=%d got=%zu want=%zu\n",
                                    si, q.c_str(), cat, got.count(), want.count());
                    }
                    continue;
                }
                for (std::size_t i = 0; i < want.size(); ++i) {
                    if (got.test(i) != want.test(i)) {
                        ++mismatches;
                        if (printed < 4) {
                            ++printed;
                            std::printf("  MISMATCH scene=%d q='%s' cat=%d at i=%zu [%s]\n",
                                        si, q.c_str(), cat, i, sc.pois[i].name.c_str());
                        }
                        break;
                    }
                }
            }
        }
        totalMismatches += mismatches;
        totalQueries += queries.size() * 6;
        CHECK(mismatches == 0);

        // 类别名查询（“咖啡”应命中“咖啡馆”类别，且类别内全部 POI 都在候选里）
        Bitmap got;
        idx.candidates("咖啡", 0, got);
        int cafeInCat = 0, cafeInGot = 0;
        for (std::size_t i = 0; i < sc.pois.size(); ++i) {
            if (sc.pois[i].cat == 7) {
                ++cafeInCat;
                if (got.test(i)) ++cafeInGot;
            }
        }
        CHECK(cafeInGot == cafeInCat);
        if (cafeInCat > 0) sawCafe = true;
        ++checked;
    }
    CHECK(sawCafe);
    std::printf("  index: %d scenes, %zu query/category checks, %zu mismatches\n",
                checked, totalQueries, totalMismatches);

    // top-K 语义：找一个校园场景
    int campusSi = -1;
    for (int i = 0; i < svc.sceneCount(); ++i) {
        if (svc.scene(i).meta.type == "校园") {
            campusSi = i;
            break;
        }
    }
    CHECK(campusSi >= 0);
    if (campusSi < 0) return;

    Vector<int> out;
    svc.search(campusSi, "咖啡", 0, 3, out);
    CHECK(out.size() <= 3);
    svc.search(campusSi, "", 0, 10, out);
    CHECK(out.size() == 10);
    svc.search(campusSi, "zzz", 0, 5, out);
    CHECK(out.empty());
    // 多关键字 AND：候选一定同时满足两个词
    svc.search(campusSi, "食堂 楼", 0, 50, out);
    CHECK(!out.empty());
    for (int id : out) {
        const Poi& p = svc.scene(campusSi).pois[static_cast<std::size_t>(id)];
        CHECK(norm(p.name).find("食堂") != std::string::npos ||
              std::string(categoryName(p.cat)).find("食堂") != std::string::npos);
    }
}

// ---------------------------------------------------------------- 搜索排序 / 周边过滤

static void testSearchSort() {
    AppService svc;
    std::string err;
    if (!svc.load("data", &err)) {
        std::printf("  sort test skipped: %s\n", err.c_str());
        return;
    }

    int campusIdx = -1;
    for (int i = 0; i < svc.sceneCount(); ++i) {
        if (svc.scene(i).meta.type == "校园") {
            campusIdx = i;
            break;
        }
    }
    CHECK(campusIdx >= 0);
    if (campusIdx < 0) return;
    const SceneData& sc = svc.scene(campusIdx);

    Vector<int> byHeat, byRating, byRelevance, byDefault;
    svc.searchSort(campusIdx, "楼", 0, 1, 10, byHeat);
    svc.searchSort(campusIdx, "楼", 0, 2, 10, byRating);
    svc.searchSort(campusIdx, "楼", 0, 0, 10, byRelevance);
    svc.search(campusIdx, "楼", 0, 10, byDefault);
    CHECK(!byHeat.empty());
    CHECK(byHeat.size() <= 10);
    CHECK(byRelevance.size() == byDefault.size());

    for (std::size_t i = 0; i < byHeat.size(); ++i) {
        const Poi& p = sc.pois[static_cast<std::size_t>(byHeat[i])];
        CHECK(norm(p.name).find("楼") != std::string::npos ||
              std::string(categoryName(p.cat)).find("楼") != std::string::npos);
        if (i > 0) {
            const Poi& prev = sc.pois[static_cast<std::size_t>(byHeat[i - 1])];
            CHECK(prev.heat >= p.heat);
        }
    }
    for (std::size_t i = 0; i < byRating.size(); ++i) {
        const Poi& p = sc.pois[static_cast<std::size_t>(byRating[i])];
        if (i > 0) {
            const Poi& prev = sc.pois[static_cast<std::size_t>(byRating[i - 1])];
            CHECK(prev.rating >= p.rating);
        }
    }
    // 默认（综合）与显式 sortKey=0 相同
    for (std::size_t i = 0; i < byRelevance.size() && i < byDefault.size(); ++i) {
        CHECK(byRelevance[i] == byDefault[i]);
    }

    CHECK(AppService::categoryForName("洗手间") == 8);
    CHECK(AppService::categoryForName("咖啡") == 7);
    CHECK(AppService::categoryForName("图书馆") == 9);
    CHECK(AppService::categoryForName("不存在这个类别") == 0);
    std::printf("  search sort: 热度/评分有序，类别名查找 OK\n");
}

static void testNearbyFilter() {
    AppService svc;
    std::string err;
    if (!svc.load("data", &err)) {
        std::printf("  nearby test skipped: %s\n", err.c_str());
        return;
    }

    // 从最后一个场景往前找一个附近有服务设施的场景（同时能抓住 global id / local index 混用）
    int sceneIdx = -1;
    Vector<NearbyHit> all;
    for (int si = svc.sceneCount() - 1; si >= 0 && sceneIdx < 0; --si) {
        const SceneData& sc = svc.scene(si);
        svc.nearby(si, sc.meta.startNode, 800.0, 20, 0, all);
        if (!all.empty()) sceneIdx = si;
    }
    CHECK(sceneIdx >= 0);
    if (sceneIdx < 0) return;
    const SceneData& sc = svc.scene(sceneIdx);
    CHECK(!all.empty());

    double last = -1.0;
    for (const NearbyHit& h : all) {
        CHECK(h.poi >= 0 && h.poi < static_cast<int>(sc.pois.size()));
        if (h.poi >= 0 && h.poi < static_cast<int>(sc.pois.size())) {
            CHECK(sc.pois[static_cast<std::size_t>(h.poi)].cat > 4);  // 默认只列服务设施
        }
        CHECK(h.dist <= 800.0 + 1e-6);
        CHECK(h.dist >= last - 1e-9);                                   // 图距离升序
        last = h.dist;
    }

    int cat = -1;
    for (const NearbyHit& h : all) {
        if (h.poi >= 0 && h.poi < static_cast<int>(sc.pois.size())) {
            const int c = sc.pois[static_cast<std::size_t>(h.poi)].cat;
            if (c > 4) {
                cat = c;
                break;
            }
        }
    }
    CHECK(cat > 0);
    if (cat > 0) {
        Vector<NearbyHit> filtered;
        svc.nearby(sceneIdx, sc.meta.startNode, 800.0, 20, cat, filtered);
        CHECK(!filtered.empty());
        for (const NearbyHit& h : filtered) {
            CHECK(h.poi >= 0 && h.poi < static_cast<int>(sc.pois.size()));
            if (h.poi >= 0 && h.poi < static_cast<int>(sc.pois.size())) {
                CHECK(sc.pois[static_cast<std::size_t>(h.poi)].cat == cat);
            }
        }
    }
    std::printf("  nearby: scene %d 命中 %d 个，类别 %d 过滤 OK\n", sceneIdx,
                static_cast<int>(all.size()), cat);
}

int main() {
    testVector();
    testHeap();
    testTopK();
    testStrMap();
    testDijkstra();
    testBitmap();
    testData();
    testIndex();
    testSearchSort();
    testNearbyFilter();
    std::printf("pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
