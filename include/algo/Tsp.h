// F8 多点闭环（TSP 变体）：全排列 / Held-Karp / 分支限界 / 最近邻 + 2-opt
// 输入为 n×n 代价矩阵（0 = 起点，1..n-1 = 目标点），求从 0 出发访问全部目标并回到 0 的最小代价闭环。
#pragma once

#include <cmath>
#include <limits>
#include <string>
#include <utility>

#include "algo/Dijkstra.h"
#include "core/Vector.h"

namespace ds {

enum TourAlgorithm {
    kTourAuto = 0,        // 按规模自动选择
    kTourBrute = 1,       // 全排列（k ≤ 8）
    kTourHeldKarp = 2,    // Held-Karp 状态压缩 DP（k ≤ 14）
    kTourBranchBound = 3, // 分支限界（k ≤ 18）
    kTourNN2Opt = 4,      // 最近邻 + 2-opt（任意规模，近似）
};

inline const char* tourAlgorithmName(int algorithm) {
    switch (algorithm) {
        case kTourBrute: return "全排列";
        case kTourHeldKarp: return "Held-Karp";
        case kTourBranchBound: return "分支限界";
        case kTourNN2Opt: return "最近邻+2-opt";
        default: return "自动";
    }
}

struct TspResult {
    Vector<int> order;   // 目标位置顺序（0..n-2，对应矩阵顶点 +1）
    double cost = 0.0;   // 闭环总代价
    bool exact = false;  // 是否已证明最优
    bool capped = false; // 分支限界触发节点上限（返回当前最好解）
    int algorithm = 0;   // 实际所用算法
    std::string error;   // 失败原因
};

struct TourResult {
    bool ok = false;
    Vector<int> order;                 // 访问顺序（输入 targets 的 POI 下标）
    Vector<int> nodes;                 // 完整顶点路径：起点 → 目标… → 起点
    Vector<RouteSegment> segments;     // 逐段明细（地图分段着色 / 统计）
    double length = 0.0;               // 总里程，米
    double time = 0.0;                 // 总时间，秒（按各段矩阵时间求和）
    double cost = 0.0;                 // 优化目标代价（当前为时间）
    double gap = 0.0;                  // 相对最优/下界的 gap（0..1）
    double referenceCost = 0.0;        // 对比基准（最优值或下界）
    bool referenceIsOptimal = false;   // 基准是否最优值（否则为下界）
    bool exact = false;                // 是否精确最优
    bool capped = false;               // 分支限界是否被节点上限截断
    int algorithm = 0;                 // 实际所用算法
    std::string error;
};

namespace tsp_detail {

inline double at(const Vector<double>& c, int n, int i, int j) {
    return c[static_cast<std::size_t>(i) * static_cast<std::size_t>(n) + static_cast<std::size_t>(j)];
}

constexpr double kInf = 1e18;

// 课程作业要求核心算法自己写：排列的“下一个字典序”和区间反转也手写，
// 不借用 <algorithm> 的 next_permutation / reverse。
inline bool nextPermutation(Vector<int>& a) {
    if (a.size() < 2) return false;
    int i = static_cast<int>(a.size()) - 2;
    while (i >= 0 && a[static_cast<std::size_t>(i)] >= a[static_cast<std::size_t>(i + 1)]) --i;
    if (i < 0) return false;
    int j = static_cast<int>(a.size()) - 1;
    while (a[static_cast<std::size_t>(j)] <= a[static_cast<std::size_t>(i)]) --j;
    std::swap(a[static_cast<std::size_t>(i)], a[static_cast<std::size_t>(j)]);
    for (int l = i + 1, r = static_cast<int>(a.size()) - 1; l < r; ++l, --r) {
        std::swap(a[static_cast<std::size_t>(l)], a[static_cast<std::size_t>(r)]);
    }
    return true;
}

inline void reverseRange(Vector<int>& a, int l, int r) {
    while (l < r) {
        std::swap(a[static_cast<std::size_t>(l)], a[static_cast<std::size_t>(r)]);
        ++l;
        --r;
    }
}

// 上下界：所有顶点最小出边和 / 最小入边和，两者都是 ATSP 合法下界
inline double lowerBound(const Vector<double>& c, int n) {
    if (n <= 1) return 0.0;
    double outSum = 0.0, inSum = 0.0;
    for (int i = 0; i < n; ++i) {
        double m = kInf;
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            const double v = at(c, n, i, j);
            if (v < m) m = v;
        }
        if (m >= kInf / 2) return kInf;
        outSum += m;
    }
    for (int j = 0; j < n; ++j) {
        double m = kInf;
        for (int i = 0; i < n; ++i) {
            if (i == j) continue;
            const double v = at(c, n, i, j);
            if (v < m) m = v;
        }
        if (m >= kInf / 2) return kInf;
        inSum += m;
    }
    return outSum > inSum ? outSum : inSum;
}

inline double tourCost(const Vector<double>& c, int n, const Vector<int>& order) {
    const int k = n - 1;
    if (k <= 0) return 0.0;
    double s = at(c, n, 0, order[0] + 1);
    for (int i = 1; i < k; ++i) s += at(c, n, order[i - 1] + 1, order[i] + 1);
    s += at(c, n, order[k - 1] + 1, 0);
    return s;
}

inline TspResult solveBrute(const Vector<double>& c, int n) {
    TspResult res;
    res.algorithm = kTourBrute;
    const int k = n - 1;
    if (k <= 0) {
        res.cost = 0.0;
        res.exact = true;
        return res;
    }
    if (k > 8) {
        res.error = "全排列仅支持 ≤ 8 个目标";
        return res;
    }
    Vector<int> perm;
    perm.reserve(static_cast<std::size_t>(k));
    for (int i = 0; i < k; ++i) perm.push_back(i);
    double best = kInf;
    do {
        const double s = tourCost(c, n, perm);
        if (s < best) {
            best = s;
            res.order = perm;
        }
    } while (tsp_detail::nextPermutation(perm));
    res.cost = best;
    res.exact = true;
    return res;
}

inline TspResult solveHeldKarp(const Vector<double>& c, int n) {
    TspResult res;
    res.algorithm = kTourHeldKarp;
    const int k = n - 1;
    if (k <= 0) {
        res.cost = 0.0;
        res.exact = true;
        return res;
    }
    if (k > 14) {
        res.error = "Held-Karp 仅支持 ≤ 14 个目标";
        return res;
    }
    const int states = 1 << k;
    const std::size_t cells = static_cast<std::size_t>(states) * static_cast<std::size_t>(k);
    Vector<double> dp;
    Vector<int> parent;
    dp.resize(cells, kInf);
    parent.resize(cells, -1);
    auto idx = [k](int mask, int j) {
        return static_cast<std::size_t>(mask) * static_cast<std::size_t>(k) +
               static_cast<std::size_t>(j);
    };
    for (int j = 0; j < k; ++j) dp[idx(1 << j, j)] = at(c, n, 0, j + 1);

    for (int mask = 1; mask < states; ++mask) {
        for (int j = 0; j < k; ++j) {
            if ((mask & (1 << j)) == 0) continue;
            const double cur = dp[idx(mask, j)];
            if (cur >= kInf / 2) continue;
            for (int l = 0; l < k; ++l) {
                if (mask & (1 << l)) continue;
                const int nm = mask | (1 << l);
                const double nd = cur + at(c, n, j + 1, l + 1);
                if (nd < dp[idx(nm, l)]) {
                    dp[idx(nm, l)] = nd;
                    parent[idx(nm, l)] = j;
                }
            }
        }
    }
    const int full = states - 1;
    double best = kInf;
    int bestJ = -1;
    for (int j = 0; j < k; ++j) {
        const double cand = dp[idx(full, j)] + at(c, n, j + 1, 0);
        if (cand < best) {
            best = cand;
            bestJ = j;
        }
    }
    if (bestJ < 0) {
        res.error = "Held-Karp 未找到可行闭环";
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

inline TspResult solveNN2Opt(const Vector<double>& c, int n) {
    TspResult res;
    res.algorithm = kTourNN2Opt;
    const int k = n - 1;
    if (k <= 0) {
        res.cost = 0.0;
        return res;
    }
    Vector<unsigned char> used;
    used.resize(static_cast<std::size_t>(k), 0);
    Vector<int> order;
    order.reserve(static_cast<std::size_t>(k));
    int cur = 0;  // 矩阵顶点
    for (int step = 0; step < k; ++step) {
        int bestU = -1;
        double bestW = kInf;
        for (int u = 0; u < k; ++u) {
            if (used[static_cast<std::size_t>(u)]) continue;
            const double w = at(c, n, cur, u + 1);
            if (w < bestW) {
                bestW = w;
                bestU = u;
            }
        }
        if (bestU < 0) {
            res.error = "最近邻未找到可行闭环";
            return res;
        }
        order.push_back(bestU);
        used[static_cast<std::size_t>(bestU)] = 1;
        cur = bestU + 1;
    }
    double best = tourCost(c, n, order);
    bool improved = true;
    while (improved) {
        improved = false;
        for (int i = 0; i < k && !improved; ++i) {
            for (int j = i + 1; j < k; ++j) {
                tsp_detail::reverseRange(order, i, j);
                const double cc = tourCost(c, n, order);
                if (cc + 1e-12 < best) {
                    best = cc;
                    improved = true;
                    break;
                }
                tsp_detail::reverseRange(order, i, j);
            }
        }
    }
    res.order = order;
    res.cost = tourCost(c, n, order);
    res.exact = false;
    return res;
}

inline TspResult solveBranchBound(const Vector<double>& c, int n) {
    TspResult res;
    res.algorithm = kTourBranchBound;
    const int k = n - 1;
    if (k <= 0) {
        res.cost = 0.0;
        res.exact = true;
        return res;
    }
    if (k > 18) {
        res.error = "分支限界仅支持 ≤ 18 个目标";
        return res;
    }

    // 初始上界：最近邻 + 2-opt
    const TspResult nn = solveNN2Opt(c, n);
    if (!nn.error.empty()) {
        res.error = nn.error;
        return res;
    }
    double bestCost = nn.cost;
    Vector<int> bestOrder = nn.order;

    Vector<unsigned char> used;
    used.resize(static_cast<std::size_t>(k), 0);
    Vector<int> curOrder;
    curOrder.reserve(static_cast<std::size_t>(k));

    auto lowerFrom = [&](int current, double costSoFar, int remaining) {
        double lb = costSoFar;
        if (remaining == 0) return lb + at(c, n, current, 0);
        double m = kInf;
        for (int u = 0; u < k; ++u) {
            if (!used[static_cast<std::size_t>(u)]) {
                const double v = at(c, n, current, u + 1);
                if (v < m) m = v;
            }
        }
        lb += m;
        for (int u = 0; u < k; ++u) {
            if (used[static_cast<std::size_t>(u)]) continue;
            double mu = at(c, n, u + 1, 0);
            for (int v = 0; v < k; ++v) {
                if (v == u || used[static_cast<std::size_t>(v)]) continue;
                const double w = at(c, n, u + 1, v + 1);
                if (w < mu) mu = w;
            }
            lb += mu;
        }
        return lb;
    };

    const long long kNodeCap = 3000000;
    long long steps = 0;
    bool capped = false;
    auto dfs = [&](auto&& self, int current, double costSoFar, int remaining, double lb) -> void {
        if (capped) return;
        if (++steps > kNodeCap) {
            capped = true;
            return;
        }
        if (remaining == 0) {
            const double total = costSoFar + at(c, n, current, 0);
            if (total + 1e-12 < bestCost) {
                bestCost = total;
                bestOrder = curOrder;
            }
            return;
        }
        if (lb >= bestCost - 1e-12) return;

        // 候选按离当前点代价升序，尽早找到好解
        Vector<int> cand;
        cand.reserve(static_cast<std::size_t>(remaining));
        for (int u = 0; u < k; ++u) {
            if (!used[static_cast<std::size_t>(u)]) cand.push_back(u);
        }
        for (std::size_t i = 1; i < cand.size(); ++i) {
            const int key = cand[i];
            const double kw = at(c, n, current, key + 1);
            std::size_t j = i;
            while (j > 0 && at(c, n, current, cand[j - 1] + 1) > kw) {
                cand[j] = cand[j - 1];
                --j;
            }
            cand[j] = key;
        }

        for (const int u : cand) {
            if (capped) return;
            used[static_cast<std::size_t>(u)] = 1;
            curOrder.push_back(u);
            const double nc = costSoFar + at(c, n, current, u + 1);
            const double childLb = lowerFrom(u + 1, nc, remaining - 1);
            self(self, u + 1, nc, remaining - 1, childLb);
            curOrder.pop_back();
            used[static_cast<std::size_t>(u)] = 0;
        }
    };

    const double rootLb = lowerFrom(0, 0.0, k);
    dfs(dfs, 0, 0.0, k, rootLb);

    res.order = bestOrder;
    res.cost = bestCost;
    res.exact = !capped;
    res.capped = capped;
    return res;
}

}  // namespace tsp_detail

// 通用下界（供 gap 计算）
inline double tspLowerBound(const Vector<double>& cost, int n) {
    return tsp_detail::lowerBound(cost, n);
}

// 解 TSP 闭环；cost 为 n×n 矩阵，0 为起点，1..n-1 为目标点
inline TspResult tspSolve(const Vector<double>& cost, int n, int algorithm = kTourAuto) {
    TspResult res;
    if (n < 1 || cost.size() < static_cast<std::size_t>(n) * static_cast<std::size_t>(n)) {
        res.error = "TSP 代价矩阵不完整";
        return res;
    }
    const int k = n - 1;
    if (algorithm == kTourAuto) {
        if (k <= 8) algorithm = kTourBrute;
        else if (k <= 14) algorithm = kTourHeldKarp;
        else if (k <= 18) algorithm = kTourBranchBound;
        else algorithm = kTourNN2Opt;
    }
    switch (algorithm) {
        case kTourBrute: return tsp_detail::solveBrute(cost, n);
        case kTourHeldKarp: return tsp_detail::solveHeldKarp(cost, n);
        case kTourBranchBound: return tsp_detail::solveBranchBound(cost, n);
        case kTourNN2Opt: return tsp_detail::solveNN2Opt(cost, n);
        default:
            res.error = "未知 TSP 算法";
            return res;
    }
}

}  // namespace ds
