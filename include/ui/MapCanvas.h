// 地图画布：自绘道路、楼宇、POI、路线与标注；支持拖拽/滚轮/点击
#pragma once

#include <QPointF>
#include <QPolygonF>
#include <QWidget>

#include "core/Vector.h"
#include "store/DataStore.h"

class QVariantAnimation;

namespace ui {

class MapCanvas : public QWidget {
    Q_OBJECT
public:
    explicit MapCanvas(QWidget* parent = nullptr);

    void setScene(const ds::SceneData* scene);
    void setSelectedPoi(int poiIndex);
    void setHoverPoi(int poiIndex);
    void setRoute(const ds::Vector<int>& nodes);
    // F7：按方式分段着色；modes 与 nodes 的相邻段一一对应（nodes.size()-1 段）
    void setRoute(const ds::Vector<int>& nodes, const ds::Vector<unsigned char>& modeBits);
    // F8：多点闭环选中的目标（按访问顺序编号显示；空表示清除）
    void setTourTargets(const ds::Vector<int>& poiIndices);
    void clearRoute();
    void focusRoute(const ds::Vector<int>& nodes, double bottomReserve = 250.0);  // 避开底部卡片

    void setCategoryFilter(int cat) { filterCat_ = cat; update(); }
    void setShowBuildings(bool on) { showBuildings_ = on; update(); }
    void setShowFacilities(bool on) { showFacilities_ = on; update(); }
    void setShowLabels(bool on) { showLabels_ = on; update(); }
    void setShowRoads(bool on) { showRoads_ = on; update(); }

    void resetView();
    void zoomBy(double factor);
    double scale() const { return scale_; }
    double fitScale() const { return fitScale_; }

    // 把某个世界坐标平移到视口的指定比例位置（用于避让卡片）
    QPointF screenPos(float wx, float wy) const { return toScreen(wx, wy); }
    void focusPoint(float wx, float wy, double fx, double fy);

signals:
    void poiClicked(int poiIndex);
    void mapClicked();
    void viewChanged();

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    QPointF toScreen(float x, float y) const;
    int hitTest(const QPointF& pos) const;
    bool matchesFilter(const ds::Poi& p) const;
    bool facilityVisible(int poiIndex) const;
    QPolygonF footprintPoly(const ds::Poi& poi) const;
    void zoomAt(const QPointF& anchor, double targetScale);
    void animateTo(double targetScale, const QPointF& targetCenter);

    void drawAreas(QPainter& p) const;
    void drawRoads(QPainter& p) const;
    void drawBuildings(QPainter& p) const;
    void drawRoute(QPainter& p) const;
    void drawMarkers(QPainter& p) const;
    void drawTourTargets(QPainter& p) const;
    void drawMe(QPainter& p) const;
    void drawLabels(QPainter& p) const;
    void drawSelection(QPainter& p) const;
    void drawScale(QPainter& p) const;
    void drawAttribution(QPainter& p) const;

    static QColor catColor(int cat);

    const ds::SceneData* scene_ = nullptr;
    ds::Vector<int> routeNodes_;
    ds::Vector<unsigned char> routeModes_;
    ds::Vector<int> tourTargets_;

    double scale_ = 1.0;
    double fitScale_ = 1.0;
    QPointF center_{0, 0};
    bool needFit_ = true;
    bool userZoomed_ = false;

    int selectedPoi_ = -1;
    int hoverPoi_ = -1;
    int filterCat_ = 0;

    bool showBuildings_ = true;
    bool showFacilities_ = true;
    bool showLabels_ = true;
    bool showRoads_ = true;

    bool dragging_ = false;
    bool pressMoved_ = false;
    QPointF pressPos_;
    QPointF lastPos_;

    QVariantAnimation* anim_ = nullptr;
    double animFromScale_ = 1.0, animToScale_ = 1.0;
    QPointF animFromCenter_, animToCenter_;
};

}  // namespace ui
