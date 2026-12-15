// 最短路：Dijkstra + 二叉堆（懒惰删除）；支持交通工具掩码、距离/时间两种权重
#pragma once

#include <cmath>

#include "core/Graph.h"
#include "core/Heap.h"
#include "core/Vector.h"

namespace ds {

// 一段路径（一条物理边）；F6/F7 的路线卡与分段着色用
struct RouteSegment {
    int from = -1;
    int to = -1;
    double len = 0.0;      // 本段长度，米
    double time = 0.0;     // 本段用时（秒）
    double cong = 0.0;     // 本段有效拥挤度（0.2..1.0，越小越堵）
    int slice = 0;         // 本段出发时的时间片 0..95
    std::uint8_t mode = 0; // kWalk / kBike / kShuttle
};

struct RouteResult {
    bool ok = false;
    Vector<int> nodes;     // 顶点序列
    double length = 0.0;   // 总长度，米
    double time = 0.0;     // 总时间，秒
    double transferTime = 0.0;       // F7：换乘耗时（已计入 time）
    Vector<RouteSegment> segments;   // F6/F7：逐边明细；旧 route() 不填
};

struct NearbyResult {
    Vector<int> nodes;
    Vector<double> dist;
};

namespace detail {

struct QItem {
    double d;
    int v;
};

struct QCmp {
    bool operator()(const QItem& a, const QItem& b) const { return a.d < b.d; }
};

inline double weightOf(const Edge& e, std::uint8_t mask, bool byTime) {
    if (!byTime) return e.len;
    const double speed = e.v0 * e.cong * Graph::speedFactor(mask);
    return e.len / (speed > 0.05 ? speed : 0.05);
}

}  // namespace detail

// 单源最短路；maxDist > 0 时作截断（用于范围查询）
inline RouteResult route(const Graph& g, int src, int dst, std::uint8_t vehMask,
                         bool byTime = true, double maxDist = -1.0) {
    RouteResult res;
    const int n = g.nodeCount();
    if (src < 0 || dst < 0 || src >= n || dst >= n) return res;

    const double kInf = 1e18;
    Vector<double> dist;
    Vector<int> prevEdge, prevNode;
    dist.resize(static_cast<std::size_t>(n), kInf);
    prevEdge.resize(static_cast<std::size_t>(n), -1);
    prevNode.resize(static_cast<std::size_t>(n), -1);

    Heap<detail::QItem, detail::QCmp> heap;
    dist[src] = 0.0;
    heap.push({0.0, src});

    while (!heap.empty()) {
        const detail::QItem cur = heap.pop();
        if (cur.d > dist[cur.v]) continue;  // 懒惰删除
        if (maxDist > 0 && cur.d > maxDist) break;
        if (cur.v == dst) break;

        for (int e = g.head(cur.v); e != -1; e = g.nextEdge(e)) {
            const Edge& ed = g.edge(e);
            if ((ed.vehMask & vehMask) == 0) continue;
            const double w = detail::weightOf(ed, vehMask, byTime);
            const double nd = cur.d + w;
            if (nd < dist[ed.to]) {
                dist[ed.to] = nd;
                prevEdge[ed.to] = e;
                prevNode[ed.to] = cur.v;
                heap.push({nd, ed.to});
            }
        }
    }

    if (dist[dst] >= kInf * 0.5) return res;

    res.ok = true;
    res.nodes.clear();
    for (int v = dst; v != -1; v = prevNode[v]) res.nodes.push_back(v);
    for (std::size_t i = 0; i < res.nodes.size() / 2; ++i) {
        std::swap(res.nodes[i], res.nodes[res.nodes.size() - 1 - i]);
    }

    for (std::size_t i = 1; i < res.nodes.size(); ++i) {
        const int v = res.nodes[i];
        const int e = prevEdge[v];
        if (e < 0) continue;
        const Edge& ed = g.edge(e);
        res.length += ed.len;
        res.time += detail::weightOf(ed, vehMask, true);
    }
    return res;
}

// 半径内的所有顶点（截断 Dijkstra），供“周边设施”使用
inline NearbyResult nearby(const Graph& g, int src, double radius, std::uint8_t vehMask) {
    NearbyResult out;
    const int n = g.nodeCount();
    if (src < 0 || src >= n) return out;

    const double kInf = 1e18;
    Vector<double> dist;
    dist.resize(static_cast<std::size_t>(n), kInf);

    Heap<detail::QItem, detail::QCmp> heap;
    dist[src] = 0.0;
    heap.push({0.0, src});

    while (!heap.empty()) {
        const detail::QItem cur = heap.pop();
        if (cur.d > dist[cur.v]) continue;
        if (cur.d > radius) break;
        out.nodes.push_back(cur.v);
        out.dist.push_back(cur.d);

        for (int e = g.head(cur.v); e != -1; e = g.nextEdge(e)) {
            const Edge& ed = g.edge(e);
            if ((ed.vehMask & vehMask) == 0) continue;
            const double nd = cur.d + ed.len;
            if (nd <= radius && nd < dist[ed.to]) {
                dist[ed.to] = nd;
                heap.push({nd, ed.to});
            }
        }
    }
    return out;
}

}  // namespace ds
