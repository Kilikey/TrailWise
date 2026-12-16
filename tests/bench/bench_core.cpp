// E4–E7 对比实验：线性/堆 Dijkstra、时间片粒度、多交通状态扩展、TSP 四算法
// 用法：bench_core.exe [数据目录= data] [输出目录= docs/experiments] [E4|E5|E6|E7]
// 为避免修改生产代码，实验中的线性选择 Dijkstra 与时间片重采样只在本文件实现；
// 其余均调用生产实现（ds::route / ds::routeTime / ds::routeMixed / ds::tspSolve）。
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

#include "algo/Dijkstra.h"
#include "algo/TimeRoute.h"
#include "algo/TopK.h"
#include "algo/Tsp.h"
#include "core/Huffman.h"
#include "service/AppService.h"

using namespace ds;

namespace {

const char* kCsvHeader = "exp,algorithm,dataset,n,seed,ms,mem_mb,correct,note\n";

double nowMs() {
    using namespace std::chrono;
    return duration_cast<duration<double, std::milli>>(steady_clock::now().time_since_epoch())
        .count();
}

bool sameNodes(const Vector<int>& a, const Vector<int>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

bool validOrder(const Vector<int>& order, int k) {
    if (static_cast<int>(order.size()) != k) return false;
    Vector<unsigned char> seen;
    seen.resize(static_cast<std::size_t>(k), 0);
    for (int x : order) {
        if (x < 0 || x >= k || seen[static_cast<std::size_t>(x)]) return false;
        seen[static_cast<std::size_t>(x)] = 1;
    }
    return true;
}

// 候选目标：优先 1 景点 / 2 教学楼 / 9 图书馆，节点不重复；不够时放宽到所有带节点 POI
Vector<int> candidatePois(const SceneData& sc, int want) {
    Vector<int> out;
    Vector<unsigned char> usedNode;
    usedNode.resize(static_cast<std::size_t>(sc.graph.nodeCount()), 0);
    for (int pass = 0; pass < 2 && static_cast<int>(out.size()) < want; ++pass) {
        for (std::size_t i = 0; i < sc.pois.size() && static_cast<int>(out.size()) < want; ++i) {
            const Poi& p = sc.pois[i];
            if (p.nodeId < 0 || p.nodeId >= sc.graph.nodeCount()) continue;
            if (usedNode[static_cast<std::size_t>(p.nodeId)]) continue;
            if (pass == 0 && !(p.cat == 1 || p.cat == 2 || p.cat == 9)) continue;
            usedNode[static_cast<std::size_t>(p.nodeId)] = 1;
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

Vector<int> walkReachableTargets(AppService& svc, int sceneIdx, int want, int depA, int depB,
                                 const RoadTimeProfile& prof) {
    const SceneData& sc = svc.scene(sceneIdx);
    const Vector<int> cand = candidatePois(sc, want * 4);
    Vector<int> out;
    for (int idx : cand) {
        if (static_cast<int>(out.size()) >= want) break;
        const int node = sc.pois[static_cast<std::size_t>(idx)].nodeId;
        RouteResult a = routeTime(sc.graph, sc.meta.startNode, node, 0, depA, prof);
        RouteResult b = routeTime(sc.graph, sc.meta.startNode, node, 0, depB, prof);
        if (a.ok && b.ok) out.push_back(idx);
    }
    return out;
}

// 线性选择 Dijkstra（O(V^2)），只用于 E4 对照；权重与生产 route() 完全相同
RouteResult linearDijkstra(const Graph& g, int src, int dst, std::uint8_t mask) {
    RouteResult res;
    const int n = g.nodeCount();
    if (src < 0 || dst < 0 || src >= n || dst >= n) return res;
    const double kInf = 1e18;
    Vector<double> dist;
    Vector<int> prevNode, prevEdge;
    Vector<unsigned char> done;
    dist.resize(static_cast<std::size_t>(n), kInf);
    prevNode.resize(static_cast<std::size_t>(n), -1);
    prevEdge.resize(static_cast<std::size_t>(n), -1);
    done.resize(static_cast<std::size_t>(n), 0);
    dist[static_cast<std::size_t>(src)] = 0.0;
    for (int iter = 0; iter < n; ++iter) {
        int u = -1;
        double best = kInf;
        for (int v = 0; v < n; ++v) {
            if (!done[static_cast<std::size_t>(v)] &&
                dist[static_cast<std::size_t>(v)] < best) {
                best = dist[static_cast<std::size_t>(v)];
                u = v;
            }
        }
        if (u < 0 || best >= kInf * 0.5) break;
        done[static_cast<std::size_t>(u)] = 1;
        if (u == dst) break;
        for (int e = g.head(u); e != -1; e = g.nextEdge(e)) {
            const Edge& ed = g.edge(e);
            if ((ed.vehMask & mask) == 0) continue;
            const double nd = best + detail::weightOf(ed, mask, true);
            if (nd < dist[static_cast<std::size_t>(ed.to)]) {
                dist[static_cast<std::size_t>(ed.to)] = nd;
                prevNode[static_cast<std::size_t>(ed.to)] = u;
                prevEdge[static_cast<std::size_t>(ed.to)] = e;
            }
        }
    }
    if (dist[static_cast<std::size_t>(dst)] >= kInf * 0.5) return res;
    res.ok = true;
    for (int v = dst; v != -1; v = prevNode[static_cast<std::size_t>(v)]) res.nodes.push_back(v);
    for (std::size_t i = 0; i < res.nodes.size() / 2; ++i) {
        std::swap(res.nodes[i], res.nodes[res.nodes.size() - 1 - i]);
    }
    for (std::size_t i = 1; i < res.nodes.size(); ++i) {
        const int v = res.nodes[i];
        const int e = prevEdge[static_cast<std::size_t>(v)];
        if (e < 0) continue;
        const Edge& ed = g.edge(e);
        res.length += ed.len;
        res.time += detail::weightOf(ed, kWalk, true);
    }
    return res;
}

RoadTimeProfile resampleProfile(const RoadTimeProfile& base, int slices) {
    RoadTimeProfile p;
    p.reset();
    const int width = kTimeSlices / slices;  // 96 可被 8/16/32/96 整除
    for (int rt = 0; rt < kRoadTypeCount; ++rt) {
        for (int b = 0; b < slices; ++b) {
            double sum = 0.0;
            for (int i = 0; i < width; ++i) sum += base.at(rt, b * width + i);
            const double avg = sum / width;
            for (int i = 0; i < width; ++i) p.set(rt, b * width + i, static_cast<float>(avg));
        }
    }
    return p;
}

// 仅 E7 参考解：扩展到 k≤18 的 Held-Karp（生产算法按计划书限制在 k≤14）
TspResult heldKarpWideReference(const Vector<double>& c, int n) {
    TspResult res;
    res.algorithm = kTourHeldKarp;
    const int k = n - 1;
    if (k <= 0) {
        res.cost = 0.0;
        res.exact = true;
        return res;
    }
    const int states = 1 << k;
    const std::size_t cells = static_cast<std::size_t>(states) * static_cast<std::size_t>(k);
    Vector<double> dp;
    Vector<int> parent;
    dp.resize(cells, tsp_detail::kInf);
    parent.resize(cells, -1);
    auto idx = [k](int mask, int j) {
        return static_cast<std::size_t>(mask) * static_cast<std::size_t>(k) +
               static_cast<std::size_t>(j);
    };
    for (int j = 0; j < k; ++j) dp[idx(1 << j, j)] = tsp_detail::at(c, n, 0, j + 1);
    for (int mask = 1; mask < states; ++mask) {
        for (int j = 0; j < k; ++j) {
            if ((mask & (1 << j)) == 0) continue;
            const double cur = dp[idx(mask, j)];
            if (cur >= tsp_detail::kInf / 2) continue;
            for (int l = 0; l < k; ++l) {
                if (mask & (1 << l)) continue;
                const int nm = mask | (1 << l);
                const double nd = cur + tsp_detail::at(c, n, j + 1, l + 1);
                if (nd < dp[idx(nm, l)]) {
                    dp[idx(nm, l)] = nd;
                    parent[idx(nm, l)] = j;
                }
            }
        }
    }
    const int full = states - 1;
    double best = tsp_detail::kInf;
    int bestJ = -1;
    for (int j = 0; j < k; ++j) {
        const double cand = dp[idx(full, j)] + tsp_detail::at(c, n, j + 1, 0);
        if (cand < best) {
            best = cand;
            bestJ = j;
        }
    }
    if (bestJ < 0) {
        res.error = "扩展 Held-Karp 未找到可行闭环";
        return res;
    }
    Vector<int> rev;
    int mask = full;
    int j = bestJ;
    while (j >= 0) {
        rev.push_back(j);
        const int p = parent[idx(mask, j)];
        mask &= ~(1 << j);
        j = p;
    }
    for (std::size_t i = 0; i < rev.size() / 2; ++i) {
        std::swap(rev[i], rev[rev.size() - 1 - i]);
    }
    res.order = rev;
    res.cost = best;
    res.exact = true;
    return res;
}

// ---------------------------------------------------------------- E4

void runE4(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E4.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E4: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E4 Dijkstra: 线性选择 vs 二叉堆 ==\n");
    const int scenes[2] = {0, 105};
    const int kWant = 10;
    const int kReps = 3;
    for (int si : scenes) {
        const SceneData& sc = svc.scene(si);
        const int start = sc.meta.startNode;
        const Vector<int> cand = candidatePois(sc, kWant * 3);
        Vector<int> targets;
        for (int idx : cand) {
            if (static_cast<int>(targets.size()) >= kWant) break;
            const int node = sc.pois[static_cast<std::size_t>(idx)].nodeId;
            if (route(sc.graph, start, node, kWalk, true).ok) targets.push_back(idx);
        }
        if (targets.empty()) {
            std::printf("  %s: 无可达目标，跳过\n", sc.meta.name.c_str());
            continue;
        }
        double linTotal = 0.0, heapTotal = 0.0;
        double sampleRouteSec = 0.0;
        int matched = 0;
        for (int idx : targets) {
            const int node = sc.pois[static_cast<std::size_t>(idx)].nodeId;
            const double t0 = nowMs();
            RouteResult lastLin;
            for (int r = 0; r < kReps; ++r) lastLin = linearDijkstra(sc.graph, start, node, kWalk);
            const double linMs = nowMs() - t0;
            const double t1 = nowMs();
            RouteResult lastHeap;
            for (int r = 0; r < kReps; ++r) {
                lastHeap = route(sc.graph, start, node, kWalk, true);
            }
            const double heapMs = nowMs() - t1;
            linTotal += linMs;
            heapTotal += heapMs;
            sampleRouteSec = lastHeap.time;
            if (lastLin.ok && lastHeap.ok &&
                std::fabs(lastLin.time - lastHeap.time) < 1e-6 &&
                std::fabs(lastLin.length - lastHeap.length) < 1e-6) {
                ++matched;
            }
        }
        const int nq = static_cast<int>(targets.size());
        const double linMean = linTotal / (nq * kReps);
        const double heapMean = heapTotal / (nq * kReps);
        const bool okAll = matched == nq;
        const int V = sc.graph.nodeCount();
        const int E = sc.graph.edgeCount();
        std::printf("  %s: V=%d E=%d queries=%d rep=%d | linear %.3f ms, heap %.3f ms, speedup %.1fx | match %d/%d\n",
                    sc.meta.name.c_str(), V, E, nq, kReps, linMean, heapMean,
                    heapMean > 1e-9 ? linMean / heapMean : 0.0, matched, nq);
        std::fprintf(f,
                     "E4,线性选择,%s,%d,0,%.3f,0.0,%d,edges=%d;queries=%d;reps=%d;total_ms=%.2f;sample_route_sec=%.1f;note=O(V^2)\n",
                     sc.meta.name.c_str(), V, linMean, okAll ? 1 : 0, E, nq, kReps, linTotal,
                     sampleRouteSec);
        std::fprintf(f,
                     "E4,二叉堆,%s,%d,0,%.3f,0.0,%d,edges=%d;queries=%d;reps=%d;total_ms=%.2f;note=speedup=%.2fx_over_linear\n",
                     sc.meta.name.c_str(), V, heapMean, okAll ? 1 : 0, E, nq, kReps, heapTotal,
                     heapMean > 1e-9 ? linMean / heapMean : 0.0);
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ---------------------------------------------------------------- E5

void runE5(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E5.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E5: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E5 时变 Dijkstra: 时间片粒度 8/16/32/96 ==\n");
    const SceneData& sc = svc.scene(0);
    const int start = sc.meta.startNode;
    const RoadTimeProfile base = sc.congestion;
    const int deps[2] = {32, 40};  // 08:00 / 10:00
    const int kWant = 20;
    const Vector<int> targets = walkReachableTargets(svc, 0, kWant, deps[0], deps[1], base);
    const int nt = static_cast<int>(targets.size());
    const int routes = nt * 2;
    if (nt == 0) {
        std::printf("  无可用目标，跳过\n");
        std::fclose(f);
        return;
    }
    const int sList[4] = {8, 16, 32, 96};
    double meanMs[4] = {0, 0, 0, 0};
    int pathDiff[4] = {0, 0, 0, 0};
    double meanAbsErr[4] = {0, 0, 0, 0};
    double maxAbsErr[4] = {0, 0, 0, 0};
    double meanSignedErr[4] = {0, 0, 0, 0};
    int okCount[4] = {0, 0, 0, 0};
    Vector<double> refTime;
    refTime.resize(static_cast<std::size_t>(routes), 0.0);
    Vector<Vector<int>> refNodes;
    refNodes.resize(static_cast<std::size_t>(routes));

    // 先跑 96 作为参考，再跑 8/16/32
    const int order[4] = {3, 0, 1, 2};
    for (int oi = 0; oi < 4; ++oi) {
        const int idx = order[oi];
        const int S = sList[idx];
        RoadTimeProfile prof = resampleProfile(base, S);
        double totalMs = 0.0;
        for (int di = 0; di < 2; ++di) {
            for (int ti = 0; ti < nt; ++ti) {
                const int node = sc.pois[static_cast<std::size_t>(targets[ti])].nodeId;
                const double t0 = nowMs();
                RouteResult r = routeTime(sc.graph, start, node, 0, deps[di], prof);
                totalMs += nowMs() - t0;
                const int slot = di * nt + ti;
                if (idx == 3) {
                    if (r.ok) {
                        refTime[static_cast<std::size_t>(slot)] = r.time;
                        refNodes[static_cast<std::size_t>(slot)] = r.nodes;
                        ++okCount[idx];
                    }
                    continue;
                }
                if (!r.ok || refNodes[static_cast<std::size_t>(slot)].empty()) continue;
                ++okCount[idx];
                if (!sameNodes(r.nodes, refNodes[static_cast<std::size_t>(slot)])) ++pathDiff[idx];
                const double rt = refTime[static_cast<std::size_t>(slot)];
                const double signedErr = rt > 1e-9 ? (r.time - rt) / rt * 100.0 : 0.0;
                const double absErr = std::fabs(signedErr);
                meanAbsErr[idx] += absErr;
                meanSignedErr[idx] += signedErr;
                if (absErr > maxAbsErr[idx]) maxAbsErr[idx] = absErr;
            }
        }
        meanMs[idx] = totalMs / (nt * 2);
        if (idx == 3) {
            pathDiff[idx] = 0;
            meanAbsErr[idx] = 0.0;
            meanSignedErr[idx] = 0.0;
            maxAbsErr[idx] = 0.0;
            okCount[idx] = nt * 2;
        } else {
            meanAbsErr[idx] /= routes;
            meanSignedErr[idx] /= routes;
        }
    }
    for (int idx = 0; idx < 4; ++idx) {
        const int S = sList[idx];
        const int profileBytes = kRoadTypeCount * S * 4;
        const int correct = okCount[idx] == routes ? 1 : 0;
        std::printf("  S=%2d: mean %.3f ms | path_diff %d/%d | mean|dt|=%.2f%% max|dt|=%.2f%% | ok %d/%d\n",
                    S, meanMs[idx], pathDiff[idx], routes, meanAbsErr[idx], maxAbsErr[idx],
                    okCount[idx], routes);
        const std::string note =
            "depart=08:00;10:00;targets=" + std::to_string(nt) +
            ";routes=" + std::to_string(routes) +
            ";path_diff=" + std::to_string(pathDiff[idx]) +
            ";mean_abs_time_err=" + std::to_string(meanAbsErr[idx]) + "%" +
            ";mean_signed_time_err=" + std::to_string(meanSignedErr[idx]) + "%" +
            ";max_abs_time_err=" + std::to_string(maxAbsErr[idx]) + "%" +
            ";profile_bytes=" + std::to_string(profileBytes) +
            ";resampling=bucket_avg;ref=96";
        std::fprintf(f, "E5,时间片粒度%d,%s,%d,0,%.3f,%.3f,%d,%s\n",
                     S, sc.meta.name.c_str(), S, meanMs[idx],
                     static_cast<double>(profileBytes) / (1024.0 * 1024.0), correct,
                     note.c_str());
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ---------------------------------------------------------------- E6

void runE6(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E6.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E6: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E6 多交通状态扩展: 单层 V vs 混合 3V ==\n");
    const int scenes[2] = {0, 141};  // 颐和园 + 圆明园（后者有站点间电瓶车样本）
    const int kWant = 20;
    const int dep = 40;
    const char* modeNames[4] = {"步行(单层)", "自行车(单层)", "电瓶车(单层)", "混合(三层)"};
    for (int si : scenes) {
        const SceneData& sc = svc.scene(si);
        const int start = sc.meta.startNode;
        const RoadTimeProfile base = sc.congestion;
        Vector<int> targets = walkReachableTargets(svc, si, kWant, dep, dep, base);
        // 追加站点目标，保证电瓶车层被实际用到（圆明园有站点间电瓶车路线）
        for (std::size_t pi = 0; pi < sc.pois.size(); ++pi) {
            const Poi& p = sc.pois[pi];
            if (p.cat != 17 || p.nodeId < 0 || static_cast<int>(targets.size()) >= kWant + 5) continue;
            bool dup = false;
            for (int t : targets) if (t == static_cast<int>(pi)) dup = true;
            if (dup) continue;
            if (routeTime(sc.graph, start, p.nodeId, 0, dep, base).ok) {
                targets.push_back(static_cast<int>(pi));
            }
        }
        const int nt = static_cast<int>(targets.size());
        if (nt == 0) continue;
        const Graph& g = sc.graph;
        const int V = g.nodeCount();
        const int E = g.edgeCount();
        long long ew = 0, eb = 0, es = 0;
        for (int e = 0; e < E; ++e) {
            const std::uint8_t m = g.edge(e).vehMask;
            if (m & kWalk) ++ew;
            if (m & kBike) ++eb;
            if (m & kShuttle) ++es;
        }
        Vector<unsigned char> station;
        station.resize(static_cast<std::size_t>(V), 0);
        int stationCount = 0;
        for (const Poi& p : sc.pois) {
            if (p.cat == 17 && p.nodeId >= 0 && p.nodeId < V) {
                if (!station[static_cast<std::size_t>(p.nodeId)]) {
                    station[static_cast<std::size_t>(p.nodeId)] = 1;
                    ++stationCount;
                }
            }
        }
        const long long trans[4] = {
            ew,
            eb,
            es,
            ew + eb + es + 2LL * V + 2LL * stationCount,
        };
        const long long states[4] = {V, V, V, 3LL * V};
        std::printf("  %s: V=%d E=%d stations=%d\n", sc.meta.name.c_str(), V, E, stationCount);
        for (int mode = 0; mode < 4; ++mode) {
            double totalMs = 0.0, timeSum = 0.0, transferSum = 0.0;
            double walkSec = 0.0, bikeSec = 0.0, shuttleSec = 0.0;
            int ok = 0, withBike = 0, withShuttle = 0;
            for (int ti = 0; ti < nt; ++ti) {
                const int node = sc.pois[static_cast<std::size_t>(targets[ti])].nodeId;
                const double t0 = nowMs();
                RouteResult r = svc.routeTime(si, start, node, mode, dep);
                totalMs += nowMs() - t0;
                if (!r.ok) continue;
                ++ok;
                timeSum += r.time;
                transferSum += r.transferTime;
                if (mode == 3) {
                    bool hb = false, hs = false;
                    for (const RouteSegment& seg : r.segments) {
                        if (seg.mode == kWalk) walkSec += seg.time;
                        else if (seg.mode == kBike) { bikeSec += seg.time; hb = true; }
                        else if (seg.mode == kShuttle) { shuttleSec += seg.time; hs = true; }
                    }
                    if (hb) ++withBike;
                    if (hs) ++withShuttle;
                }
            }
            const double meanMs = totalMs / static_cast<double>(nt);
            const double meanTime = ok > 0 ? timeSum / ok : 0.0;
            const double meanTrans = ok > 0 ? transferSum / ok : 0.0;
            std::printf("    %s: states=%lld trans=%lld | %.3f ms/query | ok=%d/%d | mean_time=%.0fs transfer=%.0fs\n",
                        modeNames[mode], states[mode], trans[mode], meanMs, ok, nt, meanTime,
                        meanTrans);
            std::string note = "edges=" + std::to_string(E) +
                               ";targets=" + std::to_string(nt) +
                               ";transitions=" + std::to_string(trans[mode]) +
                               ";ok=" + std::to_string(ok) + "/" + std::to_string(nt) +
                               ";mean_time_sec=" + std::to_string(meanTime) +
                               ";mean_transfer_sec=" + std::to_string(meanTrans);
            if (mode == 3 && ok > 0) {
                note += ";walk_sec_per_route=" + std::to_string(walkSec / ok) +
                        ";bike_sec_per_route=" + std::to_string(bikeSec / ok) +
                        ";shuttle_sec_per_route=" + std::to_string(shuttleSec / ok) +
                        ";routes_with_bike=" + std::to_string(withBike) + "/" + std::to_string(ok) +
                        ";routes_with_shuttle=" + std::to_string(withShuttle) + "/" + std::to_string(ok);
            }
            std::fprintf(f, "E6,%s,%s,%lld,0,%.3f,0.0,%d,%s\n",
                         modeNames[mode], sc.meta.name.c_str(), states[mode], meanMs,
                         ok > 0 ? 1 : 0, note.c_str());
        }
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ---------------------------------------------------------------- E7

void runE7(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E7.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E7: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E7 TSP: 全排列 / Held-Karp / 分支限界 / 最近邻+2-opt ==\n");
    const SceneData& sc = svc.scene(0);
    const int start = sc.meta.startNode;
    const int kMax = 18;
    const int dep = 40;
    // 选 18 个与起点同 SCC 的 POI（能去能回），保证时间矩阵有限
    Vector<int> targets;
    const Vector<int> cand = candidatePois(sc, 200);
    for (int idx : cand) {
        if (static_cast<int>(targets.size()) >= kMax) break;
        const int node = sc.pois[static_cast<std::size_t>(idx)].nodeId;
        if (routeTime(sc.graph, start, node, 0, dep, sc.congestion).ok &&
            routeTime(sc.graph, node, start, 0, dep, sc.congestion).ok) {
            targets.push_back(idx);
        }
    }
    if (static_cast<int>(targets.size()) < kMax) {
        std::printf("  只找到 %d 个可闭环目标，E7 需要 %d 个；跳过\n",
                    static_cast<int>(targets.size()), kMax);
        std::fclose(f);
        return;
    }
    const int N = kMax + 1;
    Vector<int> nodes;
    nodes.reserve(static_cast<std::size_t>(N));
    nodes.push_back(start);
    for (int idx : targets) nodes.push_back(sc.pois[static_cast<std::size_t>(idx)].nodeId);
    Vector<double> full;
    full.resize(static_cast<std::size_t>(N) * static_cast<std::size_t>(N), 0.0);
    const double tBuild0 = nowMs();
    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < N; ++j) {
            if (i == j) continue;
            RouteResult r = routeTime(sc.graph, nodes[static_cast<std::size_t>(i)],
                                      nodes[static_cast<std::size_t>(j)], 0, dep, sc.congestion);
            if (!r.ok) {
                std::printf("  矩阵构建失败 pair %d->%d；跳过 E7\n", i, j);
                std::fclose(f);
                return;
            }
            full[static_cast<std::size_t>(i) * static_cast<std::size_t>(N) +
                 static_cast<std::size_t>(j)] = r.time;
        }
    }
    std::printf("  %s: %d 目标矩阵 %d 个有向对，构建 %.1f ms\n", sc.meta.name.c_str(), kMax,
                N * (N - 1), nowMs() - tBuild0);

    const int ks[] = {4, 6, 8, 10, 12, 14, 16, 18};
    const int kAlgs[4] = {kTourBrute, kTourHeldKarp, kTourBranchBound, kTourNN2Opt};
    const char* kAlgNames[4] = {"全排列", "Held-Karp", "分支限界", "最近邻+2-opt"};
    for (int k : ks) {
        const int n = k + 1;
        Vector<double> sub;
        sub.resize(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), 0.0);
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                sub[static_cast<std::size_t>(i) * static_cast<std::size_t>(n) +
                    static_cast<std::size_t>(j)] =
                    full[static_cast<std::size_t>(i) * static_cast<std::size_t>(N) +
                         static_cast<std::size_t>(j)];
            }
        }
        double ms[4] = {0, 0, 0, 0};
        TspResult res[4];
        bool ran[4] = {false, false, false, false};
        for (int ai = 0; ai < 4; ++ai) {
            const int alg = kAlgs[ai];
            if (alg == kTourBrute && k > 8) continue;
            if (alg == kTourHeldKarp && k > 14) continue;
            if (alg == kTourBranchBound && k > 18) continue;
            const double t0 = nowMs();
            res[ai] = tspSolve(sub, n, alg);
            ms[ai] = nowMs() - t0;
            ran[ai] = res[ai].error.empty();
            if (!ran[ai]) {
                std::printf("  k=%d %s 失败: %s\n", k, kAlgNames[ai], res[ai].error.c_str());
            }
        }
        // 参考解：k<=8 全排列；k<=14 Held-Karp；k>14 用实验用的扩展 Held-Karp（不改变生产限制）
        double refCost = 0.0;
        std::string refKind;
        bool refOptimal = false;
        if (k <= 8 && ran[0]) {
            refCost = res[0].cost;
            refKind = "全排列";
            refOptimal = true;
        } else if (k <= 14 && ran[1]) {
            refCost = res[1].cost;
            refKind = "Held-Karp";
            refOptimal = true;
        } else if (k > 14) {
            const TspResult wide = heldKarpWideReference(sub, n);
            if (!wide.error.empty()) {
                std::printf("  k=%d 扩展 Held-Karp 参考失败: %s\n", k, wide.error.c_str());
            } else {
                refCost = wide.cost;
                refKind = "扩展Held-Karp(实验)";
                refOptimal = true;
            }
        } else {
            refCost = tspLowerBound(sub, n);
            refKind = "下界";
            refOptimal = false;
        }
        std::printf("  k=%2d ref=%.1fs(%s)%s |", k, refCost, refKind.c_str(),
                    refOptimal ? " 最优" : "");
        for (int ai = 0; ai < 4; ++ai) {
            if (!ran[ai]) continue;
            const TspResult& rr = res[ai];
            const bool valid = validOrder(rr.order, k);
            const double recost = valid ? tsp_detail::tourCost(sub, n, rr.order) : -1.0;
            bool correct = valid && std::fabs(recost - rr.cost) < 1e-6;
            if (rr.exact && refOptimal) correct = correct && std::fabs(rr.cost - refCost) < 1e-5;
            double gap = 0.0;
            if (!rr.exact) {
                const double base = refOptimal ? refCost : tspLowerBound(sub, n);
                gap = base > 1e-9 ? (rr.cost - base) / base * 100.0 : 0.0;
                if (gap < 0.0) gap = 0.0;
            }
            std::string orderText;
            for (std::size_t oi = 0; oi < rr.order.size(); ++oi) {
                if (oi) orderText += "-";
                orderText += std::to_string(rr.order[oi] + 1);
            }
            std::string note = "cost=" + std::to_string(rr.cost) +
                               ";ref=" + std::to_string(refCost) +
                               ";ref_kind=" + refKind +
                               ";gap=" + std::to_string(gap) + "%" +
                               ";exact=" + std::to_string(rr.exact ? 1 : 0) +
                               ";capped=" + std::to_string(rr.capped ? 1 : 0) +
                               ";order=" + orderText;
            note += std::string(";ref_optimal=") + (refOptimal ? "1" : "0");
            const double memMb = (kAlgs[ai] == kTourHeldKarp)
                                     ? 12.0 * static_cast<double>(1 << k) * k / (1024.0 * 1024.0)
                                     : 0.0;
            std::fprintf(f, "E7,%s,%s,%d,0,%.3f,%.2f,%d,%s\n",
                         kAlgNames[ai], sc.meta.name.c_str(), k, ms[ai], memMb,
                         correct ? 1 : 0, note.c_str());
            std::printf(" %s %.2fms(gap %.1f%%)", kAlgNames[ai], ms[ai], gap);
        }
        std::printf("\n");
    }

    // 近似质量：从 18 个目标里随机抽 k 个（20 个子集），比较最近邻+2-opt 与 Held-Karp 最优
    std::printf("  近似质量（20 个子集，seed=42）:\n");
    unsigned int rng = 42u;
    auto nextRand = [&rng]() {
        rng = rng * 1664525u + 1013904223u;
        return rng;
    };
    const int qKs[] = {8, 10, 12, 14};
    for (int k : qKs) {
        const int n = k + 1;
        double nnMsTotal = 0.0, hkMsTotal = 0.0;
        double sumGap = 0.0, maxGap = 0.0;
        int suboptimal = 0;
        const int subsets = 20;
        for (int s = 0; s < subsets; ++s) {
            Vector<int> pool;
            for (int i = 0; i < kMax; ++i) pool.push_back(i);
            for (int i = 0; i < k; ++i) {
                const int j = i + static_cast<int>(nextRand() % static_cast<unsigned int>(kMax - i));
                std::swap(pool[static_cast<std::size_t>(i)], pool[static_cast<std::size_t>(j)]);
            }
            Vector<int> mapIdx;
            mapIdx.push_back(0);
            for (int i = 0; i < k; ++i) mapIdx.push_back(pool[static_cast<std::size_t>(i)] + 1);
            Vector<double> sub;
            sub.resize(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), 0.0);
            for (int i = 0; i < n; ++i) {
                for (int j = 0; j < n; ++j) {
                    sub[static_cast<std::size_t>(i) * static_cast<std::size_t>(n) +
                        static_cast<std::size_t>(j)] =
                        full[static_cast<std::size_t>(mapIdx[static_cast<std::size_t>(i)]) *
                                 static_cast<std::size_t>(N) +
                             static_cast<std::size_t>(mapIdx[static_cast<std::size_t>(j)])];
                }
            }
            const double t0 = nowMs();
            TspResult nn = tspSolve(sub, n, kTourNN2Opt);
            nnMsTotal += nowMs() - t0;
            const double t1 = nowMs();
            TspResult hk = tspSolve(sub, n, kTourHeldKarp);
            hkMsTotal += nowMs() - t1;
            if (nn.error.empty() && hk.error.empty() && hk.cost > 1e-9) {
                const double gap = (nn.cost - hk.cost) / hk.cost * 100.0;
                sumGap += gap;
                if (gap > maxGap) maxGap = gap;
                if (gap > 1e-9) ++suboptimal;
            }
        }
        const double meanGap = sumGap / subsets;
        std::printf("    k=%2d: 20 子集 mean_gap=%.2f%% max=%.2f%% 非最优=%d/20 | NN %.3f ms HK %.3f ms\n",
                    k, meanGap, maxGap, suboptimal, nnMsTotal / subsets, hkMsTotal / subsets);
        const std::string note =
            "subsets=20;seed=42;mean_gap=" + std::to_string(meanGap) + "%" +
            ";max_gap=" + std::to_string(maxGap) + "%" +
            ";suboptimal=" + std::to_string(suboptimal) + "/" + std::to_string(subsets) +
            ";mean_hk_ms=" + std::to_string(hkMsTotal / subsets) +
            ";ref=Held-Karp最优";
        std::fprintf(f, "E7,最近邻+2-opt(20子集),%s,%d,42,%.4f,0.0,1,%s\n",
                     sc.meta.name.c_str(), k, nnMsTotal / subsets, note.c_str());
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ================================================================ E1 / E2：排序与 top-K

struct BenchRng {
    std::uint64_t s;
    explicit BenchRng(std::uint64_t seed) : s(seed ? seed : 1) {}
    std::uint32_t next() {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<std::uint32_t>(s >> 32);
    }
    int nextInt(int n) {
        return n > 0 ? static_cast<int>(next() % static_cast<std::uint32_t>(n)) : 0;
    }
};

std::string asciiLower(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

bool containsIgnoreCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    return asciiLower(haystack).find(asciiLower(needle)) != std::string::npos;
}

Vector<int> makeRandomInts(int n, std::uint64_t seed) {
    BenchRng rng(seed);
    Vector<int> out;
    out.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) out.push_back(static_cast<int>(rng.next() >> 1));
    return out;
}

Vector<int> collectPoiHeat(const AppService& svc) {
    Vector<int> out;
    for (int s = 0; s < svc.sceneCount(); ++s) {
        const SceneData& sc = svc.scene(s);
        for (const Poi& p : sc.pois) out.push_back(static_cast<int>(std::llround(p.heat)));
    }
    return out;
}

bool isSortedAsc(const Vector<int>& a) {
    for (std::size_t i = 1; i < a.size(); ++i) {
        if (a[i - 1] > a[i]) return false;
    }
    return true;
}

bool sameInts(const Vector<int>& a, const Vector<int>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

void insertionSortRange(int* a, int lo, int hi) {
    for (int i = lo + 1; i <= hi; ++i) {
        const int v = a[i];
        int j = i - 1;
        while (j >= lo && a[j] > v) {
            a[j + 1] = a[j];
            --j;
        }
        a[j + 1] = v;
    }
}

void bubbleSort(Vector<int>& a) {
    const int n = static_cast<int>(a.size());
    if (n < 2) return;
    bool changed = true;
    for (int end = n - 1; end > 0 && changed; --end) {
        changed = false;
        for (int i = 0; i < end; ++i) {
            if (a[static_cast<std::size_t>(i)] > a[static_cast<std::size_t>(i + 1)]) {
                std::swap(a[static_cast<std::size_t>(i)], a[static_cast<std::size_t>(i + 1)]);
                changed = true;
            }
        }
    }
}

void insertionSort(Vector<int>& a) {
    if (a.size() > 1) insertionSortRange(a.data(), 0, static_cast<int>(a.size()) - 1);
}

void quickSortRange(int* a, int lo, int hi) {
    if (hi - lo < 16) {
        insertionSortRange(a, lo, hi);
        return;
    }
    const int mid = lo + (hi - lo) / 2;
    if (a[mid] < a[lo]) std::swap(a[mid], a[lo]);
    if (a[hi] < a[lo]) std::swap(a[hi], a[lo]);
    if (a[hi] < a[mid]) std::swap(a[hi], a[mid]);
    const int pivot = a[mid];
    int i = lo - 1;
    int j = hi + 1;
    for (;;) {
        do {
            ++i;
        } while (a[i] < pivot);
        do {
            --j;
        } while (a[j] > pivot);
        if (i >= j) break;
        std::swap(a[i], a[j]);
    }
    quickSortRange(a, lo, j);
    quickSortRange(a, j + 1, hi);
}

void quickSort(Vector<int>& a) {
    if (a.size() > 1) quickSortRange(a.data(), 0, static_cast<int>(a.size()) - 1);
}

void mergeSortRange(int* a, int* tmp, int lo, int hi) {
    if (lo >= hi) return;
    const int mid = lo + (hi - lo) / 2;
    mergeSortRange(a, tmp, lo, mid);
    mergeSortRange(a, tmp, mid + 1, hi);
    int i = lo, j = mid + 1, k = lo;
    while (i <= mid && j <= hi) tmp[k++] = a[i] <= a[j] ? a[i++] : a[j++];
    while (i <= mid) tmp[k++] = a[i++];
    while (j <= hi) tmp[k++] = a[j++];
    for (int t = lo; t <= hi; ++t) a[t] = tmp[t];
}

void heapSiftDown(int* a, int n, int i) {
    for (;;) {
        const int l = i * 2 + 1;
        const int r = l + 1;
        int m = i;
        if (l < n && a[l] > a[m]) m = l;
        if (r < n && a[r] > a[m]) m = r;
        if (m == i) break;
        std::swap(a[i], a[m]);
        i = m;
    }
}

void heapSort(Vector<int>& a) {
    const int n = static_cast<int>(a.size());
    if (n < 2) return;
    for (int i = n / 2 - 1; i >= 0; --i) heapSiftDown(a.data(), n, i);
    for (int end = n - 1; end > 0; --end) {
        std::swap(a[0], a[static_cast<std::size_t>(end)]);
        heapSiftDown(a.data(), end, 0);
    }
}

// kind：0 冒泡 / 1 插入 / 2 快排 / 3 归并 / 4 堆排 / 5 std::sort；extraBytes 为该算法的额外数组
void runSortCase(FILE* f, const char* alg, const char* dataset, int seed, const Vector<int>& data,
                 int reps, int kind, double extraBytes) {
    const int n = static_cast<int>(data.size());
    Vector<int> ref = data;
    std::sort(ref.begin(), ref.end());
    Vector<int> a;
    double totalMs = 0.0;
    bool ok = true;
    for (int rep = 0; rep < reps; ++rep) {
        a = data;
        Vector<int> tmp;
        if (kind == 3) tmp.resize(a.size());
        const double t0 = nowMs();
        switch (kind) {
            case 0: bubbleSort(a); break;
            case 1: insertionSort(a); break;
            case 2: quickSort(a); break;
            case 3: mergeSortRange(a.data(), tmp.data(), 0, n - 1); break;
            case 4: heapSort(a); break;
            default: std::sort(a.begin(), a.end()); break;
        }
        totalMs += nowMs() - t0;
        if (!isSortedAsc(a) || !sameInts(a, ref)) ok = false;
    }
    const double ms = totalMs / reps;
    const double memMb = extraBytes / (1024.0 * 1024.0);
    std::printf("  %-22s %-22s n=%7d reps=%d %.3f ms %s\n", alg, dataset, n, reps, ms,
                ok ? "OK" : "WRONG");
    std::fprintf(f, "E1,%s,%s,%d,%d,%.4f,%.4f,%d,reps=%d;extra_mem=%.0fbytes\n", alg, dataset, n,
                 seed, ms, memMb, ok ? 1 : 0, reps, extraBytes);
}

double timeStdVectorSort(const Vector<int>& data, int reps, bool useQuick) {
    const std::size_t n = data.size();
    double total = 0.0;
    for (int rep = 0; rep < reps; ++rep) {
        std::vector<int> a(data.begin(), data.end());
        const double t0 = nowMs();
        if (useQuick) quickSortRange(a.data(), 0, static_cast<int>(n) - 1);
        else std::sort(a.begin(), a.end());
        total += nowMs() - t0;
    }
    return total / reps;
}

void runE1(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E1.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E1: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E1 排序：冒泡 / 插入 / 快排 / 归并 / 堆排 / std::sort ==\n");
    const int sizes[] = {1000, 5000, 20000, 100000, 200000};
    for (int n : sizes) {
        const Vector<int> data = makeRandomInts(n, 12345u + static_cast<unsigned int>(n));
        if (n <= 20000) {
            const int reps = n <= 5000 ? 3 : 1;
            runSortCase(f, "冒泡排序", "随机整数", 42, data, reps, 0, 0.0);
            runSortCase(f, "插入排序", "随机整数", 42, data, reps, 1, 0.0);
        }
        const int reps = n <= 100000 ? 3 : 2;
        runSortCase(f, "快速排序", "随机整数", 42, data, reps, 2, 0.0);
        runSortCase(f, "归并排序", "随机整数", 42, data, reps, 3,
                    4.0 * static_cast<double>(n));
        runSortCase(f, "堆排序", "随机整数", 42, data, reps, 4, 0.0);
        runSortCase(f, "std::sort", "随机整数", 42, data, reps, 5, 0.0);
    }

    const Vector<int> heat = collectPoiHeat(svc);
    runSortCase(f, "快速排序", "POI热度(全部)", 42, heat, 3, 2, 0.0);
    runSortCase(f, "归并排序", "POI热度(全部)", 42, heat, 3, 3, 4.0 * heat.size());
    runSortCase(f, "堆排序", "POI热度(全部)", 42, heat, 3, 4, 0.0);
    runSortCase(f, "std::sort", "POI热度(全部)", 42, heat, 3, 5, 0.0);
    Vector<int> heatSub = heat;
    heatSub.resize(5000);
    runSortCase(f, "冒泡排序", "POI热度(前5000)", 42, heatSub, 1, 0, 0.0);
    runSortCase(f, "插入排序", "POI热度(前5000)", 42, heatSub, 1, 1, 0.0);

    // 容器对照：同一份随机数据，分别用 ds::Vector 与 std::vector 承载
    const Vector<int> big = makeRandomInts(200000, 777u);
    const int reps = 2;
    const double vecQuick = timeStdVectorSort(big, reps, true);
    const double vecStd = timeStdVectorSort(big, reps, false);
    std::printf("  %-22s %-22s n=%7d reps=%d %.3f ms (容器对照)\n", "快速排序(std::vector)",
                "随机整数", 200000, reps, vecQuick);
    std::printf("  %-22s %-22s n=%7d reps=%d %.3f ms (容器对照)\n", "std::sort(std::vector)",
                "随机整数", 200000, reps, vecStd);
    std::fprintf(f, "E1,%s,%s,%d,%d,%.4f,0.0,1,reps=%d;container=std::vector\n",
                 "快速排序(std::vector)", "随机整数", 200000, 42, vecQuick, reps);
    std::fprintf(f, "E1,%s,%s,%d,%d,%.4f,0.0,1,reps=%d;container=std::vector\n",
                 "std::sort(std::vector)", "随机整数", 200000, 42, vecStd, reps);
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

void runE2(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E2.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E2: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E2 top-K：全排序 vs 小顶堆 ==\n");

    const Vector<int> heat = collectPoiHeat(svc);
    const Vector<int> rnd = makeRandomInts(1000000, 2026u);
    struct Case {
        const char* name;
        const Vector<int>* data;
        const int* ks;
        int kc;
        int reps;
    };
    const int kSmall[] = {10, 100, 1000};
    const int kBig[] = {10, 100, 1000, 10000};
    const Case cases[] = {
        {"POI热度(全部)", &heat, kSmall, 3, 5},
        {"随机整数(1M)", &rnd, kBig, 4, 3},
    };
    for (const Case& c : cases) {
        const Vector<int>& data = *c.data;
        const int n = static_cast<int>(data.size());
        Vector<int> ref = data;
        std::sort(ref.begin(), ref.end(), [](int a, int b) { return a > b; });
        for (int ki = 0; ki < c.kc; ++ki) {
            const int k = c.ks[ki];
            double fullStdMs = 0.0, fullHeapMs = 0.0, topKMs = 0.0;
            bool okStd = true, okHeap = true, okTop = true;
            for (int rep = 0; rep < c.reps; ++rep) {
                Vector<int> a = data;
                Vector<int> out;
                double t0 = nowMs();
                std::sort(a.begin(), a.end(), [](int x, int y) { return x > y; });
                a.resize(static_cast<std::size_t>(k));
                fullStdMs += nowMs() - t0;
                for (int i = 0; i < k; ++i) {
                    if (a[static_cast<std::size_t>(i)] != ref[static_cast<std::size_t>(i)]) okStd = false;
                }
                a = data;
                t0 = nowMs();
                heapSort(a);
                out.resize(static_cast<std::size_t>(k));
                for (int i = 0; i < k; ++i) {
                    out[static_cast<std::size_t>(i)] = a[a.size() - 1 - static_cast<std::size_t>(i)];
                }
                fullHeapMs += nowMs() - t0;
                for (int i = 0; i < k; ++i) {
                    if (out[static_cast<std::size_t>(i)] != ref[static_cast<std::size_t>(i)]) okHeap = false;
                }
                auto key = [](int v) { return v; };
                t0 = nowMs();
                ds::topK(data, k, key, out);
                topKMs += nowMs() - t0;
                if (static_cast<int>(out.size()) != k) okTop = false;
                for (int i = 0; i < k && i < static_cast<int>(out.size()); ++i) {
                    if (out[static_cast<std::size_t>(i)] != ref[static_cast<std::size_t>(i)]) okTop = false;
                }
            }
            fullStdMs /= c.reps;
            fullHeapMs /= c.reps;
            topKMs /= c.reps;
            std::printf("  %s k=%5d | full std %.3f ms, full heap %.3f ms, topK %.4f ms | speedup %.1fx\n",
                        c.name, k, fullStdMs, fullHeapMs, topKMs, topKMs > 1e-9 ? fullStdMs / topKMs : 0.0);
            const double fullMem = 0.0;
            std::fprintf(f, "E2,%s,%s,%d,42,%.4f,%.4f,%d,%s\n", "全排序(std::sort)", c.name, n,
                         fullStdMs, fullMem, okStd ? 1 : 0,
                         ("k=" + std::to_string(k) + ";full_sort=1;speedup_vs_topk=" +
                          std::to_string(topKMs > 1e-9 ? fullStdMs / topKMs : 0.0))
                             .c_str());
            std::fprintf(f, "E2,%s,%s,%d,42,%.4f,%.4f,%d,%s\n", "全排序(自研堆排)", c.name, n,
                         fullHeapMs, fullMem, okHeap ? 1 : 0,
                         ("k=" + std::to_string(k) + ";full_sort=1;speedup_vs_topk=" +
                          std::to_string(topKMs > 1e-9 ? fullStdMs / topKMs : 0.0))
                             .c_str());
            std::fprintf(f, "E2,%s,%s,%d,42,%.4f,%.4f,%d,%s\n", "top-K(ds::topK)", c.name, n,
                         topKMs, 4.0 * static_cast<double>(k) / (1024.0 * 1024.0), okTop ? 1 : 0,
                         ("k=" + std::to_string(k) + ";heap_size=K;speedup_vs_std_sort=" +
                          std::to_string(topKMs > 1e-9 ? fullStdMs / topKMs : 0.0))
                             .c_str());
        }
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ================================================================ E3：查找结构与索引内存

Vector<int> uniqueSortedIds(const Vector<int>& ids) {
    Vector<int> c = ids;
    std::sort(c.begin(), c.end());
    Vector<int> out;
    for (int x : c) {
        if (out.empty() || out.back() != x) out.push_back(x);
    }
    return out;
}

bool sameIdSet(const Vector<int>& a, const Vector<int>& b) {
    return sameInts(uniqueSortedIds(a), uniqueSortedIds(b));
}

bool utf8Continuation(unsigned char c) { return (c & 0xC0) == 0x80; }

void addUniqueQuery(Vector<std::string>& list, const std::string& q, int want) {
    if (static_cast<int>(list.size()) >= want || q.size() < 2) return;
    for (const std::string& s : list) {
        if (s == q) return;
    }
    list.push_back(q);
}

std::string pickMiddleSubstr(const std::string& name, BenchRng& rng) {
    if (name.size() < 2) return std::string();
    Vector<std::size_t> starts;
    for (std::size_t i = 0; i < name.size(); ++i) {
        if (!utf8Continuation(static_cast<unsigned char>(name[i]))) starts.push_back(i);
    }
    if (starts.size() < 2) return std::string();
    const std::size_t si = 1 + static_cast<std::size_t>(rng.nextInt(static_cast<int>(starts.size()) - 1));
    const std::size_t p = starts[si];
    std::size_t take = std::min<std::size_t>(3, name.size() - p);
    if (take < 2) return std::string();
    if (p + take < name.size() && utf8Continuation(static_cast<unsigned char>(name[p + take]))) {
        take = 2;  // 不把一个 UTF-8 字符截成半个（字节检索本身允许，但这里保持可读）
    }
    return name.substr(p, take);
}

void buildNameQueries(const Vector<std::string>& names, int want, Vector<std::string>& exact,
                      Vector<std::string>& prefix, Vector<std::string>& substr) {
    exact.clear();
    prefix.clear();
    substr.clear();
    if (names.empty()) return;
    BenchRng rng(20261216u);
    const int n = static_cast<int>(names.size());
    for (int t = 0; t < n * 8 + 100; ++t) {
        if (static_cast<int>(exact.size()) >= want && static_cast<int>(prefix.size()) >= want &&
            static_cast<int>(substr.size()) >= want) {
            break;
        }
        const std::string& nm = names[static_cast<std::size_t>(rng.nextInt(n))];
        addUniqueQuery(exact, nm, want);
        if (nm.size() >= 3) addUniqueQuery(prefix, nm.substr(0, std::min<std::size_t>(6, nm.size())), want);
        if (static_cast<int>(substr.size()) < want) addUniqueQuery(substr, pickMiddleSubstr(nm, rng), want);
    }
    // 兜底：顺序扫一遍，保证短名单也能凑够
    for (const std::string& nm : names) {
        addUniqueQuery(exact, nm, want);
        if (nm.size() >= 3) addUniqueQuery(prefix, nm.substr(0, std::min<std::size_t>(6, nm.size())), want);
        if (static_cast<int>(substr.size()) < want) {
            BenchRng r2(static_cast<std::uint64_t>(substr.size() + 1));
            addUniqueQuery(substr, pickMiddleSubstr(nm, r2), want);
        }
    }
}

Vector<std::string> sampleNames(const Vector<std::string>& all, int n) {
    if (n <= 0) return Vector<std::string>();
    if (static_cast<std::size_t>(n) >= all.size()) return all;
    Vector<std::string> out;
    out.reserve(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) {
        const std::size_t idx = static_cast<std::size_t>(i) * all.size() / static_cast<std::size_t>(n);
        out.push_back(all[idx]);
    }
    return out;
}

void exactLinearQuery(const Vector<std::string>& names, const std::string& q, Vector<int>& out) {
    out.clear();
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (names[i] == q) out.push_back(static_cast<int>(i));
    }
}

void exactBinaryQuery(const Vector<std::string>& names, const Vector<int>& order, const std::string& q,
                      Vector<int>& out) {
    out.clear();
    auto lo = std::lower_bound(order.begin(), order.end(), q,
                               [&names](int idx, const std::string& key) { return names[idx] < key; });
    auto hi = std::upper_bound(lo, order.end(), q,
                               [&names](const std::string& key, int idx) { return key < names[idx]; });
    for (auto it = lo; it != hi; ++it) out.push_back(*it);
}

void exactHashQuery(const StrMap<Vector<int>>& exact, const std::string& q, Vector<int>& out) {
    out.clear();
    const Vector<int>* v = exact.find(q);
    if (v) out = *v;
}

void prefixLinearQuery(const Vector<std::string>& names, const std::string& q, Vector<int>& out) {
    out.clear();
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (names[i].size() >= q.size() && names[i].compare(0, q.size(), q) == 0) {
            out.push_back(static_cast<int>(i));
        }
    }
}

void substrLinearQuery(const Vector<std::string>& names, const std::string& q, Vector<int>& out) {
    out.clear();
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (names[i].find(q) != std::string::npos) out.push_back(static_cast<int>(i));
    }
}

void intersectSortedLists(const Vector<int>& a, const Vector<int>& b, Vector<int>& out) {
    out.clear();
    std::size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] < b[j]) {
            ++i;
        } else if (b[j] < a[i]) {
            ++j;
        } else {
            out.push_back(a[i]);
            ++i;
            ++j;
        }
    }
}

void substrBigramQuery(const Vector<std::string>& names, const StrMap<Vector<int>>& bigram,
                       const std::string& q, Vector<int>& out) {
    out.clear();
    if (q.size() < 2) return;
    Vector<const Vector<int>*> lists;
    for (std::size_t i = 0; i + 1 < q.size(); ++i) {
        const Vector<int>* v = bigram.find(q.substr(i, 2));
        if (!v) {
            lists.clear();
            break;
        }
        lists.push_back(v);
    }
    if (lists.empty()) return;
    for (std::size_t i = 1; i < lists.size(); ++i) {
        const Vector<int>* key = lists[i];
        std::size_t j = i;
        while (j > 0 && lists[j - 1]->size() > key->size()) {
            lists[j] = lists[j - 1];
            --j;
        }
        lists[j] = key;
    }
    Vector<int> cur = *lists[0];
    Vector<int> next;
    for (std::size_t li = 1; li < lists.size() && !cur.empty(); ++li) {
        intersectSortedLists(cur, *lists[li], next);
        cur = next;
    }
    for (int id : cur) {
        if (names[static_cast<std::size_t>(id)].find(q) != std::string::npos) out.push_back(id);
    }
    out = uniqueSortedIds(out);
}

template <class Fn>
double timeNameQueries(Fn fn, const Vector<std::string>& queries, int reps) {
    double total = 0.0;
    Vector<int> out;
    for (int rep = 0; rep < reps; ++rep) {
        for (const std::string& q : queries) {
            const double t0 = nowMs();
            fn(q, out);
            total += nowMs() - t0;
        }
    }
    return total / (reps * static_cast<double>(queries.size()));
}

template <class Fn>
bool checkNameQueries(Fn fn, const Vector<std::string>& queries,
                      const Vector<Vector<int>>& reference) {
    Vector<int> out;
    for (std::size_t i = 0; i < queries.size(); ++i) {
        fn(queries[i], out);
        if (!sameIdSet(out, reference[i])) return false;
    }
    return true;
}

double nameBytes(const Vector<std::string>& names) {
    double total = 0.0;
    for (const std::string& s : names) total += static_cast<double>(s.size());
    return total;
}

double nextPow2(double v) {
    double p = 16.0;
    while (p < v) p *= 2.0;
    return p;
}

double estimateHashBytes(const Vector<std::string>& names) {
    const double n = static_cast<double>(names.size());
    const double buckets = nextPow2((n + 1.0) * 4.0 / 3.0);
    return n * 64.0 + nameBytes(names) + buckets * 4.0 + n * 4.0 * 1.5;
}

double estimateSortedBytes(const Vector<std::string>& names) {
    return 4.0 * static_cast<double>(names.size());
}

double estimateTrieBytes(const Vector<std::string>& names) {
    if (names.empty()) return 0.0;
    Vector<int> order;
    order.resize(names.size());
    for (std::size_t i = 0; i < names.size(); ++i) order[i] = static_cast<int>(i);
    std::sort(order.begin(), order.end(),
              [&names](int a, int b) { return names[static_cast<std::size_t>(a)] < names[static_cast<std::size_t>(b)]; });
    double nodes = 1.0;
    std::size_t lcp = 0;
    for (std::size_t oi = 0; oi < order.size(); ++oi) {
        const std::string& s = names[static_cast<std::size_t>(order[oi])];
        lcp = 0;
        if (oi > 0) {
            const std::string& prev = names[static_cast<std::size_t>(order[oi - 1])];
            const std::size_t lim = std::min(prev.size(), s.size());
            while (lcp < lim && prev[lcp] == s[lcp]) ++lcp;
        }
        nodes += static_cast<double>(s.size() - lcp);
    }
    const double edges = nodes - 1.0;
    return nodes * 48.0 + edges * 8.0 * 1.5 + static_cast<double>(names.size()) * 4.0 * 1.5;
}

void runE3(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E3.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E3: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E3 查找：顺序 / 二分 / 哈希 / Trie / bigram 倒排 ==\n");

    Vector<std::string> allNames;
    for (int s = 0; s < svc.sceneCount(); ++s) {
        const SceneData& sc = svc.scene(s);
        for (const Poi& p : sc.pois) allNames.push_back(asciiLower(p.name));
    }
    Vector<std::string> qhNames;
    for (const Poi& p : svc.scene(105).pois) qhNames.push_back(asciiLower(p.name));
    std::printf("  名称池: 全库=%zu, 清华=%zu\n", allNames.size(), qhNames.size());

    struct Dataset {
        std::string label;
        Vector<std::string> names;
    };
    Vector<Dataset> datasets;
    datasets.push_back({"清华大学(948 POI)", qhNames});
    datasets.push_back({"全库名称池(1000)", sampleNames(allNames, 1000)});
    datasets.push_back({"全库名称池(10000)", sampleNames(allNames, 10000)});
    datasets.push_back({"全库名称池(76325)", allNames});

    for (Dataset& ds : datasets) {
        const int n = static_cast<int>(ds.names.size());
        const int reps = n <= 1200 ? 100 : (n <= 10000 ? 20 : 5);
        Vector<std::string> exactQ, prefixQ, substrQ;
        buildNameQueries(ds.names, 20, exactQ, prefixQ, substrQ);
        if (exactQ.empty() || prefixQ.empty() || substrQ.empty()) {
            std::printf("  %s: 查询集为空，跳过\n", ds.label.c_str());
            continue;
        }
        std::printf("  %s: n=%d reps=%d | queries exact/prefix/substr=%zu/%zu/%zu\n", ds.label.c_str(),
                    n, reps, exactQ.size(), prefixQ.size(), substrQ.size());

        // 参考结果（顺序扫描）
        Vector<Vector<int>> refExact, refPrefix, refSubstr;
        refExact.resize(exactQ.size());
        refPrefix.resize(prefixQ.size());
        refSubstr.resize(substrQ.size());
        for (std::size_t i = 0; i < exactQ.size(); ++i) exactLinearQuery(ds.names, exactQ[i], refExact[i]);
        for (std::size_t i = 0; i < prefixQ.size(); ++i) prefixLinearQuery(ds.names, prefixQ[i], refPrefix[i]);
        for (std::size_t i = 0; i < substrQ.size(); ++i) substrLinearQuery(ds.names, substrQ[i], refSubstr[i]);

        auto emit = [&](const char* alg, double ms, double indexBytes, bool correct, double buildMs,
                        const char* note) {
            std::printf("    %-20s %.4f ms/query | idx %.2f MB | build %.2f ms | %s\n", alg, ms,
                        indexBytes / (1024.0 * 1024.0), buildMs, correct ? "OK" : "WRONG");
            std::fprintf(f, "E3,%s,%s,%d,42,%.4f,%.4f,%d,build_ms=%.2f;queries=%zu;reps=%d;%s\n", alg,
                         ds.label.c_str(), n, ms, indexBytes / (1024.0 * 1024.0), correct ? 1 : 0,
                         buildMs, exactQ.size(), reps, note);
        };

        // 顺序扫描（三种查询各自的参考）
        {
            auto fn = [&](const std::string& q, Vector<int>& out) { exactLinearQuery(ds.names, q, out); };
            const double ms = timeNameQueries(fn, exactQ, reps);
            const bool ok = checkNameQueries(fn, exactQ, refExact);
            emit("顺序查找(精确)", ms, 0.0, ok, 0.0, "range=exact;no_index");
        }
        {
            auto fn = [&](const std::string& q, Vector<int>& out) { prefixLinearQuery(ds.names, q, out); };
            const double ms = timeNameQueries(fn, prefixQ, reps);
            const bool ok = checkNameQueries(fn, prefixQ, refPrefix);
            emit("顺序前缀", ms, 0.0, ok, 0.0, "range=prefix;no_index");
        }
        {
            auto fn = [&](const std::string& q, Vector<int>& out) { substrLinearQuery(ds.names, q, out); };
            const double ms = timeNameQueries(fn, substrQ, reps);
            const bool ok = checkNameQueries(fn, substrQ, refSubstr);
            emit("顺序子串", ms, 0.0, ok, 0.0, "range=substring;no_index");
        }

        // 二分：排序后的索引数组
        Vector<int> order;
        order.resize(ds.names.size());
        for (std::size_t i = 0; i < ds.names.size(); ++i) order[i] = static_cast<int>(i);
        double t0 = nowMs();
        std::sort(order.begin(), order.end(), [&](int a, int b) { return ds.names[static_cast<std::size_t>(a)] < ds.names[static_cast<std::size_t>(b)]; });
        const double sortedBuildMs = nowMs() - t0;
        {
            auto fn = [&](const std::string& q, Vector<int>& out) {
                exactBinaryQuery(ds.names, order, q, out);
            };
            const double ms = timeNameQueries(fn, exactQ, reps);
            const bool ok = checkNameQueries(fn, exactQ, refExact);
            emit("二分查找(精确)", ms, estimateSortedBytes(ds.names), ok, sortedBuildMs,
                 "range=exact;sorted_index");
        }

        // 哈希：name -> [id]
        StrMap<Vector<int>> exact;
        t0 = nowMs();
        for (std::size_t i = 0; i < ds.names.size(); ++i) exact[ds.names[i]].push_back(static_cast<int>(i));
        const double hashBuildMs = nowMs() - t0;
        {
            auto fn = [&](const std::string& q, Vector<int>& out) { exactHashQuery(exact, q, out); };
            const double ms = timeNameQueries(fn, exactQ, reps);
            const bool ok = checkNameQueries(fn, exactQ, refExact);
            emit("哈希查找(精确)", ms, estimateHashBytes(ds.names), ok, hashBuildMs,
                 "range=exact;hash_index");
        }

        // 前缀 Trie
        PrefixTrie trie;
        t0 = nowMs();
        for (std::size_t i = 0; i < ds.names.size(); ++i) trie.insert(ds.names[i], static_cast<int>(i));
        const double trieBuildMs = nowMs() - t0;
        {
            auto fn = [&](const std::string& q, Vector<int>& out) { trie.prefix(q, out); };
            const double ms = timeNameQueries(fn, prefixQ, reps);
            const bool ok = checkNameQueries(fn, prefixQ, refPrefix);
            emit("Trie前缀", ms, estimateTrieBytes(ds.names), ok, trieBuildMs, "range=prefix;trie");
        }

        // bigram 倒排
        StrMap<Vector<int>> bigram;
        double postings = 0.0;
        t0 = nowMs();
        for (std::size_t i = 0; i < ds.names.size(); ++i) {
            const std::string& nm = ds.names[i];
            for (std::size_t k = 0; k + 1 < nm.size(); ++k) {
                bigram[nm.substr(k, 2)].push_back(static_cast<int>(i));
                postings += 1.0;
            }
        }
        const double bigramBuildMs = nowMs() - t0;
        {
            auto fn = [&](const std::string& q, Vector<int>& out) {
                substrBigramQuery(ds.names, bigram, q, out);
            };
            const double ms = timeNameQueries(fn, substrQ, reps);
            const bool ok = checkNameQueries(fn, substrQ, refSubstr);
            const double uniqueGrams = static_cast<double>(bigram.size());
            const double bucketBytes = nextPow2((uniqueGrams + 1.0) * 4.0 / 3.0) * 4.0;
            const double estimate = uniqueGrams * 64.0 + uniqueGrams * 2.0 + bucketBytes +
                                    postings * 4.0 * 1.5;
            emit("bigram倒排子串", ms, estimate, ok, bigramBuildMs,
                 ("range=substring;bigrams=" + std::to_string(bigram.size()) +
                  ";postings=" + std::to_string(static_cast<long long>(postings)) +
                  ";mem_estimated=1").c_str());
        }
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ================================================================ E8：范围查询

NearbyResult nearbyLinearSelection(const Graph& g, int src, double radius) {
    NearbyResult out;
    const int n = g.nodeCount();
    if (src < 0 || src >= n) return out;
    const double kInf = 1e18;
    Vector<double> dist;
    Vector<unsigned char> done;
    dist.resize(static_cast<std::size_t>(n), kInf);
    done.resize(static_cast<std::size_t>(n), 0);
    dist[static_cast<std::size_t>(src)] = 0.0;
    for (int iter = 0; iter < n; ++iter) {
        int u = -1;
        double best = kInf;
        for (int v = 0; v < n; ++v) {
            if (!done[static_cast<std::size_t>(v)] && dist[static_cast<std::size_t>(v)] < best) {
                best = dist[static_cast<std::size_t>(v)];
                u = v;
            }
        }
        if (u < 0 || best > radius) break;
        done[static_cast<std::size_t>(u)] = 1;
        out.nodes.push_back(u);
        out.dist.push_back(best);
        for (int e = g.head(u); e != -1; e = g.nextEdge(e)) {
            const Edge& ed = g.edge(e);
            if ((ed.vehMask & kWalk) == 0) continue;
            const double nd = best + ed.len;
            if (nd <= radius &&
                nd < dist[static_cast<std::size_t>(ed.to)]) {
                dist[static_cast<std::size_t>(ed.to)] = nd;
            }
        }
    }
    return out;
}

Vector<int> bfsHops(const Graph& g, int src, int maxHop) {
    const int n = g.nodeCount();
    Vector<int> hop;
    hop.resize(static_cast<std::size_t>(n), -1);
    if (src < 0 || src >= n) return hop;
    Vector<int> queue;
    queue.push_back(src);
    hop[static_cast<std::size_t>(src)] = 0;
    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int u = queue[head];
        const int hu = hop[static_cast<std::size_t>(u)];
        if (hu >= maxHop) continue;
        for (int e = g.head(u); e != -1; e = g.nextEdge(e)) {
            const Edge& ed = g.edge(e);
            if ((ed.vehMask & kWalk) == 0) continue;
            if (hop[static_cast<std::size_t>(ed.to)] >= 0) continue;
            hop[static_cast<std::size_t>(ed.to)] = hu + 1;
            queue.push_back(ed.to);
        }
    }
    return hop;
}

bool sameNodeSet(Vector<int> a, Vector<int> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    return sameInts(a, b);
}

void runE8(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E8.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E8: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E8 范围查询：BFS / 截断 Dijkstra+线性选择 / 截断 Dijkstra+堆 / 全图 ==\n");
    const int scenes[2] = {0, 105};
    const double radii[3] = {100.0, 300.0, 600.0};
    const int reps = 5;
    for (int si : scenes) {
        const SceneData& sc = svc.scene(si);
        const Graph& g = sc.graph;
        const int start = sc.meta.startNode;
        const int V = g.nodeCount();
        const double memMb = 8.0 * static_cast<double>(V) / (1024.0 * 1024.0);
        const Vector<int> hop = bfsHops(g, start, 1000000);
        // 全图基线只测一次
        double fullMs = 0.0;
        NearbyResult full;
        {
            const double t0 = nowMs();
            for (int r = 0; r < 3; ++r) full = nearby(g, start, 1e18, kWalk);
            fullMs = (nowMs() - t0) / 3.0;
        }
        std::printf("  %s: V=%d start=%d full-graph %.3f ms\n", sc.meta.name.c_str(), V, start, fullMs);
        for (double radius : radii) {
            NearbyResult ref = nearby(g, start, radius, kWalk);
            Vector<int> refNodes = ref.nodes;
            const int within = static_cast<int>(refNodes.size());
            int maxHop = 0;
            for (int v : refNodes) {
                const int h = hop[static_cast<std::size_t>(v)];
                if (h > maxHop) maxHop = h;
            }
            auto emit = [&](const char* alg, double ms, bool correct, const std::string& note) {
                std::printf("    r=%.0fm %-28s %8.4f ms | within=%d | %s\n", radius, alg, ms, within,
                            correct ? "OK" : "diff");
                std::fprintf(f, "E8,%s,%s,%d,42,%.4f,%.4f,%d,%s\n", alg, sc.meta.name.c_str(), V, ms,
                             memMb, correct ? 1 : 0,
                             ("radius=" + std::to_string(static_cast<int>(radius)) +
                              ";within=" + std::to_string(within) + ";" + note)
                                 .c_str());
            };

            // 生产截断 Dijkstra + 堆
            {
                double total = 0.0;
                NearbyResult last;
                for (int rep = 0; rep < reps; ++rep) {
                    const double t0 = nowMs();
                    last = nearby(g, start, radius, kWalk);
                    total += nowMs() - t0;
                }
                emit("截断Dijkstra+堆(生产)", total / reps, sameNodeSet(last.nodes, refNodes),
                     "method=heap;walk_mask=1;metric_radius=1");
            }
            // 截断 Dijkstra + 线性选择
            {
                double total = 0.0;
                NearbyResult last;
                for (int rep = 0; rep < reps; ++rep) {
                    const double t0 = nowMs();
                    last = nearbyLinearSelection(g, start, radius);
                    total += nowMs() - t0;
                }
                emit("截断Dijkstra+线性选择", total / reps, sameNodeSet(last.nodes, refNodes),
                     "method=linear_select;walk_mask=1;metric_radius=1");
            }
            // BFS：跳数范围（不是米制半径）
            {
                double total = 0.0;
                Vector<int> lastNodes;
                for (int rep = 0; rep < reps; ++rep) {
                    const double t0 = nowMs();
                    const Vector<int> h = bfsHops(g, start, maxHop);
                    total += nowMs() - t0;
                    lastNodes.clear();
                    for (int v = 0; v < V; ++v) {
                        if (h[static_cast<std::size_t>(v)] >= 0) lastNodes.push_back(v);
                    }
                }
                const Vector<int> bfsLimited = lastNodes;
                const int extra = static_cast<int>(bfsLimited.size()) - within;
                const bool includesAll = [&]() {
                    // 检查 ref 中的每个顶点都在 BFS 跳数范围内（按构造应成立）
                    for (int v : refNodes) {
                        const int h = hop[static_cast<std::size_t>(v)];
                        if (h < 0 || h > maxHop) return false;
                    }
                    return true;
                }();
                emit("BFS(按跳数)", total / reps, includesAll && extra == 0,
                     "method=bfs;walk_mask=1;metric_radius=0;max_hops=" + std::to_string(maxHop) +
                         ";extra_nodes=" + std::to_string(extra) +
                         ";includes_all=" + std::string(includesAll ? "1" : "0"));
            }
            // 全图 Dijkstra（不截断）后按半径过滤
            {
                Vector<int> filtered;
                for (std::size_t i = 0; i < full.nodes.size(); ++i) {
                    if (full.dist[i] <= radius + 1e-9) filtered.push_back(full.nodes[i]);
                }
                emit("全图Dijkstra(不截断)", fullMs, sameNodeSet(filtered, refNodes),
                     "method=full_dijkstra;metric_radius=1;note=measured_once");
            }
        }
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ================================================================ E9：日记全文检索

Vector<Diary> collectAllDiaries(const AppService& svc) {
    Vector<Diary> out;
    for (int id = 1; static_cast<int>(out.size()) < svc.diaryCount() && id < 1000000; ++id) {
        const Diary* d = svc.diaryById(id);
        if (d) out.push_back(*d);
    }
    return out;
}

Vector<std::string> splitSentences(const Vector<Diary>& docs) {
    Vector<std::string> out;
    for (const Diary& d : docs) {
        std::string cur;
        for (std::size_t i = 0; i < d.text.size();) {
            bool cut = false;
            std::size_t step = 1;
            if (d.text[i] == '\n') {
                cut = true;
            } else if (d.text.compare(i, 3, "。") == 0 || d.text.compare(i, 3, "！") == 0 ||
                       d.text.compare(i, 3, "？") == 0 || d.text.compare(i, 3, "，") == 0) {
                cut = true;
                step = 3;
            }
            if (cut) {
                if (cur.size() >= 12) out.push_back(cur);
                cur.clear();
                i += step;
            } else {
                cur.push_back(d.text[i]);
                ++i;
            }
        }
        if (cur.size() >= 12) out.push_back(cur);
    }
    if (out.empty()) {
        for (const Diary& d : docs) {
            if (!d.text.empty()) out.push_back(d.text);
        }
    }
    return out;
}

Vector<Diary> makeSyntheticDiaries(const Vector<Diary>& base, int count, std::uint64_t seed) {
    const Vector<std::string> sentences = splitSentences(base);
    BenchRng rng(seed);
    Vector<Diary> out;
    out.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const Diary& src = base[static_cast<std::size_t>(i) % base.size()];
        Diary d;
        d.id = i + 1;
        d.userId = src.userId;
        d.sceneId = src.sceneId;
        d.title = src.title + "-" + std::to_string(i + 1);
        const int nSent = 3 + rng.nextInt(4);
        for (int j = 0; j < nSent; ++j) {
            if (!sentences.empty()) d.text += sentences[static_cast<std::size_t>(rng.nextInt(static_cast<int>(sentences.size())))];
            d.text += "。";
        }
        d.text += " 编号" + std::to_string(100000 + i) + "。";
        d.heat = 100 + rng.nextInt(5000);
        d.scoreSum = 3;
        d.scoreCnt = 1;
        out.push_back(std::move(d));
    }
    return out;
}

Vector<std::string> makeDiaryQueries(bool synthetic, int n) {
    Vector<std::string> q;
    q.push_back("颐和园");
    q.push_back("十七孔桥");
    q.push_back("咖啡");
    q.push_back("校园");
    q.push_back("圆明园");
    q.push_back("银杏");
    q.push_back("自行车");
    if (synthetic) q.push_back("编号" + std::to_string(100000 + n / 2));
    q.push_back("不存在的关键词");
    return q;
}

void linearDiaryQuery(const Vector<Diary>& docs, const std::string& q, Vector<int>& out) {
    out.clear();
    for (const Diary& d : docs) {
        if (containsIgnoreCase(d.title + "\n" + d.text, q)) out.push_back(d.id);
    }
}

void indexDiaryQuery(const DiaryIndex& index, const Vector<Diary>& docs, const std::string& q,
                     Vector<int>& out) {
    out.clear();
    Vector<int> cand;
    index.searchIds(q, cand);
    for (int id : cand) {
        if (id < 1 || id > static_cast<int>(docs.size())) continue;
        const Diary& d = docs[static_cast<std::size_t>(id - 1)];
        if (d.id != id) continue;
        if (containsIgnoreCase(d.title + "\n" + d.text, q)) out.push_back(id);
    }
}

template <class Fn>
double timeDiaryQueries(Fn fn, const Vector<std::string>& queries, int reps) {
    double total = 0.0;
    Vector<int> out;
    for (int rep = 0; rep < reps; ++rep) {
        for (const std::string& q : queries) {
            const double t0 = nowMs();
            fn(q, out);
            total += nowMs() - t0;
        }
    }
    return total / (reps * static_cast<double>(queries.size()));
}

template <class Fn>
bool checkDiaryQueries(Fn fn, const Vector<std::string>& queries,
                       const Vector<Vector<int>>& reference) {
    Vector<int> out;
    for (std::size_t i = 0; i < queries.size(); ++i) {
        fn(queries[i], out);
        if (!sameIdSet(out, reference[i])) return false;
    }
    return true;
}

struct DiaryIndexStats {
    long long uniqueGrams = 0;
    long long postings = 0;
    double memBytes = 0.0;
};

DiaryIndexStats diaryIndexStats(const Vector<Diary>& docs) {
    DiaryIndexStats st;
    StrMap<int> grams;
    StrMap<int> titles;
    double postings = 0.0;
    double titleBytes = 0.0;
    for (const Diary& d : docs) {
        titles[d.title] = 1;
        titleBytes += static_cast<double>(d.title.size());
        const std::string field = asciiLower(d.title + "\n" + d.text);
        for (std::size_t i = 0; i + 1 < field.size(); ++i) {
            grams[field.substr(i, 2)] = 1;
            postings += 1.0;
        }
    }
    const double n = static_cast<double>(docs.size());
    const double gramBuckets = nextPow2((static_cast<double>(grams.size()) + 1.0) * 4.0 / 3.0) * 4.0;
    const double titleBuckets = nextPow2((n + 1.0) * 4.0 / 3.0) * 4.0;
    st.uniqueGrams = static_cast<long long>(grams.size());
    st.postings = static_cast<long long>(postings);
    st.memBytes = static_cast<double>(grams.size()) * 66.0 + gramBuckets + postings * 4.0 * 1.5 +
                  n * (64.0 + titleBytes / (n > 0 ? n : 1.0)) + titleBuckets + n * 4.0 * 1.5 + n * 4.0;
    return st;
}

void runE9(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E9.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E9: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E9 日记全文检索：线性扫描 vs bigram 倒排 ==\n");
    const Vector<Diary> base = collectAllDiaries(svc);
    if (base.empty()) {
        std::printf("  没有日记，跳过\n");
        std::fclose(f);
        return;
    }
    const Vector<Diary> synth1000 = makeSyntheticDiaries(base, 1000, 42u);
    const Vector<Diary> synth10000 = makeSyntheticDiaries(base, 10000, 43u);
    struct Case {
        const char* label;
        const Vector<Diary>* docs;
        bool synthetic;
        int reps;
    };
    const Case cases[] = {
        {"真实24篇日记", &base, false, 200},
        {"合成1000篇", &synth1000, true, 20},
        {"合成10000篇", &synth10000, true, 5},
    };
    for (const Case& c : cases) {
        const Vector<Diary>& docs = *c.docs;
        const int n = static_cast<int>(docs.size());
        const Vector<std::string> queries = makeDiaryQueries(c.synthetic, n);
        Vector<Vector<int>> ref;
        ref.resize(queries.size());
        for (std::size_t i = 0; i < queries.size(); ++i) linearDiaryQuery(docs, queries[i], ref[i]);

        auto linearFn = [&](const std::string& q, Vector<int>& out) { linearDiaryQuery(docs, q, out); };
        DiaryIndex index;
        const double tBuild = nowMs();
        for (const Diary& d : docs) index.add(d.id, d.title, d.text);
        const double buildMs = nowMs() - tBuild;
        auto indexFn = [&](const std::string& q, Vector<int>& out) { indexDiaryQuery(index, docs, q, out); };
        const DiaryIndexStats st = diaryIndexStats(docs);
        const int rareLimit = std::max(1, n / 100);
        const char* classNames[3] = {"常见词", "稀有词", "无命中"};
        for (int cls = 0; cls < 3; ++cls) {
            Vector<std::string> subQ;
            Vector<Vector<int>> subRef;
            for (std::size_t i = 0; i < queries.size(); ++i) {
                const int hits = static_cast<int>(ref[i].size());
                const int qc = hits == 0 ? 2 : (hits <= rareLimit ? 1 : 0);
                if (qc != cls) continue;
                subQ.push_back(queries[i]);
                subRef.push_back(ref[i]);
            }
            if (subQ.empty()) continue;
            const double linearMs = timeDiaryQueries(linearFn, subQ, c.reps);
            const bool linearOk = checkDiaryQueries(linearFn, subQ, subRef);
            const double indexMs = timeDiaryQueries(indexFn, subQ, c.reps);
            const bool indexOk = checkDiaryQueries(indexFn, subQ, subRef);
            const std::string label = std::string(c.label) + "[" + classNames[cls] + "]";
            std::printf("  %s: n=%d reps=%d queries=%zu | linear %.4f ms, index %.4f ms | build %.2f ms | mem~%.2f MB | %s/%s\n",
                        label.c_str(), n, c.reps, subQ.size(), linearMs, indexMs, buildMs,
                        st.memBytes / (1024.0 * 1024.0), linearOk ? "OK" : "WRONG",
                        indexOk ? "OK" : "WRONG");
            std::fprintf(f,
                         "E9,%s,%s,%d,42,%.4f,0.0000,%d,build_ms=0;queries=%zu;reps=%d;query_class=%s;grams=%lld;postings=%lld\n",
                         "线性扫描", label.c_str(), n, linearMs, linearOk ? 1 : 0, subQ.size(), c.reps,
                         classNames[cls], st.uniqueGrams, st.postings);
            std::fprintf(f,
                         "E9,%s,%s,%d,42,%.4f,%.4f,%d,build_ms=%.2f;queries=%zu;reps=%d;query_class=%s;grams=%lld;postings=%lld;speedup=%.1f;mem_estimated=1\n",
                         "bigram倒排", label.c_str(), n, indexMs, st.memBytes / (1024.0 * 1024.0),
                         indexOk ? 1 : 0, buildMs, subQ.size(), c.reps, classNames[cls], st.uniqueGrams,
                         st.postings, indexMs > 1e-9 ? linearMs / indexMs : 0.0);
        }
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ================================================================ E10：压缩

std::string lzssCompress(const std::string& raw) {
    const int kWindow = 4096;
    const int kMaxMatch = 18;
    const int kMinMatch = 3;
    const int kChainLimit = 64;
    const int kHashBits = 15;
    const int kHashSize = 1 << kHashBits;
    std::string out;
    out.reserve(raw.size() / 2 + 16);
    const std::uint32_t nRaw = static_cast<std::uint32_t>(raw.size());
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<char>((nRaw >> (8 * i)) & 0xFF));
    if (raw.empty()) return out;
    std::vector<int> head(static_cast<std::size_t>(kHashSize), -1);
    std::vector<int> prev(raw.size(), -1);
    auto hashAt = [&raw](std::size_t p) -> unsigned int {
        const unsigned int v = (static_cast<unsigned char>(raw[p]) << 16) |
                               (static_cast<unsigned char>(raw[p + 1]) << 8) |
                               static_cast<unsigned char>(raw[p + 2]);
        return (v * 2654435761u) >> (32 - 15);
    };
    auto insertPos = [&](std::size_t p) {
        if (p + 2 >= raw.size()) return;
        const unsigned int h = hashAt(p);
        prev[p] = head[h];
        head[h] = static_cast<int>(p);
    };
    std::size_t pos = 0;
    while (pos < raw.size()) {
        const std::size_t flagPos = out.size();
        out.push_back(0);
        unsigned char flags = 0;
        for (int bit = 0; bit < 8 && pos < raw.size(); ++bit) {
            int bestLen = 0;
            std::size_t bestPos = 0;
            if (pos + kMinMatch <= raw.size()) {
                int cur = head[hashAt(pos)];
                int chain = 0;
                while (cur >= 0 && chain < kChainLimit) {
                    const std::size_t off = pos - static_cast<std::size_t>(cur);
                    if (off > static_cast<std::size_t>(kWindow)) break;
                    int len = 0;
                    while (len < kMaxMatch && pos + static_cast<std::size_t>(len) < raw.size() &&
                           raw[static_cast<std::size_t>(cur + len)] == raw[pos + static_cast<std::size_t>(len)]) {
                        ++len;
                    }
                    if (len > bestLen) {
                        bestLen = len;
                        bestPos = static_cast<std::size_t>(cur);
                        if (bestLen == kMaxMatch) break;
                    }
                    cur = prev[static_cast<std::size_t>(cur)];
                    ++chain;
                }
            }
            const std::size_t start = pos;
            if (bestLen >= kMinMatch) {
                const unsigned int token =
                    (static_cast<unsigned int>(bestLen - kMinMatch) << 12) |
                    static_cast<unsigned int>(pos - bestPos - 1);
                out.push_back(static_cast<char>(token & 0xFF));
                out.push_back(static_cast<char>((token >> 8) & 0xFF));
                flags |= static_cast<unsigned char>(1u << bit);
                for (std::size_t p = start; p < start + static_cast<std::size_t>(bestLen); ++p) insertPos(p);
                pos += static_cast<std::size_t>(bestLen);
            } else {
                out.push_back(raw[pos]);
                insertPos(pos);
                ++pos;
            }
        }
        out[flagPos] = static_cast<char>(flags);
    }
    return out;
}

std::string lzssDecompress(const std::string& packed) {
    if (packed.size() < 4) return std::string();
    std::uint32_t rawLen = 0;
    for (int i = 0; i < 4; ++i) {
        rawLen |= static_cast<std::uint32_t>(static_cast<unsigned char>(packed[static_cast<std::size_t>(i)]))
                  << (8 * i);
    }
    std::string out;
    out.reserve(rawLen);
    std::size_t p = 4;
    while (p < packed.size() && out.size() < rawLen) {
        const unsigned char flags = static_cast<unsigned char>(packed[p++]);
        for (int bit = 0; bit < 8 && p < packed.size() && out.size() < rawLen; ++bit) {
            if ((flags & static_cast<unsigned char>(1u << bit)) != 0) {
                if (p + 1 >= packed.size()) return std::string();
                const unsigned int token =
                    static_cast<unsigned int>(static_cast<unsigned char>(packed[p])) |
                    (static_cast<unsigned int>(static_cast<unsigned char>(packed[p + 1])) << 8);
                p += 2;
                const int len = static_cast<int>(token >> 12) + 3;
                const std::size_t off = static_cast<std::size_t>(token & 0xFFF) + 1;
                if (off > out.size()) return std::string();
                const std::size_t start = out.size() - off;
                for (int i = 0; i < len && out.size() < rawLen; ++i) {
                    const char ch = out[start + static_cast<std::size_t>(i)];
                    out.push_back(ch);
                }
            } else {
                out.push_back(packed[p++]);
            }
        }
    }
    if (out.size() != rawLen) return std::string();
    return out;
}

struct CompressResult {
    double compressMs = 0.0;
    double decompressMs = 0.0;
    long long rawBytes = 0;
    long long packedBytes = 0;
    long long base64Bytes = 0;
    bool ok = true;
};

template <class CompressFn, class DecompressFn>
CompressResult compressCorpus(const Vector<std::string>& units, int reps, CompressFn compress,
                              DecompressFn decompress, bool measureBase64) {
    CompressResult r;
    for (const std::string& s : units) r.rawBytes += static_cast<long long>(s.size());
    Vector<std::string> packed;
    packed.reserve(units.size());
    double compressTotal = 0.0, decompressTotal = 0.0;
    long long lastPacked = 0, lastBase64 = 0;
    for (int rep = 0; rep < reps; ++rep) {
        packed.clear();
        lastPacked = 0;
        lastBase64 = 0;
        const double tc0 = nowMs();
        for (const std::string& s : units) {
            std::string c = compress(s);
            lastPacked += static_cast<long long>(c.size());
            if (measureBase64) lastBase64 += static_cast<long long>(base64Encode(c).size());
            packed.push_back(std::move(c));
        }
        compressTotal += nowMs() - tc0;
        const double td0 = nowMs();
        for (std::size_t i = 0; i < units.size(); ++i) {
            const std::string back = decompress(packed[i]);
            if (back != units[i] && !(units[i].empty() && back.empty())) r.ok = false;
        }
        decompressTotal += nowMs() - td0;
    }
    r.compressMs = compressTotal / reps;
    r.decompressMs = decompressTotal / reps;
    r.packedBytes = lastPacked;
    r.base64Bytes = lastBase64;
    return r;
}

void runE10(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E10.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E10: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E10 压缩：无压缩 / Huffman / LZSS ==\n");
    const Vector<Diary> base = collectAllDiaries(svc);
    if (base.empty()) {
        std::printf("  没有日记，跳过\n");
        std::fclose(f);
        return;
    }
    const Vector<Diary> synth1000 = makeSyntheticDiaries(base, 1000, 44u);
    Vector<std::string> realUnits, synthUnits, longUnits, randomUnits;
    for (const Diary& d : base) realUnits.push_back(d.text);
    for (const Diary& d : synth1000) synthUnits.push_back(d.text);
    {
        std::string big;
        while (big.size() < 1000000) {
            for (const Diary& d : base) {
                big += d.text;
                big.push_back('\n');
            }
        }
        longUnits.push_back(std::move(big));
    }
    {
        BenchRng rng(20261216u);
        std::string bytes;
        bytes.resize(262144);
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            bytes[i] = static_cast<char>(rng.next() & 0xFF);
        }
        randomUnits.push_back(std::move(bytes));
    }
    struct Case {
        const char* label;
        const Vector<std::string>* units;
        int reps;
    };
    const Case cases[] = {
        {"真实24篇(逐篇)", &realUnits, 50},
        {"合成1000篇(逐篇)", &synthUnits, 10},
        {"真实文本拼接(~1MB)", &longUnits, 3},
        {"随机字节(256KB)", &randomUnits, 5},
    };
    for (const Case& c : cases) {
        const Vector<std::string>& units = *c.units;
        long long raw = 0;
        for (const std::string& s : units) raw += static_cast<long long>(s.size());
        std::printf("  %s: raw=%lld bytes units=%zu reps=%d\n", c.label, raw, units.size(), c.reps);
        // 无压缩
        {
            std::printf("    %-8s raw %lld bytes | ratio 1.000\n", "无压缩", raw);
            std::fprintf(f, "E10,%s,%s,%lld,42,0.0000,0.0000,1,raw=%lld;packed=%lld;ratio=1.000;decompress_ms=0.00;units=%zu;reps=%d\n",
                         "无压缩", c.label, raw, raw, raw, units.size(), c.reps);
        }
        // Huffman（生产）
        {
            const CompressResult r = compressCorpus(
                units, c.reps,
                [](const std::string& s) { return ds::huffmanCompress(s); },
                [](const std::string& s) { return ds::huffmanDecompress(s); }, true);
            const double ratio = r.packedBytes > 0 ? static_cast<double>(r.rawBytes) / r.packedBytes : 0.0;
            std::printf("    %-8s packed %lld bytes | ratio %.3f | compress %.3f ms decompress %.3f ms | %s\n",
                        "Huffman", r.packedBytes, ratio, r.compressMs, r.decompressMs, r.ok ? "OK" : "WRONG");
            std::fprintf(f,
                         "E10,%s,%s,%lld,42,%.4f,0.0000,%d,raw=%lld;packed=%lld;base64=%lld;ratio=%.3f;decompress_ms=%.4f;units=%zu;reps=%d;ms=compress\n",
                         "Huffman", c.label, raw, r.compressMs, r.ok ? 1 : 0, r.rawBytes, r.packedBytes,
                         r.base64Bytes, ratio, r.decompressMs, units.size(), c.reps);
        }
        // LZSS（实验内实现）
        {
            const CompressResult r = compressCorpus(
                units, c.reps,
                [](const std::string& s) { return lzssCompress(s); },
                [](const std::string& s) { return lzssDecompress(s); }, true);
            const double ratio = r.packedBytes > 0 ? static_cast<double>(r.rawBytes) / r.packedBytes : 0.0;
            const std::size_t maxUnit = [&units]() {
                std::size_t m = 0;
                for (const std::string& s : units) m = std::max(m, s.size());
                return m;
            }();
            const double memMb = (4.0 * static_cast<double>(maxUnit) + 4.0 * 32768.0) / (1024.0 * 1024.0);
            std::printf("    %-8s packed %lld bytes | ratio %.3f | compress %.3f ms decompress %.3f ms | %s\n",
                        "LZSS", r.packedBytes, ratio, r.compressMs, r.decompressMs, r.ok ? "OK" : "WRONG");
            std::fprintf(f,
                         "E10,%s,%s,%lld,42,%.4f,%.4f,%d,raw=%lld;packed=%lld;base64=%lld;ratio=%.3f;decompress_ms=%.4f;units=%zu;reps=%d;ms=compress;window=4096;max_match=18\n",
                         "LZSS", c.label, raw, r.compressMs, memMb, r.ok ? 1 : 0, r.rawBytes, r.packedBytes,
                         r.base64Bytes, ratio, r.decompressMs, units.size(), c.reps);
        }
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

// ================================================================ E11：多用户并发读

double workingSetMb() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc;
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    }
#endif
    return 0.0;
}

void runE11(AppService& svc, const std::string& outDir) {
    const std::string path = outDir + "/E11.csv";
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        std::printf("E11: 无法写入 %s\n", path.c_str());
        return;
    }
    std::fprintf(f, "%s", kCsvHeader);
    std::printf("== E11 多用户并发：1 / 10 / 50 用户（读操作混合）==\n");
    const int scenes[2] = {0, 105};
    int starts[2] = {0, 0};
    Vector<int> targets[2];
    for (int si = 0; si < 2; ++si) {
        const SceneData& sc = svc.scene(scenes[si]);
        starts[si] = sc.meta.startNode;
        for (const Poi& p : sc.pois) {
            if (p.nodeId < 0) continue;
            if (static_cast<int>(targets[si].size()) >= 20) break;
            if (svc.routeTime(scenes[si], starts[si], p.nodeId, 0, 40).ok) {
                targets[si].push_back(p.nodeId);
            }
        }
        std::printf("  scene %d %s: targets=%zu\n", scenes[si], sc.meta.name.c_str(), targets[si].size());
    }
    const Vector<Diary> base = collectAllDiaries(svc);
    Vector<std::string> titles;
    for (const Diary& d : base) titles.push_back(d.title);
    Vector<std::string> terms;
    terms.push_back("图书馆");
    terms.push_back("食堂");
    terms.push_back("咖啡");
    terms.push_back("校园");
    terms.push_back("银杏");
    terms.push_back("楼");
    Vector<std::string> diaryTerms;
    diaryTerms.push_back("颐和园");
    diaryTerms.push_back("十七孔桥");
    diaryTerms.push_back("咖啡");
    diaryTerms.push_back("校园");
    diaryTerms.push_back("圆明园");
    diaryTerms.push_back("银杏");
    const int kOps = 40;
    std::atomic<int> failures{0};
    auto worker = [&](int uid, Vector<double>& lat) {
        BenchRng rng(9000u + static_cast<unsigned int>(uid) * 7919u);
        lat.resize(static_cast<std::size_t>(kOps));
        Vector<int> ids;
        Vector<NearbyHit> hits;
        for (int op = 0; op < kOps; ++op) {
            const int sp = rng.nextInt(2);
            const int scene = scenes[sp];
            const int start = starts[sp];
            const double t0 = nowMs();
            switch (op % 6) {
                case 0: {
                    const std::string& q = terms[static_cast<std::size_t>(rng.nextInt(static_cast<int>(terms.size())))];
                    svc.searchSort(scene, q, 0, rng.nextInt(3), 10, ids);
                    break;
                }
                case 1: {
                    const int node = targets[sp][static_cast<std::size_t>(rng.nextInt(static_cast<int>(targets[sp].size())))];
                    const RouteResult r = svc.routeTime(scene, start, node, 0, 40);
                    if (!r.ok) failures.fetch_add(1);
                    break;
                }
                case 2: {
                    svc.nearby(scene, start, 300.0, 20, 0, hits);
                    break;
                }
                case 3: {
                    const std::string& q = diaryTerms[static_cast<std::size_t>(rng.nextInt(static_cast<int>(diaryTerms.size())))];
                    svc.searchDiaries(q, 10, ids);
                    break;
                }
                case 4: {
                    if (!titles.empty()) {
                        int id = -1;
                        const std::string& t = titles[static_cast<std::size_t>(rng.nextInt(static_cast<int>(titles.size())))];
                        svc.findDiaryByName(t, id);
                    }
                    break;
                }
                default: {
                    const int node = targets[sp][static_cast<std::size_t>(rng.nextInt(static_cast<int>(targets[sp].size())))];
                    const RouteResult r = svc.route(scene, start, node, 0, true);
                    if (!r.ok) failures.fetch_add(1);
                    break;
                }
            }
            lat[static_cast<std::size_t>(op)] = nowMs() - t0;
        }
    };
    // 预热（不计入）
    {
        Vector<double> warm;
        worker(999999, warm);
    }
    const int usersList[] = {1, 10, 50};
    for (int users : usersList) {
        Vector<Vector<double>> lat;
        lat.resize(static_cast<std::size_t>(users));
        const double beforeMb = workingSetMb();
        failures.store(0);
        const double wall0 = nowMs();
        std::vector<std::thread> threads;
        threads.reserve(static_cast<std::size_t>(users));
        for (int i = 0; i < users; ++i) {
            threads.emplace_back([&worker, &lat, i]() { worker(i, lat[static_cast<std::size_t>(i)]); });
        }
        for (std::thread& t : threads) t.join();
        const double wallMs = nowMs() - wall0;
        const double afterMb = workingSetMb();
        Vector<double> all;
        for (const Vector<double>& v : lat) {
            for (double x : v) all.push_back(x);
        }
        std::sort(all.begin(), all.end());
        double sum = 0.0;
        for (double x : all) sum += x;
        const double mean = all.empty() ? 0.0 : sum / static_cast<double>(all.size());
        const double p95 = all.empty() ? 0.0 : all[static_cast<std::size_t>(std::min<std::size_t>(all.size() - 1, static_cast<std::size_t>(0.95 * static_cast<double>(all.size()))))];
        const double maxLat = all.empty() ? 0.0 : all.back();
        const double throughput = wallMs > 1e-9 ? static_cast<double>(all.size()) / (wallMs / 1000.0) : 0.0;
        const bool ok = failures.load() == 0;
        std::printf("  users=%2d ops=%zu wall=%.1f ms mean=%.3f ms p95=%.3f ms max=%.3f ms throughput=%.0f ops/s | ws %.0f -> %.0f MB | %s\n",
                    users, all.size(), wallMs, mean, p95, maxLat, throughput, beforeMb, afterMb,
                    ok ? "OK" : "FAIL");
        std::fprintf(f,
                     "E11,%s,%s,%d,42,%.4f,%.4f,%d,users=%d;ops_per_user=%d;ops=%zu;wall_ms=%.1f;throughput_ops_s=%.0f;p95_ms=%.4f;max_ms=%.4f;ws_before_mb=%.1f;ws_after_mb=%.1f;delta_mb=%.1f;mode=read_only_mix\n",
                     ("并发" + std::to_string(users) + "用户").c_str(), "读操作混合(搜索/路线/周边/日记)",
                     users, mean, afterMb, ok ? 1 : 0, users, kOps, all.size(), wallMs, throughput, p95,
                     maxLat, beforeMb, afterMb, afterMb - beforeMb);
    }
    std::fclose(f);
    std::printf("  写入 %s\n", path.c_str());
}

}  // namespace

int main(int argc, char** argv) {
    const std::string dataDir = argc > 1 ? argv[1] : "data";
    const std::string outDir = argc > 2 ? argv[2] : "docs/experiments";
    const std::string which = argc > 3 ? argv[3] : "";
    AppService svc;
    std::string err;
    if (!svc.load(dataDir, &err)) {
        std::printf("数据装载失败: %s\n", err.c_str());
        return 1;
    }
    if (which.empty() || which == "E4") runE4(svc, outDir);
    if (which.empty() || which == "E5") runE5(svc, outDir);
    if (which.empty() || which == "E6") runE6(svc, outDir);
    if (which.empty() || which == "E7") runE7(svc, outDir);
    if (which.empty() || which == "E1") runE1(svc, outDir);
    if (which.empty() || which == "E2") runE2(svc, outDir);
    if (which.empty() || which == "E3") runE3(svc, outDir);
    if (which.empty() || which == "E8") runE8(svc, outDir);
    if (which.empty() || which == "E9") runE9(svc, outDir);
    if (which.empty() || which == "E10") runE10(svc, outDir);
    if (which.empty() || which == "E11") runE11(svc, outDir);
    return 0;
}
