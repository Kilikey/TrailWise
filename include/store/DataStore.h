// 数据装载：解析 data/ 下的 CSV，装配为 SceneData（场景 + 图 + POI + 面域）
#pragma once

#include <string>

#include "core/Graph.h"
#include "core/Vector.h"

namespace ds {

struct SceneMeta {
    int id = 0;
    std::string name;
    std::string type;   // 校园 / 景区
    int startNode = -1; // “我的位置”所在顶点
    double heat = 0.0;
    double rating = 0.0;
    // 初始视野（本地坐标 bbox）；没有时用全部节点/POI 的范围
    float viewMinX = 0.f, viewMinY = 0.f, viewMaxX = 0.f, viewMaxY = 0.f;
    bool hasView = false;
};

struct Pt {
    float x = 0.f, y = 0.f;
};

struct Poi {
    int id = 0;
    int sceneId = 0;
    int cat = 0;        // 1 景点 2 教学楼 ... 见 AppService::catName
    int nodeId = -1;    // 最近的道路顶点
    std::string name;
    float x = 0.f, y = 0.f;
    float w = 0.f, h = 0.f;   // 建筑占地包围盒（0 表示点状设施）
    Vector<Pt> footprint;     // 真实建筑轮廓（来自 OSM，可能为空）
    double heat = 0.0;
    double rating = 0.0;
    int tags = 0;
};

struct Area {
    int kind = 0;   // 1 绿地 2 水面 3 运动场 4 普通楼宇 5 校园/园区 6 步行广场
    Vector<Pt> pts;
};

struct SceneData {
    SceneMeta meta;
    Graph graph;
    Vector<Poi> pois;
    Vector<Area> areas;
};

// POI 类别名：1 景点 / 2 教学楼 / … / 22 邮局；未知返回“其他”
const char* categoryName(int cat);

class DataStore {
public:
    // dir 为数据目录；失败时 err 返回原因
    bool load(const std::string& dir, std::string* err = nullptr);

    Vector<SceneData>& scenes() { return scenes_; }
    const Vector<SceneData>& scenes() const { return scenes_; }

private:
    int indexOfScene(int sceneId) const;

    Vector<SceneData> scenes_;
};

}  // namespace ds
