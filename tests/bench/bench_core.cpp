// E4–E7 对比实验：线性/堆 Dijkstra、时间片粒度、多交通状态扩展、TSP 四算法
// 用法：bench_core.exe [数据目录= data] [输出目录= docs/experiments] [E4|E5|E6|E7]
// 为避免修改生产代码，实验中的线性选择 Dijkstra 与时间片重采样只在本文件实现；
// 其余均调用生产实现（ds::route / ds::routeTime / ds::routeMixed / ds::tspSolve）。
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "algo/Dijkstra.h"
#include "algo/TimeRoute.h"
#include "algo/Tsp.h"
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
    return 0;
}
