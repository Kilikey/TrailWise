// 二叉堆：Cmp(a, b) == true 表示 a 的优先级高于 b（即 a 应更靠近堆顶）
#pragma once

#include <utility>

#include "core/Vector.h"

namespace ds {

template <class T, class Cmp>
class Heap {
public:
    Heap() = default;
    explicit Heap(Cmp cmp) : cmp_(cmp) {}

    bool empty() const { return a_.empty(); }
    std::size_t size() const { return a_.size(); }
    void clear() { a_.clear(); }

    const T& top() const { return a_[0]; }

    void push(const T& v) {
        a_.push_back(v);
        siftUp(a_.size() - 1);
    }
    void push(T&& v) {
        a_.push_back(std::move(v));
        siftUp(a_.size() - 1);
    }
    T pop() {
        T ret = std::move(a_[0]);
        T last = std::move(a_.back());
        a_.pop_back();
        if (!a_.empty()) {
            a_[0] = std::move(last);
            siftDown(0);
        }
        return ret;
    }

    // 替换堆顶（用于定长 top-K）
    void replaceTop(const T& v) {
        a_[0] = v;
        siftDown(0);
    }

private:
    void siftUp(std::size_t i) {
        while (i > 0) {
            std::size_t p = (i - 1) / 2;
            if (!cmp_(a_[i], a_[p])) break;
            std::swap(a_[i], a_[p]);
            i = p;
        }
    }
    void siftDown(std::size_t i) {
        const std::size_t n = a_.size();
        for (;;) {
            std::size_t l = i * 2 + 1, r = l + 1, m = i;
            if (l < n && cmp_(a_[l], a_[m])) m = l;
            if (r < n && cmp_(a_[r], a_[m])) m = r;
            if (m == i) break;
            std::swap(a_[i], a_[m]);
            i = m;
        }
    }

    Vector<T> a_;
    Cmp cmp_{};
};

}  // namespace ds
