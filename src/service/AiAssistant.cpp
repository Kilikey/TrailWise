#include "service/AiAssistant.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "service/AppService.h"

namespace ds {
namespace {

bool contains(const std::string& text, const std::string& part) {
    return !part.empty() && text.find(part) != std::string::npos;
}

bool containsAny(const std::string& text, const std::vector<std::string>& parts) {
    for (const std::string& part : parts) {
        if (contains(text, part)) return true;
    }
    return false;
}

void replaceAll(std::string& text, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    std::size_t pos = 0;
    while ((pos = text.find(from, pos)) != std::string::npos) {
        text.replace(pos, from.size(), to);
        pos += to.size();
    }
}

// 统一全角标点，便于中文 / ASCII 混输（不改变汉字本身）。
std::string normalize(std::string text) {
    static const std::pair<const char*, const char*> kPunct[] = {
        {"（", "("}, {"）", ")"}, {"：", ":"}, {"，", ","}, {"。", "."}, {"！", "!"},
        {"？", "?"}, {"；", ";"}, {"、", ","}, {"　", " "}, {"～", "~"}, {"—", "-"},
    };
    for (const auto& p : kPunct) replaceAll(text, p.first, p.second);
    return text;
}

// 匹配名称时忽略空白。
std::string compact(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), ' '), text.end());
    text.erase(std::remove(text.begin(), text.end(), '\t'), text.end());
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    text.erase(std::remove(text.begin(), text.end(), '\n'), text.end());
    return text;
}

std::string cleanText(const std::string& raw) {
    return compact(normalize(raw));
}

void eraseAll(std::string& text, const std::string& part) {
    if (part.empty()) return;
    const std::string spaces(part.size(), ' ');
    replaceAll(text, part, spaces);
}

struct SceneAlias {
    const char* term;
    const char* key;
};

const SceneAlias kSceneAliases[] = {
    {"颐和园", "颐和园"}, {"圆明园", "圆明园"}, {"天坛", "天坛公园"}, {"北海", "北海公园"},
    {"景山", "景山公园"}, {"奥森", "奥林匹克森林公园"}, {"奥体", "奥林匹克森林公园"},
    {"清华", "清华大学"}, {"北大", "北京大学"}, {"人大", "中国人民大学"}, {"北师大", "北京师范大学"},
    {"北邮", "北京邮电大学"}, {"北航", "北京航空航天大学"}, {"北理工", "北京理工大学"},
    {"北科大", "北京科技大学"}, {"北交大", "北京交通大学"}, {"北林", "北京林业大学"},
    {"北中医", "北京中医药大学"}, {"北化", "北京化工大学"}, {"北语", "北京语言大学"},
    {"北外", "北京外国语大学"}, {"中传", "中国传媒大学"}, {"央财", "中央财经大学"},
    {"对外经贸", "对外经济贸易大学"}, {"首医", "首都医科大学"}, {"首师大", "首都师范大学"},
    {"首经贸", "首都经济贸易大学"}, {"北工商", "北京工商大学"}, {"北建大", "北京建筑大学"},
    {"北工大", "北京工业大学"}, {"北服", "北京服装学院"}, {"北印", "北京印刷学院"},
    {"北石化", "北京石油化工学院"}, {"北农", "北京农学院"}, {"北物", "北京物资学院"},
    {"国关", "国际关系学院"}, {"外交", "外交学院"}, {"中戏", "中央戏剧学院"},
    {"北影", "北京电影学院"}, {"中音", "中国音乐学院"}, {"央美", "中央美术学院"},
    {"民大", "中央民族大学"}, {"公安大学", "中国人民公安大学"}, {"国科大", "中国科学院大学"},
    {"社科大", "中国社会科学院大学"}, {"北舞", "北京舞蹈学院"}, {"北电", "北京电影学院"},
};

bool isDigit(char c) { return c >= '0' && c <= '9'; }

int smallInt(const std::string& s, std::size_t from, std::size_t to) {
    int v = 0;
    for (std::size_t i = from; i < to; ++i) v = v * 10 + (s[i] - '0');
    return v;
}

// 关键词前若有否定词（不要骑车 / 不步行 / 别骑），跳过该方式。
bool negatedAt(const std::string& text, std::size_t pos) {
    const std::size_t begin = pos > 12 ? pos - 12 : 0;
    const std::string pre = text.substr(begin, pos - begin);
    return containsAny(pre, {"不要", "不能", "不用", "别", "不", "无法", "不想"});
}

void scanMode(const std::string& text, const std::vector<std::string>& terms, bool& found) {
    for (const std::string& term : terms) {
        std::size_t pos = 0;
        while ((pos = text.find(term, pos)) != std::string::npos) {
            if (!negatedAt(text, pos)) {
                found = true;
                return;
            }
            pos += term.size();
        }
    }
}

int parseMode(const std::string& text) {
    if (containsAny(text, {"混合", "换乘", "公交", "地铁", "大巴", "公交换乘"})) return 3;
    bool walk = false, bike = false, shuttle = false;
    scanMode(text, {"步行", "走路", "徒步", "走过去"}, walk);
    scanMode(text, {"自行车", "骑车", "骑行", "单车"}, bike);
    scanMode(text, {"电瓶车", "观光车", "摆渡车", "电瓶"}, shuttle);
    const int kinds = (walk ? 1 : 0) + (bike ? 1 : 0) + (shuttle ? 1 : 0);
    if (kinds > 1) return 3;
    if (shuttle) return 2;
    if (bike) return 1;
    return 0;  // 默认步行
}

// 解析 "HH:MM"（规范化后为半角冒号）；失败返回 false。
bool parseColonTime(const std::string& text, int& hour, int& minute) {
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != ':') continue;
        std::size_t j = i;
        while (j > 0 && isDigit(text[j - 1])) --j;
        if (j == i || i - j > 2) continue;
        std::size_t k = i + 1;
        while (k < text.size() && isDigit(text[k])) ++k;
        if (k == i + 1 || k - (i + 1) > 2) continue;
        const int h = smallInt(text, j, i);
        const int m = smallInt(text, i + 1, k);
        if (h <= 23 && m <= 59) {
            hour = h;
            minute = m;
            return true;
        }
    }
    return false;
}

// 解析 "10点 / 10点半 / 下午3点20分"。
bool parseDianTime(const std::string& text, int& hour, int& minute) {
    static const char* kDian[] = {"点", "时"};
    for (const char* unit : kDian) {
        const std::string u(unit);
        std::size_t pos = 0;
        while ((pos = text.find(u, pos)) != std::string::npos) {
            std::size_t j = pos;
            while (j > 0 && isDigit(text[j - 1])) --j;
            const std::size_t digits = pos - j;
            if (digits < 1 || digits > 2) {
                pos += u.size();
                continue;
            }
            const int h0 = smallInt(text, j, pos);
            if (h0 > 23) {
                pos += u.size();
                continue;
            }
            int h = h0;
            const std::string before = text.substr(0, j);
            const std::size_t pAfter = before.rfind("下午");
            const std::size_t pEvening = before.rfind("傍晚");
            const std::size_t pNight = before.rfind("晚上");
            const std::size_t pNoon = before.rfind("中午");
            const std::size_t pDawn = before.rfind("凌晨");
            if ((pAfter != std::string::npos || pEvening != std::string::npos ||
                 pNight != std::string::npos) && h < 12) {
                h += 12;
            } else if (pNoon != std::string::npos && h < 11) {
                h += 12;
            } else if (pDawn != std::string::npos && h == 12) {
                h = 0;
            }
            std::size_t k = pos + u.size();
            int m = 0;
            if (text.compare(k, std::string("半").size(), "半") == 0) {
                m = 30;
            } else {
                const std::size_t start = k;
                while (k < text.size() && isDigit(text[k]) && k - start < 2) ++k;
                if (k > start) m = smallInt(text, start, k);
            }
            if (h <= 23 && m <= 59) {
                hour = h;
                minute = m;
                return true;
            }
            pos += u.size();
        }
    }
    return false;
}

int parseDepartSlice(const std::string& text, int defaultSlice) {
    int h = -1, m = -1;
    if (!parseColonTime(text, h, m) && !parseDianTime(text, h, m)) {
        return defaultSlice < 0 ? 32 : defaultSlice % 96;
    }
    return (h * 60 + m) / 15;
}

struct CatTerm {
    const char* term;
    int cat;
};

const CatTerm kCatTerms[] = {
    {"咖啡", 7}, {"咖啡馆", 7}, {"食堂", 5}, {"餐厅", 5}, {"吃饭", 5}, {"美食", 5},
    {"小吃", 5}, {"洗手间", 8}, {"厕所", 8}, {"卫生间", 8}, {"超市", 6}, {"商店", 6},
    {"便利店", 6}, {"图书馆", 9}, {"自习", 9}, {"停车", 13}, {"游客中心", 16},
    {"游客服务", 16}, {"服务台", 16}, {"码头", 18}, {"乘船", 18}, {"银行", 19},
    {"ATM", 19}, {"住宿", 20}, {"酒店", 20}, {"宾馆", 20}, {"加油站", 21},
    {"邮局", 22}, {"邮政", 22}, {"医务", 14}, {"医院", 14}, {"打印", 15},
    {"运动场", 10}, {"操场", 10}, {"运动", 10}, {"校门", 11}, {"大门", 11},
    {"快递", 12}, {"教学楼", 2}, {"教室", 2}, {"办公楼", 3}, {"宿舍", 4},
    {"景点", 1}, {"打卡", 1}, {"参观", 1}, {"必去", 1}, {"精华", 1},
};

int parseCategory(const std::string& text) {
    std::size_t bestPos = std::string::npos;
    int bestCat = 0;
    for (const CatTerm& ct : kCatTerms) {
        const std::string term(ct.term);
        const std::size_t pos = text.find(term);
        if (pos == std::string::npos) continue;
        if (pos < bestPos || (pos == bestPos && term.size() > 3)) {
            bestPos = pos;
            bestCat = ct.cat;
        }
    }
    return bestCat;
}

int parseCount(const std::string& text) {
    struct Cn {
        const char* s;
        int v;
    };
    static const Cn kCn[] = {
        {"一", 1}, {"二", 2}, {"两", 2}, {"三", 3}, {"四", 4}, {"五", 5},
        {"六", 6}, {"七", 7}, {"八", 8},
    };
    static const char* kClass[] = {"个", "处", "站", "景", "座", "项", "家", "所"};
    // 阿拉伯数字：3个 / 4处（“10点”是时间，不是数量；不把“点”当量词）。
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (!isDigit(text[i])) continue;
        std::size_t j = i;
        while (j < text.size() && isDigit(text[j]) && j - i < 2) ++j;
        const int n = smallInt(text, i, j);
        if (n >= 1 && n <= 8) {
            for (const char* cls : kClass) {
                if (text.compare(j, std::string(cls).size(), cls) == 0) return n;
            }
        }
        while (j < text.size() && isDigit(text[j])) ++j;
        i = j > 0 ? j - 1 : i;
    }
    for (const Cn& cn : kCn) {
        const std::string term(cn.s);
        const std::size_t pos = text.find(term);
        if (pos == std::string::npos) continue;
        for (const char* cls : kClass) {
            const std::string suffix = term + cls;
            if (text.find(suffix) != std::string::npos) return cn.v;
        }
    }
    return 0;
}

bool wantsRecommendation(const std::string& text) {
    return containsAny(text, {"推荐", "必去", "精华", "值得", "好玩", "打卡", "安排", "规划",
                              "半日游", "一日游", "行程", "游览", "带我", "带我玩", "逛", "玩"});
}

struct Candidate {
    int poi = -1;
    std::size_t start = 0;
    std::size_t len = 0;
    double score = 0.0;
    std::string name;
};

bool overlaps(std::size_t s1, std::size_t l1, std::size_t s2, std::size_t l2) {
    return s1 < s2 + l2 && s2 < s1 + l1;
}

// 插入排序：按名称长度降序、评分/热度降序、出现位置升序（自研排序，不使用 std::sort）。
void sortCandidates(std::vector<Candidate>& v) {
    for (std::size_t i = 1; i < v.size(); ++i) {
        Candidate key = v[i];
        std::size_t j = i;
        while (j > 0) {
            const Candidate& a = v[j - 1];
            bool less = (key.len > a.len) ||
                        (key.len == a.len && key.score > a.score) ||
                        (key.len == a.len && key.score == a.score && key.start < a.start);
            if (!less) break;
            v[j] = v[j - 1];
            --j;
        }
        v[j] = key;
    }
}

void sortByStart(std::vector<Candidate>& v) {
    for (std::size_t i = 1; i < v.size(); ++i) {
        Candidate key = v[i];
        std::size_t j = i;
        while (j > 0 && key.start < v[j - 1].start) {
            v[j] = v[j - 1];
            --j;
        }
        v[j] = key;
    }
}

std::string timeText(int slice) {
    int mins = ((slice % 96) + 96) % 96 * 15;
    int h = mins / 60;
    int m = mins % 60;
    std::string s = h < 10 ? "0" : "";
    s += std::to_string(h);
    s += ":";
    s += m < 10 ? "0" : "";
    s += std::to_string(m);
    return s;
}

double poiScore(const Poi& p) {
    return p.rating * 100.0 + std::log10(p.heat + 1.0) * 40.0;
}

// 没有点名 POI 时：按类别（默认景点）选评分/热度最高的前 k 个。
Vector<int> pickCandidates(const SceneData& sc, int cat, int k) {
    Vector<int> out;
    if (k <= 0) return out;
    std::vector<char> used(sc.pois.size(), 0);
    for (int n = 0; n < k; ++n) {
        int best = -1;
        double bestScore = -1e100;
        for (std::size_t i = 0; i < sc.pois.size(); ++i) {
            if (used[i]) continue;
            const Poi& p = sc.pois[i];
            if (p.nodeId < 0) continue;
            if (cat != 0 && p.cat != cat) continue;
            const double score = poiScore(p);
            if (score > bestScore) {
                bestScore = score;
                best = static_cast<int>(i);
            }
        }
        if (best < 0) break;
        used[static_cast<std::size_t>(best)] = 1;
        out.push_back(best);
    }
    return out;
}

std::string joinTargetNames(const SceneData& sc, const Vector<int>& ids) {
    std::string out;
    for (int id : ids) {
        if (id < 0 || id >= static_cast<int>(sc.pois.size())) continue;
        if (!out.empty()) out += "、";
        out += sc.pois[static_cast<std::size_t>(id)].name;
    }
    return out;
}

}  // namespace

AssistantPlan planRouteFromSentence(const AppService& svc, int currentSceneIndex,
                                    const std::string& sentence,
                                    int defaultDepartSlice) {
    AssistantPlan plan;
    plan.departSlice = defaultDepartSlice < 0 ? 32 : defaultDepartSlice % 96;
    const std::string text = cleanText(sentence);
    if (text.empty()) {
        plan.error = "请先说一句话，例如：上午10点步行去颐和园佛香阁";
        return plan;
    }

    // ---- 场景：完整名优先，其次常用简称；不写则沿用当前场景。
    int bestScene = -1;
    std::size_t bestLen = 0;
    std::string matchedTerm;
    for (int i = 0; i < svc.sceneCount(); ++i) {
        const std::string n = cleanText(svc.scene(i).meta.name);
        if (n.size() >= 4 && contains(text, n) && n.size() > bestLen) {
            bestScene = i;
            bestLen = n.size();
            matchedTerm = n;
        }
    }
    for (const SceneAlias& a : kSceneAliases) {
        const std::string alias(a.term);
        const std::size_t pos = text.find(alias);
        if (pos == std::string::npos || alias.size() <= bestLen) continue;
        for (int i = 0; i < svc.sceneCount(); ++i) {
            const std::string n = cleanText(svc.scene(i).meta.name);
            if (contains(n, a.key)) {
                bestScene = i;
                bestLen = alias.size();
                matchedTerm = alias;
                break;
            }
        }
    }
    if (bestScene < 0) bestScene = currentSceneIndex;
    if (bestScene < 0 || bestScene >= svc.sceneCount()) {
        plan.error = "没有找到可用的场景，请先打开一个场景。";
        return plan;
    }
    plan.sceneIndex = bestScene;
    plan.sceneName = svc.scene(bestScene).meta.name;
    plan.mode = parseMode(text);
    plan.departSlice = parseDepartSlice(text, defaultDepartSlice);

    const SceneData& sc = svc.scene(bestScene);
    std::string poiText = text;
    if (!matchedTerm.empty()) eraseAll(poiText, matchedTerm);

    // ---- 点名 POI：先做最长名称匹配；同名多个地点只取评分/热度最高的一个。
    std::vector<Candidate> candidates;
    for (std::size_t i = 0; i < sc.pois.size(); ++i) {
        const Poi& p = sc.pois[i];
        const std::string name = cleanText(p.name);
        if (name.size() < 4) continue;  // 至少两个汉字（UTF-8 3 字节/汉字）
        const std::size_t pos = poiText.find(name);
        if (pos == std::string::npos) continue;
        candidates.push_back({static_cast<int>(i), pos, name.size(), poiScore(p), name});
    }
    sortCandidates(candidates);
    std::vector<Candidate> accepted;
    std::vector<std::string> acceptedNames;
    for (const Candidate& c : candidates) {
        if (accepted.size() >= 8) break;
        bool duplicateName = false;
        for (const std::string& n : acceptedNames) {
            if (n == c.name) {
                duplicateName = true;
                break;
            }
        }
        if (duplicateName) continue;
        bool clash = false;
        for (const Candidate& a : accepted) {
            if (overlaps(c.start, c.len, a.start, a.len)) {
                clash = true;
                break;
            }
        }
        if (clash) continue;
        accepted.push_back(c);
        acceptedNames.push_back(c.name);
    }
    sortByStart(accepted);
    if (accepted.size() > 8) accepted.resize(8);

    const int explicitCount = static_cast<int>(accepted.size());
    const int cat = parseCategory(text);
    plan.category = cat;
    if (explicitCount > 0) {
        for (const Candidate& c : accepted) plan.targets.push_back(c.poi);
        plan.tour = explicitCount > 1;
    } else {
        // 没有点名具体 POI：按类别或推荐意图选 top-k。
        int k = 0;
        if (cat == 0) {
            k = parseCount(text);
            if (k <= 0) k = 3;
            plan.recommended = true;
            // 默认推荐景点（cat 1）；若该场景没有景点类别，则退回全体 POI。
            plan.category = 1;
            plan.targets = pickCandidates(sc, 1, k);
            if (plan.targets.empty()) plan.targets = pickCandidates(sc, 0, k);
        } else {
            const int count = parseCount(text);
            k = count > 0 ? count : (wantsRecommendation(text) ? 3 : 1);
            plan.recommended = true;
            plan.targets = pickCandidates(sc, cat, k);
        }
        plan.tour = plan.targets.size() > 1;
    }

    if (plan.targets.empty()) {
        plan.error = "在「" + plan.sceneName + "」没有找到相关地点，请换个说法或点名一个地点。";
        return plan;
    }
    plan.ok = true;
    plan.summary = "在" + plan.sceneName + " · " + AppService::modeName(plan.mode) + " · " +
                   timeText(plan.departSlice) + " 出发";
    if (plan.tour) {
        plan.summary += " · 游览 " + std::to_string(plan.targets.size()) + " 个地点：" +
                        joinTargetNames(sc, plan.targets);
    } else {
        const int id = plan.targets[0];
        plan.summary += " · 前往 " + sc.pois[static_cast<std::size_t>(id)].name;
    }
    if (plan.recommended) plan.summary += "（按评分与热度推荐）";
    return plan;
}

}  // namespace ds
