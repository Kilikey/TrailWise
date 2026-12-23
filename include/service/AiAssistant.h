// 行迹小助手：把一句中文旅行指令解析为场景 + 交通方式 + 出发时段 + 目标 POI。
// 纯本地、确定性解析，不依赖网络；界面只负责把结果交给现有的路线 / TSP 服务。
#pragma once

#include <string>

#include "core/Vector.h"

namespace ds {

class AppService;

struct AssistantPlan {
    bool ok = false;
    int sceneIndex = -1;
    int mode = 0;             // 0 步行 / 1 自行车 / 2 电瓶车 / 3 混合
    int departSlice = 32;     // 0..95，每片 15 分钟；默认 08:00
    bool tour = false;        // 多个目标：走 F8 多点闭环
    bool recommended = false; // 没有点名地点：按评分 + 热度自动推荐
    int category = 0;         // 类别提示（0 = 未指定）
    Vector<int> targets;      // 场景内 POI 下标；tour 时由 TSP 重新排序
    std::string sceneName;
    std::string summary;      // 给界面显示的一句话解析结果
    std::string error;
};

// 解析一句自然语言。sentence 支持：
//   场景名（或常用简称，不写则沿用当前场景）、步行/自行车/电瓶车/混合、
//   “10:00”“下午3点”“中午”等出发时间、多个 POI 名称（自动走多点闭环）、
//   咖啡馆/洗手间/食堂等类别词，以及“推荐/必去/半日游”等推荐意图。
AssistantPlan planRouteFromSentence(const AppService& svc, int currentSceneIndex,
                                    const std::string& sentence,
                                    int defaultDepartSlice = 32);

}  // namespace ds
