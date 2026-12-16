// F10–F14 旅游日记数据模型
#pragma once

#include <string>

namespace ds {

// 字段与 data/diaries.csv 对应；tags / comp 是在计划书字段上追加的可选列：
//   tags：8 位兴趣掩码（与 Poi.tags / User.interests 同一套位定义，用于 F14）
//   comp：文本的 Huffman + Base64 压缩存档（F13；为空时由服务层按需计算）
struct Diary {
    int id = 0;
    int userId = 0;        // 作者 users.csv 的 id
    int sceneId = 0;       // 目的地 scenes.csv 的 id
    std::string title;
    std::string text;
    std::string media;     // 图片/视频相对路径，分号分隔；只存路径
    int heat = 0;          // 浏览量 = 热度
    int scoreSum = 0;
    int scoreCnt = 0;
    long long createdAt = 0;
    int tags = 0;
    std::string comp;

    double avgScore() const {
        return scoreCnt > 0 ? static_cast<double>(scoreSum) / scoreCnt : 0.0;
    }
};

// F12 日记排序键
enum DiarySortKey {
    kDiaryByDestination = 0,  // 目的地（sceneId 升序）
    kDiaryByHeat = 1,         // 热度（浏览量降序）
    kDiaryByScore = 2,        // 评分（平均分降序）
};

}  // namespace ds
