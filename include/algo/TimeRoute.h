// F6 时变最短时间 Dijkstra + F7 多交通状态图（步行 / 自行车 / 电瓶车可混合）
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "algo/Dijkstra.h"
#include "core/Congestion.h"
#include "core/Graph.h"
#include "core/Heap.h"
#include "core/Vector.h"

namespace ds {

// F7 换乘时间（秒）：默认上车即走，不模拟班次等待；保留上下车/取还车固定时间
constexpr double kMountBikeSeconds = 30.0;      // 步行 → 自行车
constexpr double kDismountBikeSeconds = 20.0;   // 自行车 → 步行
constexpr double kBoardShuttleSeconds = 60.0;   // 步行 → 电瓶车（仅站点 POI 17）
constexpr double kAlightShuttleSeconds = 30.0;  // 电瓶车 → 步行（仅站点 POI 17）

namespace route_detail {

inline int sliceAt(int departSlice, double elapsedSec) {
    const double abs = static_cast<double>(RoadTimeProfile::normSlice(departSlice)) *
                           static_cast<double>(kSliceSeconds) +
                       elapsedSec;
    const int s = static_cast<int>(std::floor(abs / static_cast<double>(kSliceSeconds))) % kTimeSlices;
    return s < 0 ? s + kTimeSlices : s;
}

inline double effectiveCong(const Edge& e, float factor) {
    double c = static_cast<double>(e.cong) * static_cast<double>(factor);
    if (c < 0.2) c = 0.2;   // 极端高峰仍保留最低可通行速度
    if (c > 1.0) c = 1.0;
    return c;
}

// 在出发时间（到达当前顶点时的累计秒数 elapsed）对应的拥挤度下，走完这条边的时间
inline double edgeTimeAt(const Edge& e, std::uint8_t modeBit, int departSlice, double elapsedSec,
                         const RoadTimeProfile& prof, int* outSlice = nullptr,
                         double* outCong = nullptr) {
    const int sl = sliceAt(departSlice, elapsedSec);
    const double c = effectiveCong(e, prof.at(static_cast<int>(e.roadType), sl));
    const double speed = static_cast<double>(e.v0) * c * Graph::speedFactor(modeBit);
    const double safeSpeed = speed > 0.05 ? speed : 0.05;
    if (outSlice) *outSlice = sl;
    if (outCong) *outCong = c;
    return static_cast<double>(e.len) / safeSpeed;
}

}  // namespace route_detail

// F6：固定一种交通方式（modeIndex 0 步行 / 1 自行车 / 2 电瓶车）的时变最短时间。
// 状态仍是顶点；边权取自出发时刻所在时间片，跨片时按累计到达时间推进。
inline RouteResult routeTime(const Graph& g, int src, int dst, int modeIndex, int departSlice,
                             const RoadTimeProfile& prof) {
    RouteResult res;
    const int n = g.nodeCount();
    if (src < 0 || dst < 0 || src >= n || dst >= n) return res;

    const std::uint8_t modeBit =
        (modeIndex == 1) ? kBike : (modeIndex == 2) ? kShuttle : kWalk;
    const int startSlice = RoadTimeProfile::normSlice(departSlice);
    const double kInf = 1e18;

    Vector<double> dist;
    Vector<int> prevEdge, prevNode;
    dist.resize(static_cast<std::size_t>(n), kInf);
    prevEdge.resize(static_cast<std::size_t>(n), -1);
    prevNode.resize(static_cast<std::size_t>(n), -1);

    Heap<detail::QItem, detail::QCmp> heap;
    dist[static_cast<std::size_t>(src)] = 0.0;
    heap.push({0.0, src});

    while (!heap.empty()) {
        const detail::QItem cur = heap.pop();
        if (cur.d > dist[static_cast<std::size_t>(cur.v)]) continue;
        if (cur.v == dst) break;
        for (int e = g.head(cur.v); e != -1; e = g.nextEdge(e)) {
            const Edge& ed = g.edge(e);
            if ((ed.vehMask & modeBit) == 0) continue;
            const double w = route_detail::edgeTimeAt(ed, modeBit, startSlice, cur.d, prof);
            const double nd = cur.d + w;
            if (nd < dist[static_cast<std::size_t>(ed.to)]) {
                dist[static_cast<std::size_t>(ed.to)] = nd;
                prevEdge[static_cast<std::size_t>(ed.to)] = e;
                prevNode[static_cast<std::size_t>(ed.to)] = cur.v;
                heap.push({nd, ed.to});
            }
        }
    }
    if (dist[static_cast<std::size_t>(dst)] >= kInf * 0.5) return res;

    Vector<int> path;
    for (int v = dst; v != -1; v = prevNode[static_cast<std::size_t>(v)]) path.push_back(v);
    for (std::size_t i = 0; i < path.size() / 2; ++i) {
        std::swap(path[i], path[path.size() - 1 - i]);
    }
    res.ok = true;
    res.nodes = path;
    res.time = dist[static_cast<std::size_t>(dst)];
    res.transferTime = 0.0;

    for (std::size_t i = 1; i < path.size(); ++i) {
        const int v = path[i];
        const int e = prevEdge[static_cast<std::size_t>(v)];
        if (e < 0) continue;
        const Edge& ed = g.edge(e);
        int sl = 0;
        double cong = 0.0;
        const double w = route_detail::edgeTimeAt(
            ed, modeBit, startSlice, dist[static_cast<std::size_t>(path[i - 1])], prof, &sl, &cong);
        RouteSegment seg;
        seg.from = path[i - 1];
        seg.to = v;
        seg.len = ed.len;
        seg.time = w;
        seg.cong = cong;
        seg.slice = sl;
        seg.mode = modeBit;
        res.segments.push_back(seg);
        res.length += ed.len;
    }
    return res;
}

// F7：状态 = (顶点, 方式)，方式 0 步行 / 1 自行车 / 2 电瓶车。
// - 自行车只在 vehMask & kBike 的边上走；
// - 电瓶车只在 vehMask & kShuttle 的边上走，且上/下车只能发生在 isStation[v] 为真的站点；
// - 步行可在任意 kWalk 边上走；
// - 换乘：步行↔自行车任意顶点；步行↔电瓶车仅站点；有固定换乘耗时（见上方常量）。
// 终点接受步行、自行车，以及站点上的电瓶车状态。
inline RouteResult routeMixed(const Graph& g, int src, int dst, int departSlice,
                              const RoadTimeProfile& prof, const Vector<unsigned char>& isStation) {
    RouteResult res;
    const int n = g.nodeCount();
    if (src < 0 || dst < 0 || src >= n || dst >= n) return res;

    const std::uint8_t modeBits[3] = {kWalk, kBike, kShuttle};
    const int startSlice = RoadTimeProfile::normSlice(departSlice);
    const double kInf = 1e18;
    const int states = n * 3;

    Vector<double> dist;
    Vector<int> prevState, prevEdge;
    dist.resize(static_cast<std::size_t>(states), kInf);
    prevState.resize(static_cast<std::size_t>(states), -1);
    prevEdge.resize(static_cast<std::size_t>(states), -1);

    const int startState = src * 3;  // 从步行状态出发
    dist[static_cast<std::size_t>(startState)] = 0.0;
    Heap<detail::QItem, detail::QCmp> heap;
    heap.push({0.0, startState});

    auto station = [&isStation](int v) {
        return v >= 0 && v < static_cast<int>(isStation.size()) && isStation[static_cast<std::size_t>(v)] != 0;
    };
    auto relax = [&dist, &prevState, &prevEdge, &heap](int toState, double nd, int fromState, int edgeIdx) {
        if (nd < dist[static_cast<std::size_t>(toState)]) {
            dist[static_cast<std::size_t>(toState)] = nd;
            prevState[static_cast<std::size_t>(toState)] = fromState;
            prevEdge[static_cast<std::size_t>(toState)] = edgeIdx;
            heap.push({nd, toState});
        }
    };

    int bestState = -1;
    while (!heap.empty()) {
        const detail::QItem cur = heap.pop();
        if (cur.d > dist[static_cast<std::size_t>(cur.v)]) continue;
        const int v = cur.v / 3;
        const int m = cur.v % 3;
        if (v == dst && (m == 0 || m == 1 || (m == 2 && station(dst)))) {
            bestState = cur.v;
            break;
        }

        // 1) 按当前方式沿道路走
        for (int e = g.head(v); e != -1; e = g.nextEdge(e)) {
            const Edge& ed = g.edge(e);
            const std::uint8_t bit = modeBits[m];
            if ((ed.vehMask & bit) == 0) continue;
            const double w = route_detail::edgeTimeAt(ed, bit, startSlice, cur.d, prof);
            relax(ed.to * 3 + m, cur.d + w, cur.v, e);
        }

        // 2) 换乘边
        if (m == 0) {
            relax(v * 3 + 1, cur.d + kMountBikeSeconds, cur.v, -1);
            if (station(v)) relax(v * 3 + 2, cur.d + kBoardShuttleSeconds, cur.v, -1);
        } else if (m == 1) {
            relax(v * 3 + 0, cur.d + kDismountBikeSeconds, cur.v, -1);
        } else {
            if (station(v)) relax(v * 3 + 0, cur.d + kAlightShuttleSeconds, cur.v, -1);
        }
    }
    if (bestState < 0) return res;

    Vector<int> statePath;
    for (int s = bestState; s != -1; s = prevState[static_cast<std::size_t>(s)]) statePath.push_back(s);
    for (std::size_t i = 0; i < statePath.size() / 2; ++i) {
        std::swap(statePath[i], statePath[statePath.size() - 1 - i]);
    }

    res.ok = true;
    res.nodes.push_back(src);
    double segTimeSum = 0.0;
    for (std::size_t i = 1; i < statePath.size(); ++i) {
        const int ps = statePath[i - 1];
        const int cs = statePath[i];
        const int pv = ps / 3;
        const int cv = cs / 3;
        const int cm = cs % 3;
        if (cv == pv) continue;  // 换乘边，不计为物理路段
        const int e = prevEdge[static_cast<std::size_t>(cs)];
        if (e < 0) continue;
        const Edge& ed = g.edge(e);
        const std::uint8_t bit = modeBits[cm];
        int sl = 0;
        double cong = 0.0;
        const double w = route_detail::edgeTimeAt(
            ed, bit, startSlice, dist[static_cast<std::size_t>(ps)], prof, &sl, &cong);
        RouteSegment seg;
        seg.from = pv;
        seg.to = cv;
        seg.len = ed.len;
        seg.time = w;
        seg.cong = cong;
        seg.slice = sl;
        seg.mode = bit;
        res.segments.push_back(seg);
        res.nodes.push_back(cv);
        res.length += ed.len;
        segTimeSum += w;
    }
    res.time = dist[static_cast<std::size_t>(bestState)];
    res.transferTime = res.time > segTimeSum ? res.time - segTimeSum : 0.0;
    return res;
}

}  // namespace ds
