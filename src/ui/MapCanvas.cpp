#include "ui/MapCanvas.h"

#include <cmath>

#include <QFontMetrics>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QVector>

#include "ui/Theme.h"

namespace ui {
namespace {

QString toQString(const std::string& s) { return QString::fromUtf8(s.c_str()); }

void drawHaloText(QPainter& p, const QPointF& topLeft, const QFont& f, const QString& text,
                  const QColor& color) {
    const QFontMetrics fm(f);
    QPainterPath path;
    path.addText(topLeft + QPointF(0, fm.ascent()), f, text);
    // 先描白边再加填充：drawPath 会先填充后描边，直接一次调用会把字糊掉
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 225), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawPath(path);
}

}  // namespace

MapCanvas::MapCanvas(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setCursor(Qt::OpenHandCursor);
    setMinimumSize(480, 360);

    anim_ = new QVariantAnimation(this);
    anim_->setDuration(170);
    anim_->setEasingCurve(QEasingCurve::OutCubic);
    connect(anim_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        const double t = v.toDouble();
        scale_ = animFromScale_ * std::pow(animToScale_ / animFromScale_, t);
        center_ = animFromCenter_ + (animToCenter_ - animFromCenter_) * t;
        update();
        emit viewChanged();
    });
}

void MapCanvas::setScene(const ds::SceneData* scene) {
    scene_ = scene;
    selectedPoi_ = -1;
    hoverPoi_ = -1;
    routeNodes_.clear();
    routeModes_.clear();
    tourTargets_.clear();
    needFit_ = true;
    userZoomed_ = false;
    update();
}

void MapCanvas::setSelectedPoi(int poiIndex) {
    selectedPoi_ = poiIndex;
    update();
}

void MapCanvas::setHoverPoi(int poiIndex) {
    if (hoverPoi_ == poiIndex) return;
    hoverPoi_ = poiIndex;
    update();
}

void MapCanvas::setRoute(const ds::Vector<int>& nodes) {
    routeNodes_ = nodes;
    routeModes_.clear();
    update();
}

void MapCanvas::setRoute(const ds::Vector<int>& nodes,
                         const ds::Vector<unsigned char>& modeBits) {
    routeNodes_ = nodes;
    routeModes_ = modeBits;
    update();
}

void MapCanvas::setTourTargets(const ds::Vector<int>& poiIndices) {
    tourTargets_ = poiIndices;
    update();
}

void MapCanvas::clearRoute() {
    routeNodes_.clear();
    routeModes_.clear();
    update();
}

void MapCanvas::focusRoute(const ds::Vector<int>& nodes, double bottomReserve) {
    if (!scene_ || nodes.size() < 2) return;
    const ds::Graph& g = scene_->graph;

    double minx = 1e18, maxx = -1e18, miny = 1e18, maxy = -1e18;
    for (int v : nodes) {
        if (v < 0 || v >= g.nodeCount()) continue;
        minx = qMin(minx, static_cast<double>(g.x(v)));
        maxx = qMax(maxx, static_cast<double>(g.x(v)));
        miny = qMin(miny, static_cast<double>(g.y(v)));
        maxy = qMax(maxy, static_cast<double>(g.y(v)));
    }
    if (minx > maxx) return;

    const double bw = qMax(80.0, (maxx - minx) * 1.25);
    const double bh = qMax(80.0, (maxy - miny) * 1.25);
    const double availW = width() - 140.0;
    const double availH = height() - 60.0 - bottomReserve;   // 底部预留卡片
    const double s = qBound(fitScale_ * 0.72, qMin(availW / bw, availH / bh), fitScale_ * 1.9);

    const QPointF rc((minx + maxx) / 2.0, (miny + maxy) / 2.0);
    const QPointF target(width() * 0.55, 60.0 + availH / 2.0);
    const QPointF newCenter = rc - QPointF((target.x() - width() * 0.5) / s,
                                           (target.y() - height() * 0.5) / s);
    userZoomed_ = true;
    animateTo(s, newCenter);
}

// ---------------------------------------------------------------- 视图变换

QPointF MapCanvas::toScreen(float x, float y) const {
    return QPointF(width() * 0.5 + (static_cast<double>(x) - center_.x()) * scale_,
                   height() * 0.5 + (static_cast<double>(y) - center_.y()) * scale_);
}

void MapCanvas::resetView() {
    if (!scene_) return;
    const ds::Graph& g = scene_->graph;

    double minx = 1e18, maxx = -1e18, miny = 1e18, maxy = -1e18;
    if (scene_->meta.hasView) {
        minx = scene_->meta.viewMinX;
        miny = scene_->meta.viewMinY;
        maxx = scene_->meta.viewMaxX;
        maxy = scene_->meta.viewMaxY;
    } else {
        auto take = [&](double x, double y) {
            minx = qMin(minx, x);
            maxx = qMax(maxx, x);
            miny = qMin(miny, y);
            maxy = qMax(maxy, y);
        };
        for (int i = 0; i < g.nodeCount(); ++i) take(g.x(i), g.y(i));
        for (const ds::Poi& p : scene_->pois) take(p.x, p.y);
    }

    const double bw = qMax(60.0, maxx - minx + 80.0);
    const double bh = qMax(60.0, maxy - miny + 80.0);

    fitScale_ = qMin(width() * 0.86 / bw, height() * 0.74 / bh);
    if (fitScale_ <= 0) fitScale_ = 1.0;
    scale_ = fitScale_;
    userZoomed_ = false;

    const QPointF wc((minx + maxx) / 2.0, (miny + maxy) / 2.0);
    const QPointF target(width() * 0.53, height() * 0.47);
    center_ = wc - QPointF((target.x() - width() * 0.5) / scale_,
                           (target.y() - height() * 0.5) / scale_);
    needFit_ = false;
    update();
    emit viewChanged();
}

void MapCanvas::zoomAt(const QPointF& anchor, double targetScale) {
    if (!scene_) return;
    const double lo = fitScale_ * 0.7, hi = fitScale_ * 9.0;
    targetScale = qBound(lo, targetScale, hi);
    const QPointF world(center_.x() + (anchor.x() - width() * 0.5) / scale_,
                        center_.y() + (anchor.y() - height() * 0.5) / scale_);
    scale_ = targetScale;
    center_ = world - QPointF((anchor.x() - width() * 0.5) / scale_,
                              (anchor.y() - height() * 0.5) / scale_);
    userZoomed_ = true;
    update();
    emit viewChanged();
}

void MapCanvas::animateTo(double targetScale, const QPointF& targetCenter) {
    targetScale = qBound(fitScale_ * 0.7, targetScale, fitScale_ * 9.0);
    animFromScale_ = scale_;
    animToScale_ = targetScale;
    animFromCenter_ = center_;
    animToCenter_ = targetCenter;
    anim_->stop();
    anim_->setStartValue(0.0);
    anim_->setEndValue(1.0);
    anim_->start();
}

void MapCanvas::zoomBy(double factor) {
    if (!scene_) return;
    userZoomed_ = true;
    animateTo(scale_ * factor, center_);
}

void MapCanvas::focusPoint(float wx, float wy, double fx, double fy) {
    if (!scene_) return;
    userZoomed_ = true;
    const QPointF target(wx - (width() * fx - width() * 0.5) / scale_,
                         wy - (height() * fy - height() * 0.5) / scale_);
    animateTo(scale_, target);
}

// ---------------------------------------------------------------- 命中测试

bool MapCanvas::matchesFilter(const ds::Poi& p) const {
    return filterCat_ == 0 || p.cat == filterCat_;
}

// 设施点的显示策略：默认视野保持干净，缩放 / 过滤 / 悬停 / 选中时才出现
bool MapCanvas::facilityVisible(int poiIndex) const {
    if (!showFacilities_) return false;
    const ds::Poi& p = scene_->pois[static_cast<std::size_t>(poiIndex)];
    if (!matchesFilter(p)) return false;
    // 大地图的 POI 就是 210 个景点入口：它们是这张图的“主内容”，默认视野必须可见。
    if (scene_->meta.type == "大地图") return true;
    if (filterCat_ != 0) return true;
    if (poiIndex == hoverPoi_ || poiIndex == selectedPoi_) return true;
    return scale_ > fitScale_ * 1.15;
}

QPolygonF MapCanvas::footprintPoly(const ds::Poi& poi) const {
    QPolygonF poly;
    poly.reserve(static_cast<int>(poi.footprint.size()));
    for (const ds::Pt& pt : poi.footprint) poly << toScreen(pt.x, pt.y);
    return poly;
}

int MapCanvas::hitTest(const QPointF& pos) const {
    if (!scene_) return -1;

    // 点状设施优先
    int best = -1;
    double bestD = 1e18;
    for (std::size_t i = 0; i < scene_->pois.size(); ++i) {
        const ds::Poi& p = scene_->pois[i];
        if (p.w > 0.f || !p.footprint.empty()) continue;
        const QPointF s = toScreen(p.x, p.y);
        const double d = QLineF(s, pos).length();
        if (d <= 13.0 && d < bestD) {
            bestD = d;
            best = static_cast<int>(i);
        }
    }
    if (best >= 0) return best;

    // 再测建筑：有真实轮廓用点在多边形内，否则退回矩形包围盒
    for (std::size_t i = 0; i < scene_->pois.size(); ++i) {
        const ds::Poi& p = scene_->pois[i];
        if (p.footprint.size() >= 3) {
            const QPolygonF poly = footprintPoly(p);
            if (poly.boundingRect().contains(pos) && poly.containsPoint(pos, Qt::OddEvenFill)) {
                return static_cast<int>(i);
            }
        } else if (p.w > 0.f) {
            const QPointF s = toScreen(p.x, p.y);
            const double hw = p.w * 0.5 * scale_, hh = p.h * 0.5 * scale_;
            if (pos.x() >= s.x() - hw && pos.x() <= s.x() + hw && pos.y() >= s.y() - hh &&
                pos.y() <= s.y() + hh) {
                return static_cast<int>(i);
            }
        }
    }
    return -1;
}

// ---------------------------------------------------------------- 事件

void MapCanvas::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    if (scene_ && (!userZoomed_ || needFit_)) resetView();
}

void MapCanvas::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton) {
        dragging_ = true;
        pressMoved_ = false;
        pressPos_ = e->position();
        lastPos_ = e->position();
        setCursor(Qt::ClosedHandCursor);
    }
    QWidget::mousePressEvent(e);
}

void MapCanvas::mouseMoveEvent(QMouseEvent* e) {
    if (dragging_) {
        const QPointF pos = e->position();
        if (QLineF(pressPos_, pos).length() > 4.0) pressMoved_ = true;
        if (pressMoved_) {
            const QPointF d = pos - lastPos_;
            center_ -= QPointF(d.x() / scale_, d.y() / scale_);
            lastPos_ = pos;
            userZoomed_ = true;
            update();
            emit viewChanged();
        }
    } else {
        const int h = hitTest(e->position());
        setHoverPoi(h);
        setCursor(h >= 0 ? Qt::PointingHandCursor : Qt::OpenHandCursor);
    }
    QWidget::mouseMoveEvent(e);
}

void MapCanvas::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        setCursor(Qt::OpenHandCursor);
        if (!pressMoved_) {
            const int h = hitTest(e->position());
            if (h >= 0) emit poiClicked(h);
            else emit mapClicked();
        }
    }
    QWidget::mouseReleaseEvent(e);
}

void MapCanvas::leaveEvent(QEvent* e) {
    setHoverPoi(-1);
    QWidget::leaveEvent(e);
}

void MapCanvas::wheelEvent(QWheelEvent* e) {
    if (!scene_) return;
    const double factor = std::pow(1.0016, e->angleDelta().y());
    zoomAt(e->position(), scale_ * factor);
    e->accept();
}

// ---------------------------------------------------------------- 绘制

QColor MapCanvas::catColor(int cat) {
    return theme::catColor(cat);
}

void MapCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.fillRect(rect(), theme::canvas());

    if (!scene_) return;
    if (needFit_ && width() > 0) resetView();

    drawAreas(p);
    if (showRoads_) drawRoads(p);
    drawBuildings(p);
    drawRoute(p);
    drawMarkers(p);
    drawTourTargets(p);
    drawMe(p);
    if (showLabels_) drawLabels(p);
    drawSelection(p);
    drawScale(p);
    drawAttribution(p);
}

void MapCanvas::drawAreas(QPainter& p) const {
    // 按层序画：园区/绿地 → 广场/运动场 → 水面 → 普通楼宇，避免楼宇被绿地盖住
    static const int kOrder[] = {5, 1, 6, 3, 2, 4};
    for (int pass = 0; pass < 6; ++pass) {
        const int want = kOrder[pass];
        for (const ds::Area& a : scene_->areas) {
            if (a.kind != want) continue;
            QPolygonF poly;
            poly.reserve(static_cast<int>(a.pts.size()));
            for (const ds::Pt& pt : a.pts) poly << toScreen(pt.x, pt.y);
            if (!poly.boundingRect().intersects(QRectF(rect()).adjusted(-40, -40, 40, 40))) continue;

            QColor fill, stroke;
            switch (a.kind) {
                case 1: fill = QColor(0xDD, 0xEE, 0xDA); stroke = QColor(0xCB, 0xE3, 0xC7); break;
                case 2: fill = QColor(0xCE, 0xE3, 0xF8); stroke = QColor(0xBB, 0xD7, 0xF2); break;
                case 3: fill = QColor(0xDC, 0xE7, 0xF8); stroke = QColor(0xC8, 0xD8, 0xEF); break;
                case 5: fill = QColor(0xF2, 0xF1, 0xEC); stroke = QColor(0xE8, 0xE6, 0xDF); break;
                case 6: fill = QColor(0xEF, 0xEB, 0xE3); stroke = QColor(0xE3, 0xDD, 0xD2); break;
                default: fill = QColor(0xED, 0xF0, 0xF6); stroke = QColor(0xE3, 0xE8, 0xF1); break;
            }
            p.setPen(QPen(stroke, 1.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(fill);
            p.drawPolygon(poly);
        }
    }
}

void MapCanvas::drawRoads(QPainter& p) const {
    const ds::Graph& g = scene_->graph;
    p.setBrush(Qt::NoBrush);

    const QRectF view = QRectF(rect()).adjusted(-60, -60, 60, 60);

    // 先画描边，再画路面，避免交叉处出现“串色”
    for (int pass = 0; pass < 2; ++pass) {
        for (int u = 0; u < g.nodeCount(); ++u) {
            const QPointF a = toScreen(g.x(u), g.y(u));
            for (int e = g.head(u); e != -1; e = g.nextEdge(e)) {
                const ds::Edge& ed = g.edge(e);
                const QPointF b = toScreen(g.x(ed.to), g.y(ed.to));
                if (!view.contains(a) && !view.contains(b)) continue;
                if (QLineF(a, b).length() < 1.0) continue;

                double worldW = 5.5;
                if (ed.roadType == 1) worldW = 11.0;
                else if (ed.roadType == 2) worldW = 3.8;
                const double wpx = qBound(2.4, worldW * scale_, 20.0);

                if (pass == 0) {
                    p.setPen(QPen(QColor(0xDE, 0xE3, 0xEC), wpx + 3.0, Qt::SolidLine, Qt::RoundCap,
                                  Qt::RoundJoin));
                } else {
                    p.setPen(QPen(QColor(0xFF, 0xFF, 0xFF), wpx, Qt::SolidLine, Qt::RoundCap,
                                  Qt::RoundJoin));
                }
                p.drawLine(a, b);
            }
        }
    }
}

void MapCanvas::drawBuildings(QPainter& p) const {
    if (!showBuildings_) return;
    const QRectF view = QRectF(rect()).adjusted(-60, -60, 60, 60);

    for (std::size_t i = 0; i < scene_->pois.size(); ++i) {
        const ds::Poi& poi = scene_->pois[i];
        const bool sel = static_cast<int>(i) == selectedPoi_;
        QRectF box;
        if (poi.footprint.size() >= 3) {
            const QPolygonF poly = footprintPoly(poi);
            box = poly.boundingRect();
            if (!view.intersects(box)) continue;
            // 投影 + 楼体
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x1F, 0x2D, 0x3D, 18));
            p.drawPolygon(poly.translated(0, 2.0));
            p.setPen(QPen(sel ? theme::accent() : QColor(0xD5, 0xDD, 0xEA), sel ? 2.2 : 1.0));
            p.setBrush(QColor(0xE6, 0xEB, 0xF4));
            p.drawPolygon(poly);
        } else if (poi.w > 0.f) {
            const QPointF c = toScreen(poi.x, poi.y);
            const double w = poi.w * scale_, h = poi.h * scale_;
            if (w < 2.0 || h < 2.0) continue;
            const QRectF r(c.x() - w / 2, c.y() - h / 2, w, h);
            box = r;
            if (!view.intersects(r)) continue;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x1F, 0x2D, 0x3D, 18));
            p.drawRoundedRect(r.translated(0, 2.0), 3.0, 3.0);
            p.setPen(QPen(sel ? theme::accent() : QColor(0xD8, 0xDF, 0xEA), sel ? 2.2 : 1.0));
            p.setBrush(QColor(0xE6, 0xEB, 0xF4));
            p.drawRoundedRect(r, 3.0, 3.0);
        }
    }
}

void MapCanvas::drawMarkers(QPainter& p) const {
    p.setRenderHint(QPainter::Antialiasing, true);
    for (std::size_t i = 0; i < scene_->pois.size(); ++i) {
        const ds::Poi& poi = scene_->pois[i];
        if (!matchesFilter(poi)) continue;

        if (poi.w > 0.f) {
            // 建筑：默认只画楼体，不叠圆点；只有在按类别过滤时才给命中建筑加色点
            if (filterCat_ == 0 || !showBuildings_) continue;
            const QPointF c = toScreen(poi.x, poi.y);
            p.setPen(QPen(QColor(255, 255, 255, 235), 2.0));
            p.setBrush(catColor(poi.cat));
            p.drawEllipse(c, 6.5, 6.5);
        } else {
            if (!facilityVisible(static_cast<int>(i))) continue;
            const QPointF c = toScreen(poi.x, poi.y);
            if (!rect().contains(c.toPoint())) continue;
            const double rad = (static_cast<int>(i) == hoverPoi_ ||
                                static_cast<int>(i) == selectedPoi_)
                                   ? 7.5
                                   : 5.2;
            p.setPen(QPen(QColor(255, 255, 255, 240), 1.8));
            p.setBrush(catColor(poi.cat));
            p.drawEllipse(c, rad, rad);
        }
    }
}

void MapCanvas::drawMe(QPainter& p) const {
    const int start = scene_->meta.startNode;
    const ds::Graph& g = scene_->graph;
    if (start < 0 || start >= g.nodeCount()) return;
    const QPointF c = toScreen(g.x(start), g.y(start));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x16, 0x77, 0xFF, 46));
    p.drawEllipse(c, 16.0, 16.0);
    p.setBrush(QColor(Qt::white));
    p.drawEllipse(c, 9.5, 9.5);
    p.setBrush(theme::accent());
    p.drawEllipse(c, 6.5, 6.5);
}

void MapCanvas::drawTourTargets(QPainter& p) const {
    if (!scene_ || tourTargets_.empty()) return;
    for (std::size_t i = 0; i < tourTargets_.size(); ++i) {
        const int idx = tourTargets_[i];
        if (idx < 0 || idx >= static_cast<int>(scene_->pois.size())) continue;
        const ds::Poi& poi = scene_->pois[static_cast<std::size_t>(idx)];
        const QPointF c = toScreen(poi.x, poi.y);
        if (!QRectF(rect()).adjusted(-24, -24, 24, 24).contains(c)) continue;
        const double r = 11.0;
        p.setPen(QPen(QColor(255, 255, 255, 245), 2.6));
        p.setBrush(theme::accent());
        p.drawEllipse(c, r, r);
        QFont f = p.font();
        f.setPixelSize(12);
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), Qt::AlignCenter,
                   QString::number(static_cast<int>(i) + 1));
    }
}

void MapCanvas::drawRoute(QPainter& p) const {
    if (routeNodes_.size() < 2) return;
    const ds::Graph& g = scene_->graph;

    QPainterPath path;
    bool first = true;
    for (int v : routeNodes_) {
        if (v < 0 || v >= g.nodeCount()) continue;
        const QPointF s = toScreen(g.x(v), g.y(v));
        if (first) {
            path.moveTo(s);
            first = false;
        } else {
            path.lineTo(s);
        }
    }
    if (first) return;

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255), 11.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);
    if (routeModes_.size() + 1 == routeNodes_.size()) {
        // 按方式分段着色：步行=蓝、自行车=绿、电瓶车=橙
        for (std::size_t i = 0; i + 1 < routeNodes_.size(); ++i) {
            const int va = routeNodes_[i], vb = routeNodes_[i + 1];
            if (va < 0 || vb < 0 || va >= g.nodeCount() || vb >= g.nodeCount()) continue;
            QColor col = theme::accent();
            if (routeModes_[i] == ds::kBike) col = QColor(0x00, 0xA8, 0x70);
            else if (routeModes_[i] == ds::kShuttle) col = QColor(0xFF, 0x7D, 0x00);
            p.setPen(QPen(col, 6.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(toScreen(g.x(va), g.y(va)), toScreen(g.x(vb), g.y(vb)));
        }
    } else {
        p.setPen(QPen(theme::accent(), 6.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(path);
    }
}

void MapCanvas::drawLabels(QPainter& p) const {
    QVector<QRectF> placed;
    QFont f = font();
    f.setPixelSize(12);

    auto tryPlace = [&](const QPointF& anchor, const QString& text, const QColor& color,
                        bool bold, double dy, bool below) -> bool {
        QFont lf = f;
        lf.setBold(bold);
        const QFontMetrics fm(lf);
        const int w = fm.horizontalAdvance(text);
        const int h = fm.height();
        const QRectF box(anchor.x() - w / 2.0 - 6, anchor.y() + dy - (below ? 0 : h),
                         w + 12.0, h + 2.0);
        for (const QRectF& r : placed) {
            if (r.intersects(box)) return false;
        }
        placed.push_back(box);
        drawHaloText(p, QPointF(anchor.x() - w / 2.0, anchor.y() + dy - (below ? 0 : h)), lf, text,
                     color);
        return true;
    };

    // “默认入口”标注（场景固定起点，不是实时定位）
    const int startNode = scene_->meta.startNode;
    if (startNode >= 0 && startNode < scene_->graph.nodeCount()) {
        const QPointF c = toScreen(scene_->graph.x(startNode), scene_->graph.y(startNode));
        tryPlace(c, QStringLiteral("默认入口"), theme::accent(), true, 22.0, true);
    }

    // 选中的 POI 标注始终优先
    if (selectedPoi_ >= 0 && selectedPoi_ < static_cast<int>(scene_->pois.size())) {
        const ds::Poi& poi = scene_->pois[static_cast<std::size_t>(selectedPoi_)];
        if (poi.w <= 0.f) {
            const QPointF c = toScreen(poi.x, poi.y);
            tryPlace(c, toQString(poi.name), theme::ink(), true, 12.0, true);
        }
    }

    // 建筑名称：只有放得下才画，避免默认视野下满屏文字
    for (const ds::Poi& poi : scene_->pois) {
        if (poi.w <= 0.f && poi.footprint.empty()) continue;
        if (!showBuildings_ || !matchesFilter(poi)) continue;

        QRectF rect;
        if (poi.footprint.size() >= 3) {
            rect = footprintPoly(poi).boundingRect();
        } else {
            const QPointF c = toScreen(poi.x, poi.y);
            rect = QRectF(c.x() - poi.w * scale_ / 2.0, c.y() - poi.h * scale_ / 2.0,
                          poi.w * scale_, poi.h * scale_);
        }
        if (rect.width() < 34.0 || rect.height() < 14.0) continue;

        QFont lf = font();
        lf.setPixelSize(11);
        const QFontMetrics fm(lf);
        const QString name = toQString(poi.name);
        if (fm.horizontalAdvance(name) + 4 > rect.width()) continue;

        bool clash = false;
        for (const QRectF& r : placed) {
            if (r.intersects(rect)) {
                clash = true;
                break;
            }
        }
        if (clash) continue;
        placed.push_back(rect);
        p.setFont(lf);
        p.setPen(QColor(0x44, 0x4F, 0x60));
        p.drawText(rect, Qt::AlignCenter, name);
    }

    // 设施名称：放大后或悬停/选中时才出现
    for (std::size_t i = 0; i < scene_->pois.size(); ++i) {
        const ds::Poi& poi = scene_->pois[i];
        if (poi.w > 0.f) continue;
        if (!facilityVisible(static_cast<int>(i))) continue;
        const bool hot = static_cast<int>(i) == hoverPoi_ || static_cast<int>(i) == selectedPoi_;
        const QPointF c = toScreen(poi.x, poi.y);
        if (!QRectF(rect()).adjusted(-40, -40, 40, 40).contains(c)) continue;
        if (poi.name.empty()) continue;
        tryPlace(c, toQString(poi.name), hot ? theme::ink() : theme::ink2(), hot,
                 static_cast<double>(hot ? 10 : 9), true);
    }
}

void MapCanvas::drawSelection(QPainter& p) const {
    if (selectedPoi_ < 0 || selectedPoi_ >= static_cast<int>(scene_->pois.size())) return;
    const ds::Poi& poi = scene_->pois[static_cast<std::size_t>(selectedPoi_)];
    const QPointF c = toScreen(poi.x, poi.y);
    const double by = c.y() - 8.0;  // 针尖略高于楼体中心，避免压住楼名

    // 水滴形标记
    QPainterPath path;
    path.moveTo(c.x(), by);
    path.cubicTo(c.x() - 10, by - 10, c.x() - 12, by - 14, c.x() - 12, by - 23);
    path.cubicTo(c.x() - 12, by - 32, c.x() - 5, by - 37, c.x(), by - 37);
    path.cubicTo(c.x() + 5, by - 37, c.x() + 12, by - 32, c.x() + 12, by - 23);
    path.cubicTo(c.x() + 12, by - 14, c.x() + 10, by - 10, c.x(), by);
    path.closeSubpath();

    p.setPen(QPen(QColor(255, 255, 255), 2.0));
    p.setBrush(theme::accent());
    p.drawPath(path);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(Qt::white));
    p.drawEllipse(QPointF(c.x(), by - 24.0), 4.4, 4.4);
}

void MapCanvas::drawScale(QPainter& p) const {
    static const double kNice[] = {1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000};
    const double metersPerPx = 1.0 / scale_;
    double best = 100.0;
    double bestPx = 100.0;
    double bestDiff = 1e18;
    for (double m : kNice) {
        const double px = m * scale_;
        const double diff = std::fabs(px - 92.0);
        if (diff < bestDiff) {
            bestDiff = diff;
            best = m;
            bestPx = px;
        }
    }

    const double x = 26.0, y = height() - 38.0;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 205));
    p.drawRoundedRect(QRectF(x - 10, y - 28, bestPx + 20, 36), 8, 8);

    p.setPen(QPen(QColor(0x4E, 0x59, 0x69), 1.4));
    p.drawLine(QPointF(x, y), QPointF(x + bestPx, y));
    p.drawLine(QPointF(x, y - 4), QPointF(x, y));
    p.drawLine(QPointF(x + bestPx, y - 4), QPointF(x + bestPx, y));

    QFont f = font();
    f.setPixelSize(11);
    QFontMetrics fm(f);
    QString text = best >= 1000 ? QString("%1 公里").arg(best / 1000.0) : QString("%1 米").arg(best);
    p.setFont(f);
    p.setPen(QColor(0x4E, 0x59, 0x69));
    p.drawText(QRectF(x, y - 24, bestPx, 16), Qt::AlignCenter, text);
    (void)metersPerPx;
}

void MapCanvas::drawAttribution(QPainter& p) const {
    QFont f = font();
    f.setPixelSize(11);
    p.setFont(f);
    p.setPen(QColor(0x9A, 0xA3, 0xB2));
    const QString text = QStringLiteral("地图数据 © OpenStreetMap 贡献者 · ODbL");
    QFontMetrics fm(f);
    const int w = fm.horizontalAdvance(text);
    p.drawText(width() - w - 18, height() - 16, text);
}

}  // namespace ui
