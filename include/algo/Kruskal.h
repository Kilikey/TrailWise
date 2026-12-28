// Kruskal 最小生成树（自写并查集 + 自写小顶堆），用于把 210 个入口连成一张大地图。
#pragma once

#include "core/Heap.h"
#include "core/Vector.h"

namespace ds {

struct KruskalEdge {
    int u = -1;
    int v = -1;
    double w = 0.0;
};

struct KruskalMinCmp {
    bool operator()(const KruskalEdge& a, const KruskalEdge& b) const { return a.w < b.w; }
};

inline void kruskalMst(int nodeCount, const Vector<KruskalEdge>& edges, Vector<KruskalEdge>& out) {
    out.clear();
    if (nodeCount <= 0) return;

    Vector<int> parent, rank;
    parent.resize(static_cast<std::size_t>(nodeCount));
    rank.resize(static_cast<std::size_t>(nodeCount), 0);
    for (int i = 0; i < nodeCount; ++i) parent[static_cast<std::size_t>(i)] = i;

    auto findRoot = [&parent](int x) {
        int r = x;
        while (parent[static_cast<std::size_t>(r)] != r) {
            r = parent[static_cast<std::size_t>(r)];
        }
        while (parent[static_cast<std::size_t>(x)] != x) {
            const int next = parent[static_cast<std::size_t>(x)];
            parent[static_cast<std::size_t>(x)] = r;
            x = next;
        }
        return r;
    };

    Heap<KruskalEdge, KruskalMinCmp> heap;
    for (const KruskalEdge& e : edges) heap.push(e);
    while (!heap.empty() && static_cast<int>(out.size()) < nodeCount - 1) {
        const KruskalEdge e = heap.pop();
        const int a = findRoot(e.u);
        const int b = findRoot(e.v);
        if (a == b) continue;  // 已连通，会形成环
        if (rank[static_cast<std::size_t>(a)] < rank[static_cast<std::size_t>(b)]) {
            parent[static_cast<std::size_t>(a)] = b;
        } else {
            parent[static_cast<std::size_t>(b)] = a;
            if (rank[static_cast<std::size_t>(a)] == rank[static_cast<std::size_t>(b)]) {
                ++rank[static_cast<std::size_t>(a)];
            }
        }
        out.push_back(e);
    }
}

}  // namespace ds
