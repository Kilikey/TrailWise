#include "store/DataStore.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace ds {
namespace {

std::string trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    bool quoted = false;
    for (char c : line) {
        if (c == '"') {
            quoted = !quoted;
        } else if (c == ',' && !quoted) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

int toInt(const std::string& s) { return static_cast<int>(std::strtod(s.c_str(), nullptr)); }
double toDouble(const std::string& s) { return std::strtod(s.c_str(), nullptr); }

bool readLines(const std::string& path, std::vector<std::string>& out) {
    out.clear();
    // 用 u8path：Windows 下 std::ifstream 直接接收 UTF-8 路径会按 ANSI 解释，
    // 中文目录（例如老师要求的“姓名1-姓名2-姓名3”提交包）会打不开数据。
    std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
    if (!in) return false;
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (first) {
            first = false;
            if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);  // 去 BOM
            }
            continue;  // 跳过表头
        }
        if (line.empty() || line == "\r") continue;
        out.push_back(trim(line));
    }
    return true;
}

}  // namespace

int DataStore::indexOfScene(int sceneId) const {
    for (std::size_t i = 0; i < scenes_.size(); ++i) {
        if (scenes_[i].meta.id == sceneId) return static_cast<int>(i);
    }
    return -1;
}

bool DataStore::load(const std::string& dir, std::string* err) {
    scenes_.clear();
    users_.clear();

    std::vector<std::string> lines;
    if (!readLines(dir + "/scenes.csv", lines)) {
        if (err) *err = "无法打开 " + dir + "/scenes.csv";
        return false;
    }
    for (const auto& ln : lines) {
        const auto c = splitCsv(ln);
        if (c.size() < 6) continue;
        SceneData sd;
        sd.meta.id = toInt(c[0]);
        sd.meta.name = c[1];
        sd.meta.type = c[2];
        sd.meta.startNode = toInt(c[3]);
        sd.meta.heat = toDouble(c[4]);
        sd.meta.rating = toDouble(c[5]);
        if (c.size() >= 10) {
            sd.meta.viewMinX = static_cast<float>(toDouble(c[6]));
            sd.meta.viewMinY = static_cast<float>(toDouble(c[7]));
            sd.meta.viewMaxX = static_cast<float>(toDouble(c[8]));
            sd.meta.viewMaxY = static_cast<float>(toDouble(c[9]));
            sd.meta.hasView = sd.meta.viewMaxX > sd.meta.viewMinX && sd.meta.viewMaxY > sd.meta.viewMinY;
        }
        scenes_.push_back(std::move(sd));
    }
    for (SceneData& sd : scenes_) sd.congestion.reset();

    // 顶点（节点 id 是全局唯一的，需转成本场景内的局部下标）
    if (!readLines(dir + "/nodes.csv", lines)) {
        if (err) *err = "无法打开 nodes.csv";
        return false;
    }
    std::vector<int> globalToLocal;
    for (const auto& ln : lines) {
        const auto c = splitCsv(ln);
        if (c.size() < 5) continue;
        const int sid = toInt(c[1]);
        const int si = indexOfScene(sid);
        if (si < 0) continue;
        const int gid = toInt(c[0]);
        if (static_cast<int>(globalToLocal.size()) <= gid) globalToLocal.resize(gid + 1, -1);
        globalToLocal[gid] = scenes_[si].graph.addNode(static_cast<float>(toDouble(c[2])),
                                                      static_cast<float>(toDouble(c[3])),
                                                      static_cast<unsigned char>(toInt(c[4])));
    }

    // startNode 在 CSV 里是全局节点 id，需换算成本场景的局部下标
    for (SceneData& sd : scenes_) {
        const int g = sd.meta.startNode;
        sd.meta.startNode =
            (g >= 0 && g < static_cast<int>(globalToLocal.size())) ? globalToLocal[g] : -1;
        if (sd.meta.startNode >= sd.graph.nodeCount()) sd.meta.startNode = -1;
    }

    if (!readLines(dir + "/edges.csv", lines)) {
        if (err) *err = "无法打开 edges.csv";
        return false;
    }
    for (const auto& ln : lines) {
        const auto c = splitCsv(ln);
        if (c.size() < 8) continue;
        const int si = indexOfScene(toInt(c[0]));
        if (si < 0) continue;
        const int from = toInt(c[1]), to = toInt(c[2]);
        if (from >= static_cast<int>(globalToLocal.size()) || to >= static_cast<int>(globalToLocal.size())) continue;
        const int f = globalToLocal[from], t = globalToLocal[to];
        if (f < 0 || t < 0) continue;
        Edge e;
        e.len = static_cast<float>(toDouble(c[3]));
        e.v0 = static_cast<float>(toDouble(c[4]));
        e.cong = static_cast<float>(toDouble(c[5]));
        e.vehMask = static_cast<unsigned char>(toInt(c[6]));
        e.roadType = static_cast<unsigned char>(toInt(c[7]));
        scenes_[si].graph.addEdge(f, t, e);
    }

    if (!readLines(dir + "/poi.csv", lines)) {
        if (err) *err = "无法打开 poi.csv";
        return false;
    }
    for (const auto& ln : lines) {
        const auto c = splitCsv(ln);
        if (c.size() < 12) continue;
        const int si = indexOfScene(toInt(c[1]));
        if (si < 0) continue;
        Poi p;
        p.id = toInt(c[0]);
        p.sceneId = toInt(c[1]);
        p.name = c[2];
        p.cat = toInt(c[3]);
        p.x = static_cast<float>(toDouble(c[4]));
        p.y = static_cast<float>(toDouble(c[5]));
        p.heat = toDouble(c[6]);
        p.rating = toDouble(c[7]);
        p.tags = toInt(c[8]);
        const int gnode = toInt(c[9]);
        p.nodeId = (gnode >= 0 && gnode < static_cast<int>(globalToLocal.size())) ? globalToLocal[gnode] : -1;
        p.w = static_cast<float>(toDouble(c[10]));
        p.h = static_cast<float>(toDouble(c[11]));
        scenes_[si].pois.push_back(std::move(p));
    }

    // 面域：sceneId, kind, x1, y1, x2, y2, ...
    if (readLines(dir + "/areas.csv", lines)) {
        for (const auto& ln : lines) {
            const auto c = splitCsv(ln);
            if (c.size() < 4) continue;
            const int si = indexOfScene(toInt(c[0]));
            if (si < 0) continue;
            Area a;
            a.kind = toInt(c[1]);
            for (std::size_t i = 2; i + 1 < c.size(); i += 2) {
                Pt pt;
                pt.x = static_cast<float>(toDouble(c[i]));
                pt.y = static_cast<float>(toDouble(c[i + 1]));
                a.pts.push_back(pt);
            }
            if (a.pts.size() >= 3) scenes_[si].areas.push_back(std::move(a));
        }
    }

    if (scenes_.empty()) {
        if (err) *err = "scenes.csv 中没有可用场景";
        return false;
    }

    // 建筑轮廓：poiId, x1, y1, x2, y2, ...
    if (readLines(dir + "/footprints.csv", lines)) {
        for (const auto& ln : lines) {
            const auto c = splitCsv(ln);
            if (c.size() < 7) continue;
            const int pid = toInt(c[0]);
            Poi* target = nullptr;
            for (SceneData& sd : scenes_) {
                for (Poi& p : sd.pois) {
                    if (p.id == pid) {
                        target = &p;
                        break;
                    }
                }
                if (target) break;
            }
            if (!target) continue;
            target->footprint.clear();
            for (std::size_t i = 1; i + 1 < c.size(); i += 2) {
                Pt pt;
                pt.x = static_cast<float>(toDouble(c[i]));
                pt.y = static_cast<float>(toDouble(c[i + 1]));
                target->footprint.push_back(pt);
            }
            if (target->footprint.size() >= 3) {
                float minx = 1e18f, maxx = -1e18f, miny = 1e18f, maxy = -1e18f;
                for (const Pt& pt : target->footprint) {
                    minx = pt.x < minx ? pt.x : minx;
                    maxx = pt.x > maxx ? pt.x : maxx;
                    miny = pt.y < miny ? pt.y : miny;
                    maxy = pt.y > maxy ? pt.y : maxy;
                }
                target->w = maxx - minx;
                target->h = maxy - miny;
            }
        }
    }

    // 时变拥挤度（F6）：sceneId,roadType,slice,factor；缺失时保持全 1.0
    if (readLines(dir + "/congestion.csv", lines)) {
        for (const auto& ln : lines) {
            const auto c = splitCsv(ln);
            if (c.size() < 4) continue;
            const int si = indexOfScene(toInt(c[0]));
            if (si < 0) continue;
            scenes_[static_cast<std::size_t>(si)].congestion.set(
                toInt(c[1]), toInt(c[2]), static_cast<float>(toDouble(c[3])));
        }
    }
    loadUsers(dir);
    return true;
}

void DataStore::loadUsers(const std::string& dir) {
    std::vector<std::string> lines;
    if (!readLines(dir + "/users.csv", lines)) return;
    for (const auto& ln : lines) {
        const auto c = splitCsv(ln);
        if (c.size() < 6) continue;
        User u;
        u.id = toInt(trim(c[0]));
        u.name = trim(c[1]);
        u.salt = trim(c[2]);
        u.hash = trim(c[3]);
        u.interests = interestMaskFromText(c[4]);
        u.role = trim(c[5]);
        if (u.id <= 0 || u.name.empty()) continue;
        users_.push_back(std::move(u));
    }
}

const char* categoryName(int cat) {
    switch (cat) {
        case 1: return "景点";
        case 2: return "教学楼";
        case 3: return "办公楼";
        case 4: return "宿舍楼";
        case 5: return "食堂";
        case 6: return "超市商店";
        case 7: return "咖啡馆";
        case 8: return "洗手间";
        case 9: return "图书馆";
        case 10: return "运动场";
        case 11: return "校门";
        case 12: return "快递点";
        case 13: return "停车点";
        case 14: return "医务室";
        case 15: return "打印店";
        case 16: return "游客服务";
        case 17: return "乘车点";
        case 18: return "码头";
        case 19: return "银行";
        case 20: return "住宿";
        case 21: return "加油站";
        case 22: return "邮局";
        default: return "其他";
    }
}

namespace {

// 类别名作为兴趣时的兼容映射（users.csv 里也可写“食堂”“图书馆”等类别）
int categoryInterestMask(int cat) {
    switch (cat) {
        case 1: return (1 << 0) | (1 << 1) | (1 << 7);  // 景点 → 历史/自然/摄影
        case 2:
        case 9: return (1 << 6);
        case 5:
        case 7: return (1 << 2);
        case 6: return (1 << 3);
        case 10: return (1 << 5);
        case 16:
        case 20: return (1 << 4);
        case 18: return (1 << 4) | (1 << 1);
        case 11: return (1 << 7);
        default: return 0;
    }
}

}  // namespace

const char* interestName(int bit) {
    switch (bit) {
        case 0: return "历史人文";
        case 1: return "自然风光";
        case 2: return "美食";
        case 3: return "购物";
        case 4: return "休闲娱乐";
        case 5: return "运动健身";
        case 6: return "校园学习";
        case 7: return "摄影打卡";
        default: return "未知兴趣";
    }
}

int interestMaskFromName(const std::string& raw) {
    const std::string name = trim(raw);
    if (name.empty()) return 0;
    for (int b = 0; b < kInterestCount; ++b) {
        if (name == interestName(b)) return 1 << b;
    }
    // 兼容类别名（完全匹配或前缀匹配，如“咖啡”→咖啡馆、“图书”→图书馆）
    for (int c = 1; c <= 22; ++c) {
        const std::string cn = categoryName(c);
        if (name == cn || (cn.size() > name.size() && cn.compare(0, name.size(), name) == 0)) {
            const int m = categoryInterestMask(c);
            if (m != 0) return m;
        }
    }
    return 0;
}

int interestMaskFromText(const std::string& text) {
    int mask = 0;
    std::string cur;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        const bool atEnd = i == text.size();
        const char c = atEnd ? ';' : text[i];
        const bool sep = c == ';' || (static_cast<unsigned char>(c) == 0xEF && i + 2 < text.size() &&
                                      static_cast<unsigned char>(text[i + 1]) == 0xBC &&
                                      static_cast<unsigned char>(text[i + 2]) == 0x9B);  // 全角；
        if (sep) {
            mask |= interestMaskFromName(cur);
            cur.clear();
            if (static_cast<unsigned char>(c) == 0xEF) i += 2;
        } else {
            cur.push_back(c);
        }
    }
    return mask;
}

}  // namespace ds
