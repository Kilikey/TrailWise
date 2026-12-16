#include "index/DiaryIndex.h"

#include "core/Heap.h"

namespace ds {
namespace {

std::string lowerAscii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

void removeValue(Vector<int>& v, int id) {
    std::size_t w = 0;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (v[i] != id) v[w++] = v[i];
    }
    if (w < v.size()) v.resize(w);
}

// 字节 bigram（大小写归一化后），升序去重
void uniqueBigrams(const std::string& raw, Vector<std::string>& out) {
    out.clear();
    const std::string s = lowerAscii(raw);
    if (s.size() < 2) return;
    out.reserve(s.size() - 1);
    for (std::size_t i = 0; i + 1 < s.size(); ++i) out.push_back(s.substr(i, 2));
    // 用自研二叉堆做升序排序（不调用 std::sort）；堆顶是字典序最小的 bigram。
    {
        auto less = [](const std::string& a, const std::string& b) { return a < b; };
        Heap<std::string, decltype(less)> heap(less);
        for (const std::string& g : out) heap.push(g);
        out.clear();
        out.reserve(heap.size());
        while (!heap.empty()) out.push_back(heap.pop());
    }
    std::size_t w = 0;
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (w == 0 || out[i] != out[w - 1]) out[w++] = out[i];
    }
    if (w < out.size()) out.resize(w);
}

}  // namespace

void DiaryIndex::clear() {
    titles_.clear();
    postings_.clear();
    allIds_.clear();
}

void DiaryIndex::add(int id, const std::string& title, const std::string& text) {
    if (id <= 0) return;
    allIds_.push_back(id);
    titles_[title].push_back(id);
    Vector<std::string> grams;
    const std::string field = title + "\n" + text;
    uniqueBigrams(field, grams);
    for (const std::string& g : grams) postings_[g].push_back(id);
}

void DiaryIndex::remove(int id, const std::string& title, const std::string& text) {
    removeValue(allIds_, id);
    Vector<int>* tv = titles_.find(title);
    if (tv) removeValue(*tv, id);
    Vector<std::string> grams;
    const std::string field = title + "\n" + text;
    uniqueBigrams(field, grams);
    for (const std::string& g : grams) {
        Vector<int>* pv = postings_.find(g);
        if (pv) removeValue(*pv, id);
    }
}

bool DiaryIndex::findByName(const std::string& title, int& outId) const {
    const Vector<int>* tv = titles_.find(title);
    if (!tv || tv->empty()) return false;
    outId = tv->back();
    return true;
}

void DiaryIndex::searchIds(const std::string& query, Vector<int>& outIds) const {
    outIds.clear();
    const std::string q = lowerAscii(query);
    if (q.empty() || q.size() < 2) {
        outIds = allIds_;
        return;
    }
    Vector<std::string> grams;
    uniqueBigrams(q, grams);
    if (grams.empty()) {
        outIds = allIds_;
        return;
    }
    const Vector<int>* first = postings_.find(grams[0]);
    if (!first || first->empty()) return;
    for (int id : *first) {
        bool ok = true;
        for (std::size_t gi = 1; gi < grams.size() && ok; ++gi) {
            const Vector<int>* pv = postings_.find(grams[gi]);
            if (!pv || pv->empty()) {
                ok = false;
                break;
            }
            bool found = false;
            for (int x : *pv) {
                if (x == id) {
                    found = true;
                    break;
                }
            }
            if (!found) ok = false;
        }
        if (ok) outIds.push_back(id);
    }
}

}  // namespace ds
