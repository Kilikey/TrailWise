// 自研动态数组：core 层不允许出现 std::vector（见计划书 3.1 自研边界）
#pragma once

#include <cstddef>
#include <new>
#include <utility>

namespace ds {

template <class T>
class Vector {
public:
    using iterator = T*;
    using const_iterator = const T*;

    Vector() = default;
    ~Vector() { destroy(); ::operator delete(p_); }

    Vector(const Vector& o) { copyFrom(o); }
    Vector(Vector&& o) noexcept : p_(o.p_), n_(o.n_), cap_(o.cap_) {
        o.p_ = nullptr;
        o.n_ = o.cap_ = 0;
    }
    Vector& operator=(const Vector& o) {
        if (this != &o) {
            clear();
            copyFrom(o);
        }
        return *this;
    }
    Vector& operator=(Vector&& o) noexcept {
        if (this != &o) {
            destroy();
            ::operator delete(p_);
            p_ = o.p_;
            n_ = o.n_;
            cap_ = o.cap_;
            o.p_ = nullptr;
            o.n_ = o.cap_ = 0;
        }
        return *this;
    }

    void clear() {
        destroy();
        n_ = 0;
    }

    void reserve(std::size_t c) {
        if (c <= cap_) return;
        T* np = alloc(c);
        for (std::size_t i = 0; i < n_; ++i) new (np + i) T(std::move(p_[i]));
        destroy();
        ::operator delete(p_);
        p_ = np;
        cap_ = c;
    }

    void push_back(const T& v) {
        grow();
        new (p_ + n_) T(v);
        ++n_;
    }
    void push_back(T&& v) {
        grow();
        new (p_ + n_) T(std::move(v));
        ++n_;
    }
    template <class... A>
    T& emplace_back(A&&... a) {
        grow();
        T* t = new (p_ + n_) T(std::forward<A>(a)...);
        ++n_;
        return *t;
    }
    void pop_back() {
        if (n_) {
            p_[n_ - 1].~T();
            --n_;
        }
    }

    void resize(std::size_t n) {
        if (n < n_) {
            for (std::size_t i = n; i < n_; ++i) p_[i].~T();
        } else {
            reserve(n > cap_ ? n : cap_);
            for (std::size_t i = n_; i < n; ++i) new (p_ + i) T();
        }
        n_ = n;
    }
    void resize(std::size_t n, const T& v) {
        if (n < n_) {
            for (std::size_t i = n; i < n_; ++i) p_[i].~T();
        } else {
            reserve(n > cap_ ? n : cap_);
            for (std::size_t i = n_; i < n; ++i) new (p_ + i) T(v);
        }
        n_ = n;
    }

    T& operator[](std::size_t i) { return p_[i]; }
    const T& operator[](std::size_t i) const { return p_[i]; }
    T& front() { return p_[0]; }
    const T& front() const { return p_[0]; }
    T& back() { return p_[n_ - 1]; }
    const T& back() const { return p_[n_ - 1]; }

    std::size_t size() const { return n_; }
    bool empty() const { return n_ == 0; }
    std::size_t capacity() const { return cap_; }

    T* data() { return p_; }
    const T* data() const { return p_; }
    iterator begin() { return p_; }
    iterator end() { return p_ + n_; }
    const_iterator begin() const { return p_; }
    const_iterator end() const { return p_ + n_; }

    void swap(Vector& o) noexcept {
        std::swap(p_, o.p_);
        std::swap(n_, o.n_);
        std::swap(cap_, o.cap_);
    }

private:
    static T* alloc(std::size_t c) {
        return static_cast<T*>(::operator new(sizeof(T) * (c ? c : 1)));
    }
    void destroy() {
        for (std::size_t i = 0; i < n_; ++i) p_[i].~T();
    }
    void grow() {
        if (n_ == cap_) reserve(cap_ ? cap_ * 2 : 8);
    }
    void copyFrom(const Vector& o) {
        if (!o.n_) return;
        p_ = alloc(o.n_);
        cap_ = o.n_;
        for (std::size_t i = 0; i < o.n_; ++i) new (p_ + i) T(o.p_[i]);
        n_ = o.n_;
    }

    T* p_ = nullptr;
    std::size_t n_ = 0;
    std::size_t cap_ = 0;
};

}  // namespace ds
