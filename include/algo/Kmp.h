// 串的模式匹配：KMP。前缀函数 next[i] 表示模式串前 i+1 个字符的最长相等前后缀长度。
// 查询候选复核用；主索引仍是哈希/Trie/bigram，不会退化成全表扫描。
#pragma once

#include <cstddef>
#include <string>

#include "core/Vector.h"

namespace ds {

inline bool kmpContains(const std::string& text, const std::string& pattern) {
    if (pattern.empty()) return true;
    const std::size_t m = pattern.size();
    if (text.size() < m) return false;

    Vector<int> pi;
    pi.resize(m, 0);
    for (std::size_t i = 1, j = 0; i < m; ++i) {
        while (j > 0 && pattern[i] != pattern[j]) j = static_cast<std::size_t>(pi[j - 1]);
        if (pattern[i] == pattern[j]) ++j;
        pi[i] = static_cast<int>(j);
    }
    for (std::size_t i = 0, j = 0; i < text.size(); ++i) {
        while (j > 0 && text[i] != pattern[j]) j = static_cast<std::size_t>(pi[j - 1]);
        if (text[i] == pattern[j]) ++j;
        if (j == m) return true;
    }
    return false;
}

}  // namespace ds
