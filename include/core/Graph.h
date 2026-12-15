// 有向图：邻接表（head / next / to 三数组），边属性独立存放
#pragma once

#include <cstdint>

#include "core/Vector.h"

namespace ds {

enum Vehicle : std::uint8_t {
    kWalk = 1,     // 步行
    kBike = 2,     // 自行车
    kShuttle = 4,  // 电瓶车
};

struct Edge {
    int to = -1;
    float len = 0.f;       // 边长，米
    float v0 = 1.2f;       // 步行理想速度，米/秒（道路系数）
    float cong = 1.f;      // 拥挤度 (0,1]
    std::uint8_t vehMask = 3;   // 允许的交通工具位
    std::uint8_t roadType = 0;  // 0 步道 1 主路 2 窄巷/台阶
};

class Graph {
public:
    int addNode(float x, float y, std::uint8_t kind = 0) {
        nx_.push_back(x);
        ny_.push_back(y);
        nk_.push_back(kind);
        head_.push_back(-1);
        return static_cast<int>(nx_.size()) - 1;
    }

    void addEdge(int from, int to, const Edge& e) {
        Edge ed = e;
        ed.to = to;
        edges_.push_back(ed);
        next_.push_back(head_[from]);
        head_[from] = static_cast<int>(edges_.size()) - 1;
    }

    int nodeCount() const { return static_cast<int>(nx_.size()); }
    int edgeCount() const { return static_cast<int>(edges_.size()); }

    int head(int u) const { return head_[u]; }
    int nextEdge(int e) const { return next_[e]; }
    const Edge& edge(int e) const { return edges_[e]; }
    float x(int u) const { return nx_[u]; }
    float y(int u) const { return ny_[u]; }
    std::uint8_t nodeKind(int u) const { return nk_[u]; }

    // 不同交通工具相对步行理想速度的倍率（计划书 5.3）
    static double speedFactor(std::uint8_t mask) {
        if (mask == kBike) return 3.4;
        if (mask == kShuttle) return 4.6;
        return 1.0;
    }

private:
    Vector<float> nx_, ny_;
    Vector<std::uint8_t> nk_;
    Vector<int> head_, next_;
    Vector<Edge> edges_;
};

}  // namespace ds
