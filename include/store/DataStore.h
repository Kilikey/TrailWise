// 数据装载：解析 data/ 下的 CSV，装配为 SceneData（场景 + 图 + POI + 面域）
#pragma once

#include <string>

#include "core/Congestion.h"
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
    RoadTimeProfile congestion;  // F6 时变拥挤度：roadType × 96 时间片
};

// 用户（data/users.csv）：口令只存 salt + 散列；interests 为 8 位兴趣掩码
struct User {
    int id = 0;
    std::string name;
    std::string salt;
    std::string hash;
    int interests = 0;
    std::string role;
};

// POI 类别名：1 景点 / 2 教学楼 / … / 22 邮局；未知返回“其他”
const char* categoryName(int cat);

// 8 个兴趣位（Poi.tags / User.interests 共用）：
// 0 历史人文 / 1 自然风光 / 2 美食 / 3 购物 /
// 4 休闲娱乐 / 5 运动健身 / 6 校园学习 / 7 摄影打卡
constexpr int kInterestCount = 8;
const char* interestName(int bit);
// 单个兴趣名（也兼容类别名，如“食堂”“咖啡”）→ 掩码；未知返回 0
int interestMaskFromName(const std::string& name);
// 分号分隔的兴趣/类别文本 → 掩码（users.csv 的 interests 列）
int interestMaskFromText(const std::string& text);

class DataStore {
public:
    // dir 为数据目录；失败时 err 返回原因
    bool load(const std::string& dir, std::string* err = nullptr);

    Vector<SceneData>& scenes() { return scenes_; }
    const Vector<SceneData>& scenes() const { return scenes_; }
    Vector<User>& users() { return users_; }
    const Vector<User>& users() const { return users_; }

private:
    int indexOfScene(int sceneId) const;
    void loadUsers(const std::string& dir);

    Vector<SceneData> scenes_;
    Vector<User> users_;
};

}  // namespace ds
