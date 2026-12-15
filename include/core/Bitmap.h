// 自研位图：index 层用它做类别过滤与多关键字求交（计划书 2.2 F3/F4、4.1）
#pragma once

#include <cstddef>
#include <cstdint>

#include "core/Vector.h"

namespace ds {

class Bitmap {
public:
    Bitmap() = default;
    explicit Bitmap(std::size_t bits) { resize(bits); }

    void resize(std::size_t bits) {
        bits_ = bits;
        const std::size_t words = (bits + 63) / 64;
        w_.clear();
        w_.resize(words, 0);
    }

    std::size_t size() const { return bits_; }

    void clear() {
        for (std::size_t i = 0; i < w_.size(); ++i) w_[i] = 0;
    }

    void set(std::size_t i) {
        if (i < bits_) w_[i >> 6] |= (1ull << (i & 63));
    }
    void reset(std::size_t i) {
        if (i < bits_) w_[i >> 6] &= ~(1ull << (i & 63));
    }
    bool test(std::size_t i) const {
        return i < bits_ && ((w_[i >> 6] >> (i & 63)) & 1ull) != 0;
    }

    std::size_t count() const {
        std::size_t c = 0;
        for (std::size_t i = 0; i < w_.size(); ++i) c += static_cast<std::size_t>(popcount(w_[i]));
        return c;
    }

    void andWith(const Bitmap& o) {
        const std::size_t n = w_.size() < o.w_.size() ? w_.size() : o.w_.size();
        for (std::size_t i = 0; i < n; ++i) w_[i] &= o.w_[i];
        for (std::size_t i = n; i < w_.size(); ++i) w_[i] = 0;
        trimTail();
    }
    void orWith(const Bitmap& o) {
        const std::size_t n = w_.size() < o.w_.size() ? w_.size() : o.w_.size();
        for (std::size_t i = 0; i < n; ++i) w_[i] |= o.w_[i];
        trimTail();
    }
    void andNotWith(const Bitmap& o) {
        const std::size_t n = w_.size() < o.w_.size() ? w_.size() : o.w_.size();
        for (std::size_t i = 0; i < n; ++i) w_[i] &= ~o.w_[i];
        trimTail();
    }

    template <class F>
    void forEachSet(F&& f) const {
        for (std::size_t wi = 0; wi < w_.size(); ++wi) {
            std::uint64_t x = w_[wi];
            while (x) {
                const int b = ctz(x);
                const std::size_t idx = wi * 64 + static_cast<std::size_t>(b);
                if (idx < bits_) f(idx);
                x &= x - 1;
            }
        }
    }

private:
    static unsigned popcount(std::uint64_t x) {
#if defined(__GNUC__) || defined(__clang__)
        return static_cast<unsigned>(__builtin_popcountll(x));
#else
        unsigned c = 0;
        while (x) { x &= x - 1; ++c; }
        return c;
#endif
    }
    static int ctz(std::uint64_t x) {
#if defined(__GNUC__) || defined(__clang__)
        return __builtin_ctzll(x);
#else
        int c = 0;
        while ((x & 1ull) == 0) { x >>= 1; ++c; }
        return c;
#endif
    }
    void trimTail() {
        if (w_.empty() || (bits_ & 63) == 0) return;
        w_[w_.size() - 1] &= ((1ull << (bits_ & 63)) - 1ull);
    }

    Vector<std::uint64_t> w_;
    std::size_t bits_ = 0;
};

}  // namespace ds
