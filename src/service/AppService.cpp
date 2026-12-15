#include "service/AppService.h"

#include <cmath>

#include "algo/TopK.h"

namespace ds {

const char* AppService::catName(int cat) { return ds::categoryName(cat); }

const char* AppService::modeName(int mode) {
    switch (mode) {
        case 1: return "自行车";
        case 2: return "电瓶车";
        default: return "步行";
    }
}

namespace {

std::uint8_t maskOfMode(int mode) {
    switch (mode) {
        case 1: return kBike;
        case 2: return kShuttle;
        default: return kWalk;
    }
}

}  // namespace

bool AppService::load(const std::string& dir, std::string* err) {
    const bool ok = store_.load(dir, err);
    if (ok) buildIndexes();
    return ok;
}

void AppService::buildIndexes() {
    indexes_.clear();
    indexes_.reserve(store_.scenes().size());
    for (const SceneData& sc : store_.scenes()) {
        SceneIndex idx;
        idx.build(sc);
        indexes_.push_back(std::move(idx));
    }
}

void AppService::search(int sceneIndex, const std::string& query, int cat, int k,
                        Vector<int>& outPoiIds) const {
    searchSort(sceneIndex, query, cat, 0, k, outPoiIds);
}

void AppService::searchSort(int sceneIndex, const std::string& query, int cat, int sortKey, int k,
                            Vector<int>& outPoiIds) const {
    outPoiIds.clear();
    if (sceneIndex < 0 || sceneIndex >= static_cast<int>(indexes_.size())) return;
    indexes_[static_cast<std::size_t>(sceneIndex)].query(query, cat, k, sortKey, outPoiIds);
}

void AppService::nearby(int sceneIndex, int centerNode, double radius, int k,
                        Vector<NearbyHit>& out) const {
    nearby(sceneIndex, centerNode, radius, k, 0, out);
}

void AppService::nearby(int sceneIndex, int centerNode, double radius, int k, int cat,
                        Vector<NearbyHit>& out) const {
    out.clear();
    if (sceneIndex < 0 || sceneIndex >= sceneCount()) return;
    const SceneData& sc = scene(sceneIndex);

    const NearbyResult nr = ds::nearby(sc.graph, centerNode, radius, kWalk);

    // 顶点 -> 最近距离（只在本次调用内使用）
    Vector<double> nodeDist;
    nodeDist.resize(static_cast<std::size_t>(sc.graph.nodeCount()), 1e18);
    for (std::size_t i = 0; i < nr.nodes.size(); ++i) {
        if (nr.dist[i] < nodeDist[nr.nodes[i]]) nodeDist[nr.nodes[i]] = nr.dist[i];
    }

    Vector<NearbyHit> hits;
    for (std::size_t i = 0; i < sc.pois.size(); ++i) {
        const Poi& p = sc.pois[i];
        if (p.nodeId < 0 || p.nodeId >= sc.graph.nodeCount()) continue;
        if (cat == 0) {
            // 不指定类别时只列服务设施；显式查类别时也允许 1–4 类建筑
            if (p.cat >= 1 && p.cat <= 4) continue;
        } else if (p.cat != cat) {
            continue;
        }
        const double d = nodeDist[p.nodeId];
        if (d < 1e17) hits.push_back({static_cast<int>(i), d});
    }

    auto score = [](const NearbyHit& h) { return -h.dist; };  // 距离越小分越高
    Vector<NearbyHit> picked;
    topK(hits, k, score, picked);
    out = picked;
}

int AppService::categoryForName(const std::string& name) {
    if (name.empty()) return 0;
    for (int c = 1; c <= 22; ++c) {
        if (std::string(categoryName(c)) == name) return c;
    }
    for (int c = 1; c <= 22; ++c) {
        const std::string cn = categoryName(c);
        if (cn.size() >= name.size() && cn.compare(0, name.size(), name) == 0) return c;
    }
    return 0;
}

RouteResult AppService::route(int sceneIndex, int fromNode, int toNode, int mode, bool byTime) const {
    if (sceneIndex < 0 || sceneIndex >= sceneCount()) return RouteResult{};
    const SceneData& sc = scene(sceneIndex);
    return ds::route(sc.graph, fromNode, toNode, maskOfMode(mode), byTime);
}

}  // namespace ds
