// 时变拥挤度（F6）：按道路类型 × 96 个 15 分钟片存通行效率系数。
// 不逐边存 96 个数；边只保留 roadType + 基础 cong。
#pragma once

#include <cstddef>
#include <cstdint>

#include "core/Vector.h"

namespace ds {

constexpr int kTimeSlices = 96;        // 96 个 15 分钟片 = 24 小时
constexpr int kSliceSeconds = 900;     // 每片 15 分钟
constexpr int kRoadTypeCount = 3;      // 0 步道 / 1 主路 / 2 窄巷·台阶
constexpr int kTimeCells = kRoadTypeCount * kTimeSlices;

struct RoadTimeProfile {
    // 扁平存放：factor[roadType * kTimeSlices + slice]；空表示尚未加载，按 1.0 处理
    Vector<float> factors;

    void reset() {
        factors.clear();
        factors.resize(static_cast<std::size_t>(kTimeCells), 1.0f);
    }

    bool empty() const { return factors.size() != static_cast<std::size_t>(kTimeCells); }

    static int normSlice(int slice) {
        slice %= kTimeSlices;
        return slice < 0 ? slice + kTimeSlices : slice;
    }

    float at(int roadType, int slice) const {
        if (empty() || roadType < 0 || roadType >= kRoadTypeCount) return 1.0f;
        const int sl = normSlice(slice);
        return factors[static_cast<std::size_t>(roadType * kTimeSlices + sl)];
    }

    void set(int roadType, int slice, float factor) {
        if (roadType < 0 || roadType >= kRoadTypeCount) return;
        if (factors.size() != static_cast<std::size_t>(kTimeCells)) reset();
        factors[static_cast<std::size_t>(roadType * kTimeSlices + normSlice(slice))] = factor;
    }
};

}  // namespace ds
