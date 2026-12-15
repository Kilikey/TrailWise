// 链式哈希表（string -> V），用于名称索引；计划书 4.4 的“名称哈希”
#pragma once

#include <cstdint>
#include <string>

#include "core/Vector.h"

namespace ds {

template <class V>
class StrMap {
public:
    StrMap() { buckets_.resize(kInit, -1); }

    V* find(const std::string& key) {
        const int i = findIndex(key);
        return i < 0 ? nullptr : &nodes_[i].value;
    }
    const V* find(const std::string& key) const {
        const int i = findIndex(key);
        return i < 0 ? nullptr : &nodes_[i].value;
    }

    V& operator[](const std::string& key) {
        int i = findIndex(key);
        if (i < 0) {
            i = insert(key, V{});
        }
        return nodes_[i].value;
    }

    bool contains(const std::string& key) const { return findIndex(key) >= 0; }
    std::size_t size() const { return nodes_.size(); }

    void clear() {
        nodes_.clear();
        buckets_.resize(0);
        buckets_.resize(kInit, -1);
    }

private:
    struct Node {
        std::string key;
        V value;
        int next = -1;
    };

    static constexpr std::size_t kInit = 16;

    static std::uint64_t hashOf(const std::string& s) {
        std::uint64_t h = 1469598103934665603ull;  // FNV-1a 64
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ull;
        }
        return h;
    }

    int findIndex(const std::string& key) const {
        if (buckets_.empty()) return -1;
        const int b = static_cast<int>(hashOf(key) & (buckets_.size() - 1));
        for (int i = buckets_[b]; i >= 0; i = nodes_[i].next) {
            if (nodes_[i].key == key) return i;
        }
        return -1;
    }

    int insert(const std::string& key, const V& v) {
        if ((nodes_.size() + 1) * 4 > buckets_.size() * 3) rehash();
        const int b = static_cast<int>(hashOf(key) & (buckets_.size() - 1));
        Node n;
        n.key = key;
        n.value = v;
        n.next = buckets_[b];
        nodes_.push_back(std::move(n));
        buckets_[b] = static_cast<int>(nodes_.size() - 1);
        return buckets_[b];
    }

    void rehash() {
        const std::size_t nb = buckets_.size() * 2;
        buckets_.resize(0);
        buckets_.resize(nb, -1);
        for (std::size_t i = 0; i < nodes_.size(); ++i) {
            const int b = static_cast<int>(hashOf(nodes_[i].key) & (nb - 1));
            nodes_[i].next = buckets_[b];
            buckets_[b] = static_cast<int>(i);
        }
    }

    Vector<int> buckets_;
    Vector<Node> nodes_;
};

}  // namespace ds
