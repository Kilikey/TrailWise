// 应用服务：把算法组装成业务动作（搜索 / 路线 / 周边），供 UI 直接调用
#pragma once

#include <string>

#include "algo/Dijkstra.h"
#include "index/SceneIndex.h"
#include "store/DataStore.h"

namespace ds {

struct NearbyHit {
    int poi = -1;
    double dist = 0.0;
};

class AppService {
public:
    bool load(const std::string& dir, std::string* err = nullptr);

    int sceneCount() const { return static_cast<int>(store_.scenes().size()); }
    const SceneData& scene(int index) const { return store_.scenes()[index]; }
    const SceneIndex& index(int sceneIndex) const { return indexes_[static_cast<std::size_t>(sceneIndex)]; }

    // 按名称/类别/关键字搜索；cat = 0 表示不限类别；结果按热度与评分打分
    // 走 SceneIndex（哈希 + Trie + bigram 倒排 + 类别位图），不扫描全表
    void search(int sceneIndex, const std::string& query, int cat, int k, Vector<int>& outPoiIds) const;

    // 周边设施：截断 Dijkstra（半径 radius 米），按图距离排序取前 k 个
    void nearby(int sceneIndex, int centerNode, double radius, int k, Vector<NearbyHit>& out) const;

    // mode: 0 步行 / 1 自行车 / 2 电瓶车
    RouteResult route(int sceneIndex, int fromNode, int toNode, int mode, bool byTime = true) const;

    static const char* catName(int cat);
    static const char* modeName(int mode);

private:
    void buildIndexes();

    DataStore store_;
    Vector<SceneIndex> indexes_;
};

}  // namespace ds
