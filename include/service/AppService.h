// 应用服务：把算法组装成业务动作（搜索 / 路线 / 周边），供 UI 直接调用
#pragma once

#include <string>

#include "algo/Dijkstra.h"
#include "algo/Tsp.h"
#include "core/HashMap.h"
#include "index/DiaryIndex.h"
#include "index/SceneIndex.h"
#include "service/Diary.h"
#include "store/DataStore.h"

namespace ds {

struct NearbyHit {
    int poi = -1;        // 场景内 POI 下标（pois[i]），不是全局 id
    double dist = 0.0;   // 步行图距离（米）
};

class AppService {
public:
    bool load(const std::string& dir, std::string* err = nullptr);

    int sceneCount() const { return static_cast<int>(store_.scenes().size()); }
    const SceneData& scene(int index) const { return store_.scenes()[index]; }
    const SceneIndex& index(int sceneIndex) const { return indexes_[static_cast<std::size_t>(sceneIndex)]; }
    int userCount() const { return static_cast<int>(store_.users().size()); }
    const User& user(int index) const { return store_.users()[static_cast<std::size_t>(index)]; }

    // 按名称/类别/关键字搜索；cat = 0 表示不限类别；结果按热度与评分打分
    // 走 SceneIndex（哈希 + Trie + bigram 倒排 + 类别位图），不扫描全表
    void search(int sceneIndex, const std::string& query, int cat, int k, Vector<int>& outPoiIds) const;

    // sortKey：0 综合（评分/热度/名称命中）；1 热度优先；2 评分优先
    void searchSort(int sceneIndex, const std::string& query, int cat, int sortKey, int k,
                    Vector<int>& outPoiIds) const;

    // 周边设施：截断 Dijkstra（半径 radius 米），按图距离排序取前 k 个
    // cat = 0：不限类别，但只列服务设施（排除 1 景点 / 2 教学楼 / 3 办公楼 / 4 宿舍楼）
    // cat != 0：只返回该类别（允许显式查询 1–4 类建筑）
    void nearby(int sceneIndex, int centerNode, double radius, int k, Vector<NearbyHit>& out) const;
    void nearby(int sceneIndex, int centerNode, double radius, int k, int cat,
                Vector<NearbyHit>& out) const;

    // F1 推荐 top-K：用户来自 users.csv，候选 = 兴趣 ∩ 类别，按 评分 + log(热度) 打分
    void recommend(int sceneIndex, int userIndex, int k, Vector<int>& outPoiIds) const;
    // 直接按兴趣掩码推荐（UI 的兴趣勾选 / 后续登录用户均可走这里）；mask=0 表示不限兴趣
    void recommendByMask(int sceneIndex, int interestMask, int catFilter, int k,
                         Vector<int>& outPoiIds) const;

    // F2 动态热度（仅内存修改；重启恢复）。版本号自增，使推荐缓存在下次调用时惰性重算。
    void bumpHeat(int sceneIndex, int poiIndex, double delta);

    // ---- F10–F14 旅游日记 ----
    int diaryCount() const { return static_cast<int>(diaries_.size()); }
    // 按日记 id 取记录；不存在返回 nullptr
    const Diary* diaryById(int diaryId) const;
    // 当前用户是否可编辑/删除：本人或 admin
    bool canModifyDiary(int actorUserIndex, int diaryId) const;
    // F10 名称精确查找：按完整标题查，返回最新一条的 id
    bool findDiaryByName(const std::string& title, int& outId) const;
    // F11 全文检索：标题 + 正文，大小写不敏感；结果按热度降序取前 k
    void searchDiaries(const std::string& q, int k, Vector<int>& outIds) const;
    // F12 排序：sortKey 0 目的地 / 1 热度 / 2 评分；k<=0 表示全部
    void listDiaries(int sortKey, int k, Vector<int>& outIds) const;
    void listUserDiaries(int userId, int sortKey, int k, Vector<int>& outIds) const;
    // F14 日记推荐：userIndex 为 users 下标（-1 表示未登录，按热度/评分）；兴趣 ∩ tags + 评分/热度打分
    void recommendDiaries(int userIndex, int k, Vector<int>& outIds) const;
    // 写入/修改/删除（修改和删除会校验本人或 admin）；成功返回 id / true
    int addDiary(int userId, const Diary& d, std::string* err = nullptr);
    bool updateDiary(int actorUserIndex, int diaryId, const Diary& d, std::string* err = nullptr);
    bool deleteDiary(int actorUserIndex, int diaryId, std::string* err = nullptr);
    // 浏览（heat+1）与评分（1..5，更新平均分）；会写回 diaries.csv
    void viewDiary(int diaryId);
    bool rateDiary(int diaryId, int score, std::string* err = nullptr);
    // F13 压缩存档：为所有日记补 comp（Huffman + Base64）并写回；decompress 校验还原
    bool compressAllDiaries(std::string* err = nullptr);
    bool decompressDiary(int diaryId, std::string& outText, std::string* err = nullptr) const;
    // 把外部图片/视频复制到 data/media/，返回相对路径（media/xxx），供日记 media 字段使用
    std::string importMedia(const std::string& srcPath, std::string* err = nullptr);

    // F15 登录 / 注册：users.csv 保存 salt + sha256(salt + password)
    static constexpr int kMaxLoginAttempts = 5;
    static constexpr int kLoginLockSeconds = 30;
    // 成功返回 users 下标；失败返回 -1，err 给出中文原因；连续失败 5 次锁 30 秒
    int login(const std::string& name, const std::string& password, std::string* err = nullptr);
    // 新账号追加写入 data/users.csv 并加入内存；成功返回新用户下标
    int registerUser(const std::string& name, const std::string& password, int interests,
                     std::string* err = nullptr);

    // mode: 0 步行 / 1 自行车 / 2 电瓶车
    RouteResult route(int sceneIndex, int fromNode, int toNode, int mode, bool byTime = true) const;

    // F6/F7：时变最短时间；mode = 0 步行 / 1 自行车 / 2 电瓶车 / 3 混合（可换乘）
    // departSlice：出发时间片 0..95（每片 15 分钟）；混合方式按站点约束与换乘耗时计算
    RouteResult routeTime(int sceneIndex, int fromNode, int toNode, int mode, int departSlice) const;

    // F8 多点闭环：targets 为场景内 POI 下标（至少 1 个、最多 18 个、不可重复）；
    // 从 fromNode 出发访问全部目标并回到 fromNode。直接以各段 routeTime 的时间为矩阵求 TSP。
    // algorithm：0 自动 / 1 全排列 / 2 Held-Karp / 3 分支限界 / 4 最近邻+2-opt；
    // 返回 order（按访问顺序的 POI 下标）、完整 nodes/segments、总里程/时间、gap 等。
    TourResult tour(int sceneIndex, int fromNode, const Vector<int>& targets, int mode,
                    int departSlice, int algorithm = kTourAuto) const;

    static const char* catName(int cat);
    static const char* modeName(int mode);
    // 按类别名查类别号（完全匹配或前缀匹配，如 “洗手间”“咖啡”）；找不到返回 0
    static int categoryForName(const std::string& name);
    const std::string& dataDir() const { return dataDir_; }
    int sceneIndexById(int sceneId) const;  // 找不到返回 -1
    int userIndexById(int userId) const;    // 找不到返回 -1
    std::string userNameById(int userId) const;

private:
    void buildIndexes();
    void buildWorldScene();
    void buildUserIndex();
    bool appendUserRow(const User& u, std::string* err) const;
    void loadDiaries();
    bool writeDiaries(std::string* err = nullptr) const;
    Diary* diaryPtr(int diaryId);
    int diaryIndexById(int diaryId) const;
    void rebuildDiaryIndex();
    void sortDiaryIds(Vector<int>& ids, int sortKey) const;

    struct RecommendCache {
        bool valid = false;
        int version = -1;
        int mask = -1;
        int cat = -1;
        int k = -1;
        Vector<int> ids;
    };
    struct LoginState {
        int fails = 0;
        long long lockUntilMs = 0;
    };

    DataStore store_;
    Vector<SceneIndex> indexes_;
    mutable Vector<RecommendCache> recommendCache_;
    mutable Vector<int> heatVersion_;
    std::string dataDir_;
    StrMap<int> userIndex_;
    StrMap<LoginState> loginStates_;
    Vector<Diary> diaries_;
    DiaryIndex diaryIndex_;
    int nextDiaryId_ = 1;
};

}  // namespace ds
