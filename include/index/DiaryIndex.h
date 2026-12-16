// F10/F11 日记索引：标题哈希（精确查找）+ 字节 bigram 倒排（全文检索）
#pragma once

#include <string>

#include "core/HashMap.h"
#include "core/Vector.h"

namespace ds {

class DiaryIndex {
public:
    void clear();

    // 新增/删除一条日记；title 用精确原文，text 用原文。add/remove 必须成对、同一份内容。
    void add(int id, const std::string& title, const std::string& text);
    void remove(int id, const std::string& title, const std::string& text);

    // F10 名称精确查找：同名多条时返回最新加入的一条
    bool findByName(const std::string& title, int& outId) const;

    // F11 全文检索候选：大小写不敏感的子串 bigram 倒排求交；结果未做子串复核（由调用方复核）
    void searchIds(const std::string& query, Vector<int>& outIds) const;

    std::size_t size() const { return allIds_.size(); }

private:
    StrMap<Vector<int>> titles_;
    StrMap<Vector<int>> postings_;
    Vector<int> allIds_;
};

}  // namespace ds
