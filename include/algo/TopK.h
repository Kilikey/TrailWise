// top-K 部分排序：小顶堆维护 K 个元素，O(n log K)，不做全排序（计划书 5.1）
#pragma once

#include "core/Heap.h"
#include "core/Vector.h"

namespace ds {

// key 为评分函数：key(item) 越大越靠前。结果按分数降序写入 out。
template <class T, class KeyFn>
void topK(const Vector<T>& items, int k, KeyFn key, Vector<T>& out) {
    out.clear();
    if (k <= 0 || items.empty()) return;

    // 堆顶是当前保留元素中分数最小的（小顶堆）
    auto cmp = [&key](const T& a, const T& b) { return key(a) < key(b); };
    Heap<T, decltype(cmp)> heap(cmp);

    for (const T& it : items) {
        if (heap.size() < static_cast<std::size_t>(k)) {
            heap.push(it);
        } else if (key(it) > key(heap.top())) {
            heap.replaceTop(it);
        }
    }

    out.reserve(heap.size());
    while (!heap.empty()) out.push_back(heap.pop());  // 小顶堆弹出：升序

    // 反转为降序
    for (std::size_t i = 0; i < out.size() / 2; ++i) {
        std::swap(out[i], out[out.size() - 1 - i]);
    }
}

}  // namespace ds
