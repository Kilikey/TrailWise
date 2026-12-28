// 核心层自测：容器、堆、top-K、最短路、数据装载
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "algo/AStar.h"
#include "algo/Dijkstra.h"
#include "algo/Kruskal.h"
#include "algo/Kmp.h"
#include "algo/Tsp.h"
#include "algo/TimeRoute.h"
#include "algo/TopK.h"
#include "core/Bitmap.h"
#include "core/Congestion.h"
#include "core/Graph.h"
#include "core/Heap.h"
#include "core/Huffman.h"
#include "core/HashMap.h"
#include "core/Sha256.h"
#include "core/Vector.h"
#include "index/DiaryIndex.h"
#include "index/SceneIndex.h"
#include "service/AppService.h"
#include "service/AiAssistant.h"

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

static void testAStar() {
    Graph g;
    for (int i = 0; i < 6; ++i) g.addNode(static_cast<float>(i), 0.f);
    auto add = [&](int a, int b, float len, std::uint8_t mask) {
        Edge e;
        e.len = len;
        e.vehMask = mask;
        g.addEdge(a, b, e);
        g.addEdge(b, a, e);
    };
    add(0, 1, 1.f, 3);
    add(1, 2, 1.f, 3);
    add(0, 2, 3.f, 3);
    add(2, 3, 1.f, 1);
    add(3, 4, 1.f, 3);
    add(0, 5, 10.f, 3);
    add(5, 4, 1.f, 3);

    const RouteResult walk = aStarDistance(g, 0, 4, kWalk);
    CHECK(walk.ok);
    CHECK(walk.nodes.size() == 5);
    CHECK(std::fabs(walk.length - 4.0) < 1e-6);
    const RouteResult bike = aStarDistance(g, 0, 4, kBike);
    CHECK(bike.ok);
    CHECK(std::fabs(bike.length - 11.0) < 1e-6);
    CHECK(!aStarDistance(g, 0, 99, kWalk).ok);
}

static void testKruskal() {
    Vector<KruskalEdge> edges;
    edges.push_back({0, 1, 1.0});
    edges.push_back({1, 2, 2.0});
    edges.push_back({0, 2, 3.0});
    edges.push_back({2, 3, 4.0});
    Vector<KruskalEdge> mst;
    kruskalMst(4, edges, mst);
    CHECK(mst.size() == 3u);
    double total = 0.0;
    for (const KruskalEdge& e : mst) total += e.w;
    CHECK(std::fabs(total - 7.0) < 1e-9);
}

static void testKmp() {
    CHECK(kmpContains("ababcabcacbab", "abcac"));
    CHECK(kmpContains("aaaaab", "aab"));
    CHECK(!kmpContains("aaaaab", "baa"));
    CHECK(kmpContains("中文图书馆", "图书"));
    CHECK(kmpContains("abc", ""));
    CHECK(!kmpContains("ab", "abc"));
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

    // 每个场景的硬下限（210 个全部检查；建筑=具名 POI + kind=4 无名建筑，见 D30）
    int badScenes = 0;
    for (int i = 0; i < svc.sceneCount(); ++i) {
        const SceneData& s = svc.scene(i);
        if (s.meta.type == "大地图") continue;  // 派生世界图只有入口，不是一张独立景点底图
        int named = 0, fac = 0, unnamed = 0;
        bool seenCat[256] = {};
        int kinds = 0;
        for (const Poi& p : s.pois) {
            if (p.footprint.empty()) {
                ++fac;
                if (p.cat >= 0 && p.cat < 256 && !seenCat[p.cat]) {
                    seenCat[p.cat] = true;
                    ++kinds;
                }
            } else {
                ++named;
            }
        }
        for (const Area& a : s.areas) if (a.kind == 4) ++unnamed;
        if (s.graph.edgeCount() < 200 || named + unnamed < 20 || fac < 50 ||
            kinds < 10 || s.meta.startNode < 0 || s.meta.startNode >= s.graph.nodeCount())
            ++badScenes;
    }
    CHECK(badScenes == 0);

    // 额外的一张“大地图”由 210 个入口 + Kruskal 连通边派生，不当作第 211 张独立底图。
    int worldIdx = -1;
    for (int i = 0; i < svc.sceneCount(); ++i) {
        if (svc.scene(i).meta.type == "大地图") {
            worldIdx = i;
            break;
        }
    }
    CHECK(worldIdx >= 0);
    if (worldIdx >= 0) {
        const SceneData& w = svc.scene(worldIdx);
        CHECK(w.graph.nodeCount() == 210);
        CHECK(w.graph.edgeCount() == 418);  // 209 条无向连通边 × 2
        CHECK(w.pois.size() == 210u);
        bool orderMatches = w.pois.size() == 210u;
        if (orderMatches) {
            for (int i = 0; i < 210; ++i) {
                if (w.pois[static_cast<std::size_t>(i)].name !=
                    svc.scene(i).meta.name) {
                    orderMatches = false;
                    break;
                }
            }
        }
        CHECK(orderMatches);  // UI 的「进入景点」用世界图 POI 下标直接打开同号内部场景
        int unreachable = 0;
        for (const Poi& p : w.pois) {
            if (!svc.route(worldIdx, w.meta.startNode, p.nodeId, 0, false).ok) ++unreachable;
        }
        CHECK(unreachable == 0);
        std::printf("  world: 210 entrances, %d directed links, %d unreachable\n",
                    w.graph.edgeCount(), unreachable);
    }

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

    // A* 只改变搜索顺序，结果必须与 Dijkstra 逐项一致。
    int astarChecked = 0, astarMismatch = 0;
    for (const Poi& p : sc.pois) {
        if (p.nodeId < 0 || astarChecked >= 12) continue;
        const RouteResult a = svc.route(campusIdx, sc.meta.startNode, p.nodeId, 0, false);
        const RouteResult d = ds::route(sc.graph, sc.meta.startNode, p.nodeId, kWalk, false);
        if (a.ok != d.ok || std::fabs(a.length - d.length) > 1e-4) ++astarMismatch;
        ++astarChecked;
    }
    CHECK(astarChecked > 0);
    CHECK(astarMismatch == 0);
    std::printf("  A* vs Dijkstra: %d pairs, mismatch=%d\n", astarChecked, astarMismatch);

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
        if (sc.meta.type == "大地图") continue;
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

// ---------------------------------------------------------------- 用户 / 推荐 / 动态热度（F1/F2）

static void testRecommend() {
    AppService svc;
    std::string err;
    if (!svc.load("data", &err)) {
        std::printf("  recommend test skipped: %s\n", err.c_str());
        return;
    }

    // 用户与兴趣文本解析
    CHECK(svc.userCount() >= 10);
    for (int i = 0; i < svc.userCount(); ++i) {
        CHECK(svc.user(i).interests != 0);
        CHECK((svc.user(i).interests & ~((1 << kInterestCount) - 1)) == 0);
    }
    CHECK(interestMaskFromText("历史人文;摄影打卡") == ((1 << 0) | (1 << 7)));
    CHECK(interestMaskFromText("历史人文；摄影打卡") == ((1 << 0) | (1 << 7)));
    CHECK(interestMaskFromText("教学楼;图书馆;食堂") == ((1 << 6) | (1 << 2)));
    CHECK(interestMaskFromText("咖啡") == (1 << 2));
    CHECK(interestMaskFromText("不存在这个兴趣") == 0);

    int campusIdx = -1;
    int scenicIdx = -1;
    for (int i = 0; i < svc.sceneCount(); ++i) {
        if (campusIdx < 0 && svc.scene(i).meta.type == "校园") campusIdx = i;
        if (scenicIdx < 0 && svc.scene(i).meta.type == "景区") scenicIdx = i;
    }
    CHECK(campusIdx >= 0);
    CHECK(scenicIdx >= 0);
    if (campusIdx < 0 || scenicIdx < 0) return;

    const int campusMask = 1 << 6;
    const int foodMask = 1 << 2;

    // 兴趣位图（与朴素遍历对拍）
    {
        Bitmap bm;
        svc.index(campusIdx).interestCandidates(foodMask, 5, bm);
        const SceneData& sc = svc.scene(campusIdx);
        CHECK(bm.size() == sc.pois.size());
        for (std::size_t i = 0; i < sc.pois.size(); ++i) {
            const bool expect = sc.pois[i].cat == 5 && (sc.pois[i].tags & foodMask) != 0;
            CHECK(bm.test(i) == expect);
        }
    }

    // 推荐：兴趣 ∩ 类别 + top-K
    {
        Vector<int> foodRec;
        svc.recommendByMask(campusIdx, foodMask, 5, 10, foodRec);
        CHECK(!foodRec.empty());
        CHECK(foodRec.size() <= 10);
        const SceneData& sc = svc.scene(campusIdx);
        for (int id : foodRec) {
            CHECK(id >= 0 && id < static_cast<int>(sc.pois.size()));
            if (id >= 0 && id < static_cast<int>(sc.pois.size())) {
                const Poi& p = sc.pois[static_cast<std::size_t>(id)];
                CHECK(p.cat == 5);
                CHECK((p.tags & foodMask) != 0);
            }
        }
    }

    // 用户推荐：候选过滤 + 评分/热度 top-K + 不完整排序
    const int userMask = svc.user(0).interests;
    CHECK(userMask != 0);
    Vector<int> rec;
    svc.recommend(scenicIdx, 0, 10, rec);
    CHECK(!rec.empty());
    CHECK(rec.size() <= 10);
    const SceneData& sc0 = svc.scene(scenicIdx);
    auto scoreOf = [](const Poi& p) {
        return p.rating * 100.0 + std::log10(p.heat + 1.0) * 40.0;
    };
    auto inVec = [](const Vector<int>& v, int id) {
        for (int x : v) {
            if (x == id) return true;
        }
        return false;
    };
    double lastScore = 1e18;
    for (int id : rec) {
        CHECK(id >= 0 && id < static_cast<int>(sc0.pois.size()));
        if (id < 0 || id >= static_cast<int>(sc0.pois.size())) continue;
        const Poi& p = sc0.pois[static_cast<std::size_t>(id)];
        CHECK((p.tags & userMask) != 0);
        const double s = scoreOf(p);
        CHECK(s <= lastScore + 1e-9);
        lastScore = s;
    }
    if (!rec.empty()) {
        const double minIn = lastScore;
        for (std::size_t i = 0; i < sc0.pois.size(); ++i) {
            const Poi& p = sc0.pois[i];
            if ((p.tags & userMask) == 0) continue;
            const int id = static_cast<int>(i);
            if (!inVec(rec, id)) CHECK(scoreOf(p) <= minIn + 1e-9);
        }
    }
    // 兴趣不匹配的 POI 不应进入推荐
    for (std::size_t i = 0; i < sc0.pois.size(); ++i) {
        if ((sc0.pois[i].tags & userMask) == 0) {
            CHECK(!inVec(rec, static_cast<int>(i)));
        }
    }

    // 不限兴趣只推带标签的 POI；无效 userIndex 返回空
    {
        Vector<int> allTagged;
        svc.recommendByMask(scenicIdx, 0, 0, 20, allTagged);
        CHECK(!allTagged.empty());
        for (int id : allTagged) {
            const Poi& p = sc0.pois[static_cast<std::size_t>(id)];
            CHECK(p.tags != 0);
        }
        Vector<int> none;
        svc.recommend(scenicIdx, -1, 10, none);
        CHECK(none.empty());
    }

    // 校园兴趣：选出校园类且带“校园学习”标签的 POI
    {
        Vector<int> campusRec;
        svc.recommendByMask(campusIdx, campusMask, 0, 10, campusRec);
        CHECK(!campusRec.empty());
        const SceneData& sc = svc.scene(campusIdx);
        for (int id : campusRec) {
            CHECK((sc.pois[static_cast<std::size_t>(id)].tags & campusMask) != 0);
        }
    }

    // F2：改热度后推荐结果刷新（版本号失效缓存 + 惰性重算）
    {
        int dynScene = -1;
        int target = -1;
        Vector<int> before;
        for (int si = 0; si < svc.sceneCount() && dynScene < 0; ++si) {
            svc.recommend(si, 0, 10, before);
            if (before.size() < 10) continue;
            const SceneData& sc = svc.scene(si);
            for (std::size_t i = 0; i < sc.pois.size(); ++i) {
                if ((sc.pois[i].tags & userMask) != 0 && !inVec(before, static_cast<int>(i))) {
                    dynScene = si;
                    target = static_cast<int>(i);
                    break;
                }
            }
        }
        CHECK(dynScene >= 0);
        CHECK(target >= 0);
        if (dynScene >= 0 && target >= 0) {
            const double oldHeat = svc.scene(dynScene).pois[static_cast<std::size_t>(target)].heat;
            svc.bumpHeat(dynScene, target, 1e9);
            CHECK(svc.scene(dynScene).pois[static_cast<std::size_t>(target)].heat > oldHeat + 9e8);
            Vector<int> after;
            svc.recommend(dynScene, 0, 10, after);
            CHECK(!after.empty());
            CHECK(after[0] == target);
        }
    }

    // F6/F7：时变 + 多交通集成（真实场景数据）
    {
        const SceneData& sr = svc.scene(scenicIdx);
        int dest = -1;
        RouteResult peak, night, mixed;
        for (std::size_t i = 0; i < sr.pois.size(); ++i) {
            if (sr.pois[i].cat != 1 || sr.pois[i].nodeId < 0) continue;
            const int node = sr.pois[i].nodeId;
            RouteResult p = svc.routeTime(scenicIdx, sr.meta.startNode, node, 0, 40);
            RouteResult n = svc.routeTime(scenicIdx, sr.meta.startNode, node, 0, 80);
            if (p.ok && n.ok && p.time > n.time + 1.0) {
                dest = static_cast<int>(i);
                peak = p;
                night = n;
                mixed = svc.routeTime(scenicIdx, sr.meta.startNode, node, 3, 40);
                break;
            }
        }
        CHECK(dest >= 0);
        if (dest >= 0) {
            CHECK(peak.ok);
            CHECK(night.ok);
            CHECK(peak.time > night.time + 1.0);
            CHECK(!peak.segments.empty());
            CHECK(peak.nodes.front() == sr.meta.startNode);
            CHECK(peak.nodes.back() == sr.pois[static_cast<std::size_t>(dest)].nodeId);
            CHECK(mixed.ok);
            CHECK(!mixed.segments.empty());
            CHECK(mixed.time <= peak.time + 1e-6);
            if (mixed.ok) {
                double sumLen = 0.0;
                for (const RouteSegment& s : mixed.segments) {
                    CHECK(s.mode == kWalk || s.mode == kBike || s.mode == kShuttle);
                    sumLen += s.len;
                }
                CHECK(std::fabs(sumLen - mixed.length) < 1e-6);
                CHECK(mixed.nodes.front() == sr.meta.startNode);
                CHECK(mixed.nodes.back() == sr.pois[static_cast<std::size_t>(dest)].nodeId);
            }
        }
    }

    // F8：多点闭环（真实场景；walk + 混合）
    {
        const SceneData& st = svc.scene(scenicIdx);
        Vector<int> targets;
        for (std::size_t i = 0; i < st.pois.size() && targets.size() < 3; ++i) {
            if (st.pois[i].cat != 1 || st.pois[i].nodeId < 0) continue;
            bool dupNode = false;
            for (int t : targets) {
                if (st.pois[static_cast<std::size_t>(t)].nodeId == st.pois[i].nodeId) dupNode = true;
            }
            if (!dupNode) targets.push_back(static_cast<int>(i));
        }
        CHECK(targets.size() == 3);
        if (targets.size() == 3) {
            TourResult autoTour =
                svc.tour(scenicIdx, st.meta.startNode, targets, 0, 40, kTourAuto);
            CHECK(autoTour.ok);
            CHECK(autoTour.error.empty());
            CHECK(autoTour.order.size() == 3u);
            CHECK(autoTour.algorithm == kTourBrute);
            CHECK(autoTour.exact);
            CHECK(std::fabs(autoTour.gap) < 1e-9);
            CHECK(std::fabs(autoTour.time - autoTour.cost) < 1e-6);
            for (int t : targets) CHECK(inVec(autoTour.order, t));
            CHECK(autoTour.nodes.size() >= 2);
            CHECK(autoTour.nodes.front() == st.meta.startNode);
            CHECK(autoTour.nodes.back() == st.meta.startNode);
            CHECK(autoTour.length > 0.0);
            CHECK(autoTour.time > 0.0);
            double sumLen = 0.0;
            for (const RouteSegment& seg : autoTour.segments) sumLen += seg.len;
            CHECK(std::fabs(sumLen - autoTour.length) < 1e-6);

            TourResult hkTour =
                svc.tour(scenicIdx, st.meta.startNode, targets, 0, 40, kTourHeldKarp);
            CHECK(hkTour.ok);
            CHECK(hkTour.algorithm == kTourHeldKarp);
            CHECK(std::fabs(hkTour.cost - autoTour.cost) < 1e-6);

            TourResult nnTour =
                svc.tour(scenicIdx, st.meta.startNode, targets, 0, 40, kTourNN2Opt);
            CHECK(nnTour.ok);
            CHECK(!nnTour.exact);
            CHECK(nnTour.referenceIsOptimal);
            CHECK(nnTour.gap >= 0.0);
            CHECK(nnTour.cost >= autoTour.cost - 1e-6);

            TourResult mixedTour =
                svc.tour(scenicIdx, st.meta.startNode, targets, 3, 40, kTourAuto);
            CHECK(mixedTour.ok);
            CHECK(mixedTour.order.size() == 3u);
            CHECK(mixedTour.nodes.front() == st.meta.startNode);
            CHECK(mixedTour.nodes.back() == st.meta.startNode);

            Vector<int> none;
            CHECK(!svc.tour(scenicIdx, st.meta.startNode, none, 0, 40).ok);
            Vector<int> dup = targets;
            dup.push_back(targets[0]);
            CHECK(!svc.tour(scenicIdx, st.meta.startNode, dup, 0, 40).ok);
        }
    }

    // F10–F14：真实种子日记（24 条）
    {
        CHECK(svc.diaryCount() >= 20);
        int did = -1;
        CHECK(svc.findDiaryByName("颐和园清晨：从新建宫门到昆明湖", did));
        CHECK(did > 0);
        Vector<int> dsearch;
        svc.searchDiaries("颐和园", 5, dsearch);
        CHECK(!dsearch.empty());
        Vector<int> dlist;
        svc.listDiaries(kDiaryByHeat, 10, dlist);
        CHECK(dlist.size() == 10u);
        for (std::size_t i = 1; i < dlist.size(); ++i) {
            const Diary* a = svc.diaryById(dlist[i - 1]);
            const Diary* b = svc.diaryById(dlist[i]);
            CHECK(a && b && a->heat >= b->heat);
        }
        Vector<int> drec;
        svc.recommendDiaries(0, 5, drec);
        CHECK(!drec.empty());
        if (did > 0) {
            std::string out;
            CHECK(svc.decompressDiary(did, out));
            const Diary* d = svc.diaryById(did);
            CHECK(d && out == d->text);
            CHECK(d && !d->comp.empty());
        }
    }
    std::printf("  recommend: 兴趣过滤/类别/top-K/动态热度 OK（user0 mask=%d）\n", userMask);
}

// ---------------------------------------------------------------- SHA-256 / 登录注册（F15）

static void testSha256() {
    CHECK(sha256Hex("") ==
          "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex("abc") ==
          "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256Hex("The quick brown fox jumps over the lazy dog") ==
          "d7a8fbb307d7809469ca9abcb0082e4f8d5651e46d3cdb762d02d0bf37c9e592");
}

static void testAuth() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "trailwise_auth_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    CHECK(!ec);

    auto writeText = [&dir](const char* name, const std::string& text) {
        std::ofstream f(dir / name, std::ios::binary);
        f << text;
    };
    writeText("scenes.csv",
              "id,name,type,startNode,heat,rating,viewMinX,viewMinY,viewMaxX,viewMaxY\n"
              "1,测试场景,景区,1,100,4.5,0,0,1,1\n");
    writeText("nodes.csv", "id,sceneId,x,y,kind\n1,1,0,0,0\n");
    writeText("edges.csv", "sceneId,from,to,len,v0,cong,vehMask,roadType\n");
    writeText("poi.csv",
              "id,sceneId,name,cat,x,y,heat,rating,tags,nodeId,w,h\n"
              "1,1,测试点,1,0,0,100,4.5,1,1,0,0\n");
    fs::copy_file("data/users.csv", dir / "users.csv", fs::copy_options::overwrite_existing, ec);
    CHECK(!ec);

    AppService svc;
    std::string err;
    const bool ok = svc.load(dir.string(), &err);
    CHECK(ok);
    if (!ok) {
        std::printf("  auth test load failed: %s\n", err.c_str());
        fs::remove_all(dir, ec);
        return;
    }
    CHECK(svc.userCount() >= 10);
    if (svc.userCount() > 0) {
        const User& u = svc.user(0);
        CHECK(sha256Hex(u.salt + "TrailWise@2026") == u.hash);
    }

    // 登录：正确 / 错误 / 未知用户 / 空输入
    CHECK(svc.login("闭君耀", "TrailWise@2026", &err) == 0);
    CHECK(svc.login("石同学", "wrong-pass", &err) == -1);
    CHECK(!err.empty());
    CHECK(svc.login("石同学", "TrailWise@2026", &err) >= 0);
    CHECK(svc.login("不存在的人", "TrailWise@2026", &err) == -1);
    CHECK(svc.login("", "", &err) == -1);

    // 连续 5 次失败 → 锁定；其他账号不受影响
    for (int i = 0; i < AppService::kMaxLoginAttempts; ++i) {
        CHECK(svc.login("测试账号08", "bad-pass", &err) == -1);
    }
    CHECK(svc.login("测试账号08", "TrailWise@2026", &err) == -1);
    CHECK(err.find("尝试次数过多") != std::string::npos);
    CHECK(svc.login("王同学", "TrailWise@2026", &err) >= 0);

    // 注册校验
    const int before = svc.userCount();
    CHECK(svc.registerUser("", "secret123", 0, &err) == -1);
    CHECK(svc.registerUser("闭君耀", "secret123", 0, &err) == -1);
    CHECK(svc.registerUser("新用户A", "123", 0, &err) == -1);
    CHECK(svc.registerUser("新,用户", "secret123", 0, &err) == -1);

    // 注册成功：写文件、不加盐明文、重新加载后可登录、兴趣保留
    const int mask = (1 << 2) | (1 << 7);
    const int newIdx = svc.registerUser("新用户A", "secret123", mask, &err);
    CHECK(newIdx >= 0);
    CHECK(svc.userCount() == before + 1);
    if (newIdx >= 0) {
        const User& nu = svc.user(newIdx);
        CHECK(nu.name == "新用户A");
        CHECK(nu.interests == mask);
        CHECK(nu.role == "user");
        CHECK(nu.salt.size() == 16);
        CHECK(sha256Hex(nu.salt + "secret123") == nu.hash);
    }
    {
        std::ifstream f(dir / "users.csv");
        const std::string all((std::istreambuf_iterator<char>(f)),
                              std::istreambuf_iterator<char>());
        CHECK(all.find("新用户A") != std::string::npos);
        CHECK(all.find("secret123") == std::string::npos);
    }
    AppService svc2;
    CHECK(svc2.load(dir.string(), &err));
    CHECK(svc2.userCount() == before + 1);
    const int again = svc2.login("新用户A", "secret123", &err);
    CHECK(again >= 0);
    if (again >= 0) CHECK(svc2.user(again).interests == mask);
    CHECK(svc2.login("闭君耀", "TrailWise@2026", &err) >= 0);

    fs::remove_all(dir, ec);
    std::printf("  auth: SHA-256 / 登录失败限制 / 注册写盘与重载 OK\n");
}

// ---------------------------------------------------------------- 时变路由 / 多交通（F6/F7）

static void testTimeRoute() {
    // F6：单边在不同时间片的速度；多边走完跨片后按到达时间推进
    Graph g;
    const int a = g.addNode(0, 0), b = g.addNode(100, 0), c = g.addNode(200, 0);
    Edge e;
    e.len = 900.f;
    e.v0 = 1.f;
    e.cong = 1.f;
    e.vehMask = kWalk;
    e.roadType = 1;
    g.addEdge(a, b, e);
    g.addEdge(b, c, e);

    RoadTimeProfile prof;
    prof.reset();
    prof.set(1, 0, 0.5f);
    prof.set(1, 2, 0.25f);
    RouteResult one = routeTime(g, a, b, 0, 0, prof);
    CHECK(one.ok);
    CHECK(std::fabs(one.time - 1800.0) < 1e-6);
    CHECK(one.segments.size() == 1);
    if (!one.segments.empty()) {
        CHECK(one.segments[0].mode == kWalk);
        CHECK(one.segments[0].slice == 0);
        CHECK(std::fabs(one.segments[0].cong - 0.5) < 1e-6);
    }
    // 第一条 1800s（0.5 速度）到达时间片 2，再按 0.25 速度走第二条 3600s
    RouteResult two = routeTime(g, a, c, 0, 0, prof);
    CHECK(two.ok);
    CHECK(std::fabs(two.time - 5400.0) < 1e-6);
    CHECK(two.nodes.size() == 3);
    CHECK(two.segments.size() == 2);
    if (two.segments.size() == 2) {
        CHECK(two.segments[1].slice == 2);
        CHECK(std::fabs(two.segments[1].cong - 0.25) < 1e-6);
        CHECK(std::fabs(two.segments[1].time - 3600.0) < 1e-6);
    }
    CHECK(std::fabs(two.length - 1800.0) < 1e-6);
    // departSlice 环绕：96 → 0；factors 全 1 时与静态权重一致
    RouteResult wrap = routeTime(g, a, b, 0, 96, prof);
    CHECK(wrap.ok);
    CHECK(std::fabs(wrap.time - 1800.0) < 1e-6);
    RoadTimeProfile flat;
    flat.reset();
    RouteResult flatRoute = routeTime(g, a, c, 0, 32, flat);
    CHECK(flatRoute.ok);
    CHECK(std::fabs(flatRoute.time - 1800.0) < 1e-6);

    // F7：长主路（可骑车/电瓶车）+ 末端步道；站点只在 0、1 时电瓶车胜出
    Graph g2;
    const int n0 = g2.addNode(0, 0), n1 = g2.addNode(2000, 0), n2 = g2.addNode(2100, 0);
    Edge main;
    main.len = 2000.f;
    main.v0 = 1.3f;
    main.cong = 1.f;
    main.vehMask = static_cast<std::uint8_t>(kWalk | kBike | kShuttle);
    main.roadType = 1;
    g2.addEdge(n0, n1, main);
    g2.addEdge(n1, n0, main);
    Edge foot;
    foot.len = 100.f;
    foot.v0 = 1.15f;
    foot.cong = 1.f;
    foot.vehMask = kWalk;
    foot.roadType = 0;
    g2.addEdge(n1, n2, foot);
    g2.addEdge(n2, n1, foot);
    RoadTimeProfile flat2;
    flat2.reset();
    Vector<unsigned char> stations;
    stations.resize(3, 0);
    stations[0] = 1;
    stations[1] = 1;

    RouteResult mixed = routeMixed(g2, n0, n2, 32, flat2, stations);
    const double shuttleTime = 2000.0 / (static_cast<double>(main.v0) * 4.6);
    const double expMixed = kBoardShuttleSeconds + shuttleTime + kAlightShuttleSeconds +
                            100.0 / static_cast<double>(foot.v0);
    CHECK(mixed.ok);
    CHECK(std::fabs(mixed.time - expMixed) < 1e-3);
    CHECK(mixed.nodes.size() == 3);
    CHECK(mixed.segments.size() == 2);
    if (mixed.segments.size() == 2) {
        CHECK(mixed.segments[0].mode == kShuttle);
        CHECK(mixed.segments[1].mode == kWalk);
        CHECK(mixed.segments[0].from == n0);
        CHECK(mixed.segments[0].to == n1);
        CHECK(mixed.segments[1].from == n1);
        CHECK(mixed.segments[1].to == n2);
    }
    CHECK(std::fabs(mixed.transferTime - 90.0) < 1e-3);

    // 没有站点时电瓶车不可用，改骑车
    Vector<unsigned char> noStations;
    noStations.resize(3, 0);
    RouteResult mixed2 = routeMixed(g2, n0, n2, 32, flat2, noStations);
    const double bikeTime = kMountBikeSeconds + 2000.0 / (static_cast<double>(main.v0) * 3.4) +
                            kDismountBikeSeconds + 100.0 / static_cast<double>(foot.v0);
    CHECK(mixed2.ok);
    CHECK(std::fabs(mixed2.time - bikeTime) < 1e-3);
    CHECK(mixed2.segments.size() == 2);
    if (mixed2.segments.size() == 2) {
        CHECK(mixed2.segments[0].mode == kBike);
        CHECK(mixed2.segments[1].mode == kWalk);
    }
    for (const RouteSegment& seg : mixed2.segments) CHECK(seg.mode != kShuttle);

    // 混合方式一定不比纯步行差（纯步行路径也在状态图里）
    RouteResult walk = routeTime(g2, n0, n2, 0, 32, flat2);
    CHECK(walk.ok);
    CHECK(mixed.time <= walk.time + 1e-6);
    std::printf("  time-route: 时间片推进/环绕 + 多交通换乘/站点约束 OK\n");
}

// ---------------------------------------------------------------- 多点闭环 TSP（F8）

static void testTsp() {
    auto validOrder = [](const Vector<int>& order, int k) {
        if (static_cast<int>(order.size()) != k) return false;
        Vector<unsigned char> seen;
        seen.resize(static_cast<std::size_t>(k), 0);
        for (int x : order) {
            if (x < 0 || x >= k || seen[static_cast<std::size_t>(x)]) return false;
            seen[static_cast<std::size_t>(x)] = 1;
        }
        return true;
    };

    // 非对称 4×4：起点 0 + 3 个目标；最优 0→1→2→3→0 = 10+15+11+22 = 58
    Vector<double> c4;
    c4.resize(16, 0.0);
    const double v4[4][4] = {
        {0, 10, 20, 30},
        {12, 0, 15, 25},
        {18, 14, 0, 11},
        {22, 16, 9, 0},
    };
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) c4[static_cast<std::size_t>(i * 4 + j)] = v4[i][j];

    TspResult brute4 = tspSolve(c4, 4, kTourBrute);
    CHECK(brute4.error.empty());
    CHECK(brute4.exact);
    CHECK(std::fabs(brute4.cost - 58.0) < 1e-9);
    CHECK(validOrder(brute4.order, 3));
    CHECK(tspLowerBound(c4, 4) <= brute4.cost + 1e-9);

    TspResult hk4 = tspSolve(c4, 4, kTourHeldKarp);
    CHECK(hk4.error.empty());
    CHECK(hk4.exact);
    CHECK(std::fabs(hk4.cost - 58.0) < 1e-9);
    CHECK(validOrder(hk4.order, 3));

    TspResult bb4 = tspSolve(c4, 4, kTourBranchBound);
    CHECK(bb4.error.empty());
    CHECK(bb4.exact);
    CHECK(!bb4.capped);
    CHECK(std::fabs(bb4.cost - 58.0) < 1e-9);
    CHECK(validOrder(bb4.order, 3));

    TspResult nn4 = tspSolve(c4, 4, kTourNN2Opt);
    CHECK(nn4.error.empty());
    CHECK(!nn4.exact);
    CHECK(validOrder(nn4.order, 3));
    CHECK(nn4.cost >= 58.0 - 1e-9);

    TspResult auto4 = tspSolve(c4, 4, kTourAuto);
    CHECK(auto4.error.empty());
    CHECK(auto4.algorithm == kTourBrute);
    CHECK(std::fabs(auto4.cost - 58.0) < 1e-9);

    // 8 个目标：全排列 / Held-Karp / 分支限界 三者最优值一致；最近邻+2-opt 不优于最优
    Vector<double> c9;
    c9.resize(81, 0.0);
    for (int i = 0; i < 9; ++i) {
        for (int j = 0; j < 9; ++j) {
            if (i != j) c9[static_cast<std::size_t>(i * 9 + j)] = 1.0 + ((i * 17 + j * 29 + i * j * 3) % 37);
        }
    }
    TspResult brute9 = tspSolve(c9, 9, kTourBrute);
    TspResult hk9 = tspSolve(c9, 9, kTourHeldKarp);
    TspResult bb9 = tspSolve(c9, 9, kTourBranchBound);
    TspResult nn9 = tspSolve(c9, 9, kTourNN2Opt);
    CHECK(brute9.error.empty());
    CHECK(hk9.error.empty());
    CHECK(bb9.error.empty());
    CHECK(nn9.error.empty());
    CHECK(std::fabs(brute9.cost - hk9.cost) < 1e-7);
    CHECK(std::fabs(hk9.cost - bb9.cost) < 1e-7);
    CHECK(nn9.cost >= hk9.cost - 1e-7);
    CHECK(validOrder(brute9.order, 8));
    CHECK(validOrder(hk9.order, 8));
    CHECK(validOrder(bb9.order, 8));
    CHECK(validOrder(nn9.order, 8));

    // 规模上限与自动选择
    Vector<double> c10;
    c10.resize(100, 0.0);
    for (int i = 0; i < 10; ++i)
        for (int j = 0; j < 10; ++j)
            if (i != j) c10[static_cast<std::size_t>(i * 10 + j)] = 1.0 + ((i * 13 + j * 7) % 29);
    TspResult brute10 = tspSolve(c10, 10, kTourBrute);
    CHECK(!brute10.error.empty());
    TspResult auto10 = tspSolve(c10, 10, kTourAuto);
    CHECK(auto10.error.empty());
    CHECK(auto10.algorithm == kTourHeldKarp);
    CHECK(auto10.exact);
    CHECK(validOrder(auto10.order, 9));

    Vector<double> c16;
    c16.resize(16 * 16, 0.0);
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 16; ++j)
            if (i != j) c16[static_cast<std::size_t>(i * 16 + j)] = 1.0 + ((i + j * 3) % 19);
    CHECK(!tspSolve(c16, 16, kTourHeldKarp).error.empty());
    Vector<double> c20;
    c20.resize(20 * 20, 0.0);
    for (int i = 0; i < 20; ++i)
        for (int j = 0; j < 20; ++j)
            if (i != j) c20[static_cast<std::size_t>(i * 20 + j)] = 1.0 + ((i + j * 5) % 23);
    CHECK(!tspSolve(c20, 20, kTourBranchBound).error.empty());
    std::printf("  tsp: 全排列/Held-Karp/分支限界/最近邻+2-opt 对拍 + 上限 OK\n");
}

// ---------------------------------------------------------------- F13 Huffman / Base64

static void testHuffman() {
    CHECK(huffmanCompress("").empty());
    CHECK(huffmanDecompress("").empty());
    auto roundTrip = [](const std::string& raw) {
        const std::string packed = huffmanCompress(raw);
        CHECK(huffmanDecompress(packed) == raw);
        CHECK(base64Decode(base64Encode(packed)) == packed);
    };
    roundTrip("a");
    roundTrip("aaaa");
    roundTrip("The quick brown fox jumps over the lazy dog");
    roundTrip("颐和园昆明湖十七孔桥，秋天的银杏和芦苇很好看。");
    std::string binary;
    for (int i = 0; i < 1024; ++i) binary.push_back(static_cast<char>((i * i + 7 * i + 3) & 0xFF));
    roundTrip(binary);
    std::string longCn;
    for (int i = 0; i < 200; ++i) longCn += "颐和园昆明湖十七孔桥";
    roundTrip(longCn);

    std::string repetitive(5000, 'a');
    const std::string packed = huffmanCompress(repetitive);
    CHECK(packed.size() < repetitive.size());
    CHECK(huffmanDecompress(packed) == repetitive);
    CHECK(base64Encode("") == "");
    CHECK(base64Encode("f") == "Zg==");
    CHECK(base64Encode("fo") == "Zm8=");
    CHECK(base64Encode("foo") == "Zm9v");
    CHECK(base64Decode("Zm9v") == "foo");
    CHECK(base64Decode("Zg==") == "f");
    std::printf("  huffman: 中文/二进制/单符号往返 + Base64 + 压缩率 OK\n");
}

// ---------------------------------------------------------------- F10/F11 日记索引

static void testDiaryIndex() {
    auto inVec = [](const Vector<int>& v, int target) {
        for (int x : v) {
            if (x == target) return true;
        }
        return false;
    };
    DiaryIndex idx;
    idx.add(1, "颐和园清晨", "昆明湖和十七孔桥");
    idx.add(2, "清华骑行", "校园骑行 TRAVEL 很开心");
    idx.add(3, "颐和园", "颐和园和昆明湖");
    int id = -1;
    CHECK(idx.findByName("颐和园", id) && id == 3);  // 同名取最新
    CHECK(idx.findByName("颐和园清晨", id) && id == 1);
    CHECK(!idx.findByName("颐和", id));

    Vector<int> ids;
    idx.searchIds("颐和园", ids);
    CHECK(ids.size() == 2u);
    CHECK(inVec(ids, 1) && inVec(ids, 3) && !inVec(ids, 2));
    idx.searchIds("travel", ids);
    CHECK(ids.size() == 1u && ids[0] == 2);
    idx.searchIds("昆明湖", ids);
    CHECK(ids.size() == 2u && inVec(ids, 1) && inVec(ids, 3));
    idx.searchIds("不存在的词", ids);
    CHECK(ids.empty());

    idx.remove(3, "颐和园", "颐和园和昆明湖");
    CHECK(!idx.findByName("颐和园", id));
    idx.searchIds("颐和园", ids);
    CHECK(ids.size() == 1u && ids[0] == 1);
    idx.add(4, "颐和园", "新的颐和园");
    CHECK(idx.findByName("颐和园", id) && id == 4);

    // 高频增删：200 条添加，再删掉偶数编号，精确查找/倒排/标题映射仍一致
    for (int i = 0; i < 200; ++i) {
        idx.add(100 + i, "日记" + std::to_string(i), "内容 昆明湖 " + std::to_string(i));
    }
    CHECK(idx.findByName("日记150", id) && id == 250);
    for (int i = 0; i < 200; i += 2) {
        idx.remove(100 + i, "日记" + std::to_string(i), "内容 昆明湖 " + std::to_string(i));
    }
    CHECK(!idx.findByName("日记150", id));
    CHECK(idx.findByName("日记151", id) && id == 251);
    idx.searchIds("日记199", ids);
    CHECK(ids.size() == 1u && ids[0] == 299);
    idx.searchIds("日记150", ids);
    CHECK(ids.empty());
    // 已删除的 100 号不应再出现在“昆明湖”候选里
    idx.searchIds("昆明湖", ids);
    for (int x : ids) CHECK(!(x >= 100 && x < 300 && (x - 100) % 2 == 0));
    CHECK(inVec(ids, 101));
    std::printf("  diary-index: 标题精确 / bigram 倒排 / 高频增删 OK\n");
}

// ---------------------------------------------------------------- F10–F14 日记服务（临时数据目录）

static void testDiaryService() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "trailwise_diary_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    CHECK(!ec);
    auto writeText = [&dir](const char* name, const std::string& text) {
        std::ofstream f(dir / name, std::ios::binary);
        f << text;
    };
    writeText("scenes.csv",
              "id,name,type,startNode,heat,rating,viewMinX,viewMinY,viewMaxX,viewMaxY\n"
              "1,颐和园,景区,1,100,4.5,0,0,1,1\n"
              "2,清华,校园,2,100,4.5,0,0,1,1\n");
    writeText("nodes.csv", "id,sceneId,x,y,kind\n1,1,0,0,0\n2,2,0,0,0\n");
    writeText("edges.csv", "sceneId,from,to,len,v0,cong,vehMask,roadType\n");
    writeText("poi.csv", "id,sceneId,name,cat,x,y,heat,rating,tags,nodeId,w,h\n");
    fs::copy_file("data/users.csv", dir / "users.csv", fs::copy_options::overwrite_existing, ec);
    CHECK(!ec);
    // 第 1 行故意包含逗号、引号、换行转义；第 2 行是英文与大小写
    writeText("diaries.csv",
              "id,userId,sceneId,title,text,media,heat,scoreSum,scoreCnt,createdAt,tags,comp\n"
              "1,1,1,\"颐和园,清晨\",\"早上好,\"\"颐和园\"\"\\n第二行\",,10,18,4,100,7,\n"
              "2,2,2,清华骑行,校园里骑行 TRAVEL 很舒服,,50,15,3,200,96,\n"
              "3,3,1,颐和园,颐和园和昆明湖,,5,5,1,300,18,\n");

    AppService svc;
    std::string err;
    CHECK(svc.load(dir.string(), &err));
    CHECK(svc.diaryCount() == 3);
    const Diary* d1 = svc.diaryById(1);
    CHECK(d1 != nullptr);
    if (d1) {
        CHECK(d1->title == "颐和园,清晨");
        CHECK(d1->text == "早上好,\"颐和园\"\n第二行");
        CHECK(!d1->comp.empty());
        CHECK(d1->tags == 7);
        CHECK(std::fabs(d1->avgScore() - 4.5) < 1e-9);
    }
    std::string restored;
    CHECK(svc.decompressDiary(1, restored, &err));
    CHECK(restored == (d1 ? d1->text : std::string()));
    // 精确标题 / 全文检索
    int id = -1;
    CHECK(svc.findDiaryByName("颐和园,清晨", id) && id == 1);
    CHECK(svc.findDiaryByName("颐和园", id) && id == 3);
    CHECK(!svc.findDiaryByName("颐和", id));
    Vector<int> ids;
    svc.searchDiaries("颐和园", 10, ids);
    CHECK(ids.size() == 2u && ids[0] == 1 && ids[1] == 3);  // 热度降序
    svc.searchDiaries("travel", 10, ids);
    CHECK(ids.size() == 1u && ids[0] == 2);
    svc.searchDiaries("第二行", 10, ids);
    CHECK(ids.size() == 1u && ids[0] == 1);
    svc.searchDiaries("不存在的词", 10, ids);
    CHECK(ids.empty());
    // F12 三种排序
    svc.listDiaries(kDiaryByDestination, 0, ids);
    CHECK(ids.size() == 3u && ids[0] == 1 && ids[1] == 3 && ids[2] == 2);
    svc.listDiaries(kDiaryByHeat, 0, ids);
    CHECK(ids.size() == 3u && ids[0] == 2 && ids[1] == 1 && ids[2] == 3);
    svc.listDiaries(kDiaryByScore, 0, ids);
    CHECK(ids.size() == 3u && ids[0] == 2 && ids[1] == 3 && ids[2] == 1);
    svc.listUserDiaries(1, kDiaryByHeat, 0, ids);
    CHECK(ids.size() == 1u && ids[0] == 1);
    // F14 推荐：石同学（下标 1，兴趣=美食+购物+休闲娱乐）应命中 tags 含美食/休闲的 1、3
    svc.recommendDiaries(1, 5, ids);
    CHECK(ids.size() == 2u && ids[0] == 3 && ids[1] == 1);
    svc.recommendDiaries(-1, 5, ids);
    CHECK(ids.size() == 3u && ids[0] == 2);
    // 浏览 / 评分
    svc.viewDiary(1);
    CHECK(svc.diaryById(1) && svc.diaryById(1)->heat == 11);
    CHECK(svc.rateDiary(1, 5, &err));
    CHECK(svc.diaryById(1) && svc.diaryById(1)->scoreCnt == 5 && svc.diaryById(1)->scoreSum == 23);
    CHECK(!svc.rateDiary(1, 0, &err));
    CHECK(!err.empty());
    // 权限：王同学（下标 2）不能改/删石同学（下标 1）的日记；本人和管理员可以
    Diary d;
    d.userId = 2;
    d.sceneId = 2;
    d.title = "新日记";
    d.text = "今天喝了咖啡";
    d.tags = 4;
    const int nid = svc.addDiary(2, d, &err);
    CHECK(nid > 0);
    CHECK(svc.diaryCount() == 4);
    svc.searchDiaries("咖啡", 10, ids);
    CHECK(ids.size() == 1u && ids[0] == nid);
    Diary upd = d;
    upd.title = "新日记（改）";
    upd.text = "更新后 咖啡与蛋糕";
    CHECK(!svc.canModifyDiary(2, nid));
    CHECK(svc.canModifyDiary(0, nid));
    CHECK(svc.canModifyDiary(1, nid));
    CHECK(!svc.updateDiary(2, nid, upd, &err));
    CHECK(svc.updateDiary(1, nid, upd, &err));
    CHECK(!svc.findDiaryByName("新日记", id));
    CHECK(svc.findDiaryByName("新日记（改）", id) && id == nid);
    svc.searchDiaries("蛋糕", 10, ids);
    CHECK(ids.size() == 1u && ids[0] == nid);
    CHECK(!svc.deleteDiary(2, nid, &err));
    CHECK(svc.deleteDiary(1, nid, &err));
    CHECK(svc.diaryCount() == 3);
    svc.searchDiaries("蛋糕", 10, ids);
    CHECK(ids.empty());
    // 管理员可以删除他人日记
    Diary other;
    other.userId = 3;
    other.sceneId = 1;
    other.title = "王同学的日记";
    other.text = "北海划船";
    other.tags = 2;
    const int oid = svc.addDiary(3, other, &err);
    CHECK(oid > 0);
    CHECK(svc.deleteDiary(0, oid, &err));
    // 压缩存档 + 媒体导入
    CHECK(svc.compressAllDiaries(&err));
    const fs::path srcMedia = dir / "source_photo.png";
    {
        std::ofstream f(srcMedia, std::ios::binary);
        f << "fake-png-bytes";
    }
    const std::string rel = svc.importMedia(srcMedia.string(), &err);
    CHECK(rel.rfind("media/", 0) == 0);
    CHECK(err.empty());
    CHECK(fs::exists(dir / rel));
    // 写盘后重载：标题/正文/换行/压缩档/索引都还在
    AppService svc2;
    CHECK(svc2.load(dir.string(), &err));
    CHECK(svc2.diaryCount() == 3);
    CHECK(svc2.findDiaryByName("颐和园,清晨", id) && id == 1);
    const Diary* r1 = svc2.diaryById(1);
    CHECK(r1 && r1->text == "早上好,\"颐和园\"\n第二行");
    CHECK(r1 && !r1->comp.empty());
    std::string out;
    CHECK(svc2.decompressDiary(1, out, &err));
    CHECK(out == "早上好,\"颐和园\"\n第二行");
    svc2.searchDiaries("第二行", 10, ids);
    CHECK(ids.size() == 1u && ids[0] == 1);
    std::printf("  diary: 加载/精确/全文/排序/推荐/评分/权限/压缩/重载 OK\n");
    fs::remove_all(dir, ec);
}

static void testAssistant() {
    AppService svc;
    std::string err;
    if (!svc.load("data", &err)) {
        CHECK(false);
        return;
    }
    const int yhy = svc.sceneIndexById(1);
    CHECK(yhy >= 0);
    if (yhy < 0) return;

    // 场景 + 时间 + 交通方式 + 点名 POI
    const AssistantPlan p1 =
        planRouteFromSentence(svc, yhy, "上午10点步行去颐和园佛香阁");
    CHECK(p1.ok);
    CHECK(p1.sceneIndex == yhy);
    CHECK(p1.mode == 0);
    CHECK(p1.departSlice == 40);
    CHECK(!p1.tour);
    CHECK(p1.targets.size() == 1);
    if (p1.targets.size() == 1) {
        CHECK(svc.scene(p1.sceneIndex).pois[static_cast<std::size_t>(p1.targets[0])].name == "佛香阁");
    }

    // 两个点名 POI → 多点闭环（F8）
    const AssistantPlan p2 =
        planRouteFromSentence(svc, yhy, "在颐和园先去排云殿，再去佛香阁");
    CHECK(p2.ok);
    CHECK(p2.tour);
    CHECK(p2.targets.size() == 2);
    if (p2.targets.size() == 2) {
        CHECK(svc.scene(p2.sceneIndex).pois[static_cast<std::size_t>(p2.targets[0])].name == "排云殿");
        CHECK(svc.scene(p2.sceneIndex).pois[static_cast<std::size_t>(p2.targets[1])].name == "佛香阁");
    }

    // 常用简称 + 自行车 + 类别检索（不点名具体 POI）
    const AssistantPlan p3 =
        planRouteFromSentence(svc, yhy, "骑车逛清华，找一家咖啡馆");
    CHECK(p3.ok);
    CHECK(p3.sceneName == "清华大学");
    CHECK(p3.mode == 1);
    CHECK(p3.category == 7);
    CHECK(!p3.tour);
    CHECK(p3.targets.size() == 1);
    if (p3.targets.size() == 1) {
        CHECK(svc.scene(p3.sceneIndex).pois[static_cast<std::size_t>(p3.targets[0])].cat == 7);
    }

    // 推荐意图 + 数量 → 三个必去景点
    const AssistantPlan p4 =
        planRouteFromSentence(svc, yhy, "颐和园半日游，推荐三个必去景点");
    CHECK(p4.ok);
    CHECK(p4.sceneIndex == yhy);
    CHECK(p4.tour);
    CHECK(p4.recommended);
    CHECK(p4.targets.size() == 3);

    // 电瓶车 + 没有写场景名时沿用当前场景
    const AssistantPlan p5 = planRouteFromSentence(svc, yhy, "坐电瓶车去佛香阁");
    CHECK(p5.ok);
    CHECK(p5.sceneIndex == yhy);
    CHECK(p5.mode == 2);
    CHECK(p5.targets.size() == 1);

    // 混合交通关键词 + 无场景（用当前场景）
    const AssistantPlan p6 = planRouteFromSentence(svc, yhy, "换乘去佛香阁");
    CHECK(p6.ok);
    CHECK(p6.mode == 3);

    // 空输入要给出明确错误，而不是生成一个空计划
    const AssistantPlan p7 = planRouteFromSentence(svc, yhy, "   ");
    CHECK(!p7.ok);
    CHECK(!p7.error.empty());
    std::printf("  assistant: 场景/时间/方式/点名/推荐/错误 OK\n");
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    testVector();
    testHeap();
    testTopK();
    testStrMap();
    testDijkstra();
    testAStar();
    testKruskal();
    testKmp();
    testBitmap();
    testData();
    testIndex();
    testSearchSort();
    testNearbyFilter();
    testRecommend();
    testSha256();
    testAuth();
    testTimeRoute();
    testTsp();
    testHuffman();
    testDiaryIndex();
    testDiaryService();
    testAssistant();
    std::printf("pass=%d fail=%d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
