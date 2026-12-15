// 场景索引层：名称哈希 / 前缀 Trie / 名称 bigram 倒排 / 类别位图（计划书 4.4、F3）
#pragma once

#include <string>

#include "core/Bitmap.h"
#include "core/HashMap.h"
#include "core/Vector.h"
#include "store/DataStore.h"

namespace ds {

// UTF-8 字节前缀树；子节点用 Vector 线性查找（节点扇出通常很小）
class PrefixTrie {
public:
    void clear();
    void insert(const std::string& key, int id);
    void prefix(const std::string& key, Vector<int>& out) const;

private:
    struct Child {
        unsigned char ch;
        int next;
    };
    struct Node {
        Vector<Child> children;
        Vector<int> ids;
    };

    int childOf(int node, unsigned char ch) const;
    int addChild(int node, unsigned char ch);
    void collect(int node, Vector<int>& out) const;

    Vector<Node> nodes_;
};

// 一个场景的全部查询索引；构建一次，查询只走索引，不再全表扫描
class SceneIndex {
public:
    static constexpr int kMaxCat = 22;

    void build(const SceneData& scene);

    // 多关键字（空格分隔，AND 关系）+ 类别过滤的候选集合
    void candidates(const std::string& text, int catFilter, Bitmap& out) const;

    // 兴趣过滤候选（F1）：interestMask 为 8 位兴趣掩码（0 = 不限兴趣，取所有带标签的 POI），
    // 再与类别位图求交；结果供 AppService 做 top-K 推荐。
    void interestCandidates(int interestMask, int catFilter, Bitmap& out) const;

    // 按 评分/热度 + 名称命中加权 取 top-K（K 以外的候选不参与排序）
    // sortKey：0 综合（评分/热度/名称命中）；1 热度优先；2 评分优先
    void query(const std::string& text, int catFilter, int k, Vector<int>& out) const;
    void query(const std::string& text, int catFilter, int k, int sortKey, Vector<int>& out) const;

    const SceneData* scene() const { return scene_; }

private:
    void termMask(const std::string& term, Bitmap& out) const;
    double bonusOf(int poiIndex, const Vector<std::string>& terms) const;

    static std::string normalize(const std::string& s);
    static bool startsWith(const std::string& s, const std::string& p);
    static bool contains(const std::string& s, const std::string& p);

    const SceneData* scene_ = nullptr;
    Bitmap all_;
    Bitmap tagged_;                // tags != 0 的 POI
    Vector<Bitmap> catBits_;
    Vector<Bitmap> interestBits_;  // 8 个兴趣位图
    StrMap<Vector<int>> exact_;
    StrMap<Vector<int>> unigram_;
    StrMap<Vector<int>> bigram_;
    PrefixTrie trie_;
};

}  // namespace ds
