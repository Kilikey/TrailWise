#include "index/SceneIndex.h"

#include "algo/Kmp.h"

#include <cmath>
#include <cstddef>

#include "algo/TopK.h"

namespace ds {
namespace {
// 按空白切分关键字（空格 / Tab）
Vector<std::string> splitTerms(const std::string& s) {
    Vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ' ' || c == '\t') {
            if (!cur.empty()) {
                out.push_back(cur);
                cur.clear();
            }
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

// 两个升序倒排表求交（O(lenA + lenB)，不分配位图）
void intersectSorted(const Vector<int>& a, const Vector<int>& b, Vector<int>& out) {
    out.clear();
    std::size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] < b[j]) {
            ++i;
        } else if (b[j] < a[i]) {
            ++j;
        } else {
            out.push_back(a[i]);
            ++i;
            ++j;
        }
    }
}

}  // namespace

// ---------------------------------------------------------------- PrefixTrie

void PrefixTrie::clear() { nodes_.clear(); }

int PrefixTrie::childOf(int node, unsigned char ch) const {
    const Vector<Child>& cs = nodes_[static_cast<std::size_t>(node)].children;
    for (const Child& c : cs) {
        if (c.ch == ch) return c.next;
    }
    return -1;
}

int PrefixTrie::addChild(int node, unsigned char ch) {
    // 先压入新节点，再挂到父节点，避免 Vector 扩容使引用失效
    nodes_.push_back(Node{});
    const int idx = static_cast<int>(nodes_.size()) - 1;
    Child c;
    c.ch = ch;
    c.next = idx;
    nodes_[static_cast<std::size_t>(node)].children.push_back(c);
    return idx;
}

void PrefixTrie::insert(const std::string& key, int id) {
    if (nodes_.empty()) nodes_.push_back(Node{});
    int cur = 0;
    for (unsigned char ch : key) {
        int nxt = childOf(cur, ch);
        if (nxt < 0) nxt = addChild(cur, ch);
        cur = nxt;
    }
    nodes_[static_cast<std::size_t>(cur)].ids.push_back(id);
}

void PrefixTrie::collect(int node, Vector<int>& out) const {
    const Node& n = nodes_[static_cast<std::size_t>(node)];
    for (int id : n.ids) out.push_back(id);
    for (const Child& c : n.children) collect(c.next, out);
}

void PrefixTrie::prefix(const std::string& key, Vector<int>& out) const {
    out.clear();
    if (nodes_.empty()) return;
    int cur = 0;
    for (unsigned char ch : key) {
        const int nxt = childOf(cur, ch);
        if (nxt < 0) return;
        cur = nxt;
    }
    collect(cur, out);
}

// ---------------------------------------------------------------- SceneIndex

std::string SceneIndex::normalize(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c >= 'A' && c <= 'Z') out.push_back(static_cast<char>(c - 'A' + 'a'));
        else out.push_back(static_cast<char>(c));
    }
    return out;
}

bool SceneIndex::startsWith(const std::string& s, const std::string& p) {
    return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}

bool SceneIndex::contains(const std::string& s, const std::string& p) {
    return kmpContains(s, p);
}

void SceneIndex::build(const SceneData& scene) {
    scene_ = &scene;
    const std::size_t n = scene.pois.size();

    all_.resize(n);
    tagged_.resize(n);
    interestBits_.clear();
    interestBits_.resize(static_cast<std::size_t>(kInterestCount));
    for (Bitmap& b : interestBits_) b.resize(n);
    catBits_.clear();
    catBits_.resize(static_cast<std::size_t>(kMaxCat + 1));
    for (Bitmap& b : catBits_) b.resize(n);

    exact_.clear();
    unigram_.clear();
    bigram_.clear();
    trie_.clear();

    for (std::size_t i = 0; i < n; ++i) {
        const Poi& p = scene.pois[i];
        all_.set(i);
        if (p.tags != 0) tagged_.set(i);
        for (int b = 0; b < kInterestCount; ++b) {
            if ((p.tags & (1 << b)) != 0) interestBits_[static_cast<std::size_t>(b)].set(i);
        }
        if (p.cat >= 0 && p.cat <= kMaxCat) catBits_[static_cast<std::size_t>(p.cat)].set(i);

        const std::string name = normalize(p.name);
        exact_[name].push_back(static_cast<int>(i));
        trie_.insert(name, static_cast<int>(i));

        // 名称的字节 unigram / bigram 倒排（中文 UTF-8 下按字节做二元组即可做子串检索）
        for (std::size_t k = 0; k < name.size(); ++k) {
            std::string u(1, name[k]);
            unigram_[u].push_back(static_cast<int>(i));
            if (k + 1 < name.size()) {
                std::string bg;
                bg.push_back(name[k]);
                bg.push_back(name[k + 1]);
                bigram_[bg].push_back(static_cast<int>(i));
            }
        }
    }
}

void SceneIndex::termMask(const std::string& term, Bitmap& out) const {
    if (!scene_ || term.empty()) return;

    // 1) 名称完全相等（哈希）
    if (const Vector<int>* v = exact_.find(term)) {
        for (int id : *v) out.set(static_cast<std::size_t>(id));
    }

    // 2) 名称前缀（Trie）
    Vector<int> pre;
    trie_.prefix(term, pre);
    for (int id : pre) out.set(static_cast<std::size_t>(id));

    // 3) 名称子串：字节 bigram 倒排求交，再回查确认（避免跨词假阳性）
    if (term.size() == 1) {
        if (const Vector<int>* v = unigram_.find(term)) {
            for (int id : *v) out.set(static_cast<std::size_t>(id));
        }
    } else if (term.size() >= 2) {
        // 取各 bigram 的倒排表，按长度从小到大依次求交（有序归并，不分配位图）
        Vector<const Vector<int>*> lists;
        for (std::size_t i = 0; i + 1 < term.size(); ++i) {
            const Vector<int>* v = bigram_.find(term.substr(i, 2));
            if (!v) {
                lists.clear();
                break;
            }
            lists.push_back(v);
        }
        if (!lists.empty()) {
            for (std::size_t i = 1; i < lists.size(); ++i) {   // 按 posting 长度插入排序
                const Vector<int>* key = lists[i];
                std::size_t j = i;
                while (j > 0 && lists[j - 1]->size() > key->size()) {
                    lists[j] = lists[j - 1];
                    --j;
                }
                lists[j] = key;
            }
            Vector<int> cur = *lists[0];
            Vector<int> next;
            for (std::size_t li = 1; li < lists.size() && !cur.empty(); ++li) {
                intersectSorted(cur, *lists[li], next);
                cur = next;
            }
            for (int id : cur) {
                if (contains(normalize(scene_->pois[static_cast<std::size_t>(id)].name), term)) {
                    out.set(static_cast<std::size_t>(id));
                }
            }
        }
    }

    // 4) 类别名包含关键字：例如输入“咖啡”命中“咖啡馆”整个类别
    for (int c = 1; c <= kMaxCat; ++c) {
        if (c >= static_cast<int>(catBits_.size())) break;
        if (contains(std::string(categoryName(c)), term)) out.orWith(catBits_[static_cast<std::size_t>(c)]);
    }
}

void SceneIndex::candidates(const std::string& text, int catFilter, Bitmap& out) const {
    if (!scene_) {
        out.resize(0);
        return;
    }
    const std::size_t n = scene_->pois.size();

    if (catFilter > 0 && catFilter <= kMaxCat) out = catBits_[static_cast<std::size_t>(catFilter)];
    else out = all_;

    const Vector<std::string> terms = splitTerms(normalize(text));
    Bitmap tmp;
    for (const std::string& t : terms) {
        tmp.resize(n);
        termMask(t, tmp);
        out.andWith(tmp);
        if (out.count() == 0) break;
    }
}

void SceneIndex::interestCandidates(int interestMask, int catFilter, Bitmap& out) const {
    if (!scene_) {
        out.resize(0);
        return;
    }
    const std::size_t n = scene_->pois.size();
    const int mask = interestMask & ((1 << kInterestCount) - 1);
    if (mask == 0) {
        out = tagged_;  // 不限兴趣时只推荐带兴趣标签的 POI，避免把洗手间/停车场推出来
    } else {
        out.resize(n);
        for (int b = 0; b < kInterestCount; ++b) {
            if ((mask & (1 << b)) != 0) out.orWith(interestBits_[static_cast<std::size_t>(b)]);
        }
    }
    if (catFilter > 0 && catFilter <= kMaxCat) out.andWith(catBits_[static_cast<std::size_t>(catFilter)]);
}

double SceneIndex::bonusOf(int poiIndex, const Vector<std::string>& terms) const {
    if (terms.empty()) return 0.0;
    const std::string name = normalize(scene_->pois[static_cast<std::size_t>(poiIndex)].name);
    double best = 0.0;
    for (const std::string& t : terms) {
        if (name == t) {
            if (best < 120.0) best = 120.0;
        } else if (startsWith(name, t)) {
            if (best < 60.0) best = 60.0;
        } else if (contains(name, t)) {
            if (best < 30.0) best = 30.0;
        }
    }
    return best;
}

void SceneIndex::query(const std::string& text, int catFilter, int k, Vector<int>& out) const {
    query(text, catFilter, k, 0, out);
}

void SceneIndex::query(const std::string& text, int catFilter, int k, int sortKey,
                       Vector<int>& out) const {
    out.clear();
    if (!scene_ || k <= 0) return;

    Bitmap cand;
    candidates(text, catFilter, cand);
    if (cand.count() == 0) return;

    const Vector<std::string> terms = splitTerms(normalize(text));

    struct Item {
        int id;
        double score;
    };
    Vector<Item> items;
    items.reserve(cand.count());
    cand.forEachSet([this, &items, &terms, sortKey](std::size_t i) {
        const Poi& p = scene_->pois[i];
        double score = 0.0;
        if (sortKey == 1) {
            score = p.heat * 1000.0 + p.rating;                       // 热度优先，评分兜底
        } else if (sortKey == 2) {
            score = p.rating * 1000.0 + std::log10(p.heat + 1.0) * 20.0;  // 评分优先，热度兜底
        } else {
            const double base = p.rating * 100.0 + std::log10(p.heat + 1.0) * 20.0;
            score = base + bonusOf(static_cast<int>(i), terms);       // 综合：评分/热度/名称命中
        }
        items.push_back({static_cast<int>(i), score});
    });

    auto key = [](const Item& it) { return it.score; };
    Vector<Item> top;
    topK(items, k, key, top);
    for (const Item& it : top) out.push_back(it.id);
}

}  // namespace ds
