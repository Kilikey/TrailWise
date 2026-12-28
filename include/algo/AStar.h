// A* 点对点最短距离：g 是已走路长，h 是直线距离的保守下界，f=g+h。
// 只在 byTime=false 的静态距离路线里使用；时间/混合路线仍走 Dijkstra。
#pragma once

#include <cmath>
#include <cstdint>
#include <utility>

#include "algo/Dijkstra.h"
#include "core/Graph.h"
#include "core/Heap.h"
#include "core/Vector.h"

namespace ds {

// 实测本地地图中，个别道路边长最小约为直线距离的 0.894 倍。启发乘 0.85 后
// 不会超过真实路长，因此是可采纳的；同时也能明显减少向目标反方向的扩展。
inline RouteResult aStarDistance(const Graph& g, int src, int dst, std::uint8_t vehMask) {
    RouteResult res;
    const int n = g.nodeCount();
    if (src < 0 || dst < 0 || src >= n || dst >= n) return res;

    const double kInf = 1e18;
    const double kHeuristicScale = 0.85;
    auto heuristic = [&g, dst, kHeuristicScale](int v) {
        const double dx = static_cast<double>(g.x(v)) - static_cast<double>(g.x(dst));
        const double dy = static_cast<double>(g.y(v)) - static_cast<double>(g.y(dst));
        return kHeuristicScale * std::hypot(dx, dy);
    };

    Vector<double> gScore;
    Vector<int> prevEdge, prevNode;
    gScore.resize(static_cast<std::size_t>(n), kInf);
    prevEdge.resize(static_cast<std::size_t>(n), -1);
    prevNode.resize(static_cast<std::size_t>(n), -1);

    Heap<detail::QItem, detail::QCmp> heap;
    gScore[static_cast<std::size_t>(src)] = 0.0;
    heap.push({heuristic(src), src});

    while (!heap.empty()) {
        const detail::QItem cur = heap.pop();
        const int v = cur.v;
        // 同一个顶点可能被更短的路径再次入堆，旧条目直接跳过（懒惰删除）。
        if (cur.d > gScore[static_cast<std::size_t>(v)] + heuristic(v) + 1e-9) continue;
        if (v == dst) break;

        for (int e = g.head(v); e != -1; e = g.nextEdge(e)) {
            const Edge& ed = g.edge(e);
            if ((ed.vehMask & vehMask) == 0) continue;
            const double nd = gScore[static_cast<std::size_t>(v)] + static_cast<double>(ed.len);
            const int to = ed.to;
            if (nd < gScore[static_cast<std::size_t>(to)]) {
                gScore[static_cast<std::size_t>(to)] = nd;
                prevEdge[static_cast<std::size_t>(to)] = e;
                prevNode[static_cast<std::size_t>(to)] = v;
                heap.push({nd + heuristic(to), to});
            }
        }
    }

    if (gScore[static_cast<std::size_t>(dst)] >= kInf * 0.5) return res;

    res.ok = true;
    for (int v = dst; v != -1; v = prevNode[static_cast<std::size_t>(v)]) {
        res.nodes.push_back(v);
    }
    for (std::size_t i = 0; i < res.nodes.size() / 2; ++i) {
        std::swap(res.nodes[i], res.nodes[res.nodes.size() - 1 - i]);
    }
    for (std::size_t i = 1; i < res.nodes.size(); ++i) {
        const int v = res.nodes[i];
        const int e = prevEdge[static_cast<std::size_t>(v)];
        if (e < 0) continue;
        const Edge& ed = g.edge(e);
        res.length += ed.len;
        // 与 route(byTime=false) 的返回口径一致：time 仍给出按步行理想速度估算的值。
        res.time += detail::weightOf(ed, vehMask, true);
    }
    return res;
}

}  // namespace ds
