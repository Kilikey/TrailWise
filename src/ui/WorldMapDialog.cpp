#include "ui/WorldMapDialog.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <utility>

#include <QColor>
#include <QComboBox>
#include <QCompleter>
#include <QFile>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QStringList>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidget>

namespace ui {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kLogicalImg = 1024.0;

QStringList parseCsvLine(const QString& line) {
    QStringList out;
    QString cur;
    bool quote = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (quote) {
            if (c == '"') {
                if (i + 1 < line.size() && line.at(i + 1) == '"') { cur += '"'; ++i; }
                else quote = false;
            } else {
                cur += c;
            }
        } else if (c == '"') {
            quote = true;
        } else if (c == ',') {
            out << cur; cur.clear();
        } else if (c != '\r' && c != '\n') {
            cur += c;
        }
    }
    out << cur;
    return out;
}

QString fmtDistance(double meters) {
    if (meters >= 1000.0) return QStringLiteral("%1 km").arg(meters / 1000.0, 0, 'f', 1);
    return QStringLiteral("%1 m").arg(qRound(meters));
}

QString fmtDuration(double seconds) {
    const int mins = qRound(seconds / 60.0);
    if (mins < 60) return QStringLiteral("%1 分钟").arg(mins);
    return QStringLiteral("%1 小时 %2 分钟").arg(mins / 60).arg(mins % 60);
}

QString modeLabel(const QString& m) {
    if (m == QStringLiteral("walk") || m == QStringLiteral("walking")) return QStringLiteral("步行");
    if (m == QStringLiteral("drive") || m == QStringLiteral("driving")) return QStringLiteral("驾车");
    if (m == QStringLiteral("walk+drive")) return QStringLiteral("步行+驾车");
    if (m == QStringLiteral("drive_estimate")) return QStringLiteral("驾车估算");
    if (m == QStringLiteral("estimate")) return QStringLiteral("估算");
    return m;
}

}  // namespace

// ------------------------------------------------------------------ WorldCanvas
class WorldCanvas : public QWidget {
public:
    explicit WorldCanvas(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumSize(520, 420);
        setMouseTracking(true);
        setToolTip(QStringLiteral("滚轮缩放 · 拖动平移 · 点场景标记设为终点"));
    }

    std::function<void(int)> onPickScene;

    void setData(const QImage& bg, const QVector<WorldScene>& scenes, const QVector<WorldEdge>& edges,
                 double centerLat, double centerLon, int zoom, int imgPx) {
        bg_ = bg; scenes_ = scenes; edges_ = edges;
        centerLat_ = centerLat; centerLon_ = centerLon; zoom_ = zoom;
        imgPx_ = imgPx > 0 ? imgPx : bg_.width();
        userView_ = false;
        computeFit();
        update();
    }

    void setEndpoints(int fromId, int toId) { fromId_ = fromId; toId_ = toId; update(); }
    void setRoute(const QVector<QPointF>& pts, const QVector<int>& nodes) {
        routePts_ = pts; routeNodes_ = nodes; update();
    }
    void clearRoute() { routePts_.clear(); routeNodes_.clear(); update(); }
    void resetView() {
        userView_ = false; computeFit(); pan_ = QPointF(0, 0); update();
    }

protected:
    void resizeEvent(QResizeEvent*) override {
        computeFit();
        if (!userView_) { viewScale_ = fitScale_; pan_ = QPointF(0, 0); }
        update();
    }

    void wheelEvent(QWheelEvent* e) override {
        if (imgPx_ <= 0) return;
        const QPointF cursor = e->position();
        const double factor = std::pow(1.0016, e->angleDelta().y());
        const double old = viewScale_;
        const double ns = std::max(fitScale_ * 0.85, std::min(fitScale_ * 10.0, old * factor));
        const QPointF center(width() / 2.0, height() / 2.0);
        const QPointF imgAtCursor = (cursor - center - pan_) / old + QPointF(imgPx_ / 2.0, imgPx_ / 2.0);
        pan_ = cursor - center - (imgAtCursor - QPointF(imgPx_ / 2.0, imgPx_ / 2.0)) * ns;
        viewScale_ = ns; userView_ = true; update(); e->accept();
    }

    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) {
            drag_ = true; dragMoved_ = false;
            pressPos_ = lastPos_ = e->position();
            setCursor(Qt::ClosedHandCursor);
        }
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (drag_) {
            const QPointF d = e->position() - lastPos_;
            if (std::hypot(e->position().x() - pressPos_.x(), e->position().y() - pressPos_.y()) > 4.0)
                dragMoved_ = true;
            pan_ += d; lastPos_ = e->position(); userView_ = true;
            if (dragMoved_) update();
            return;
        }
        // hover 提示
        const int near = nearestScene(e->position());
        if (near >= 0) {
            setToolTip(QStringLiteral("%1 · %2").arg(scenes_.at(near).name, scenes_.at(near).far
                                                         ? QStringLiteral("远郊展示点") : scenes_.at(near).type));
        }
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() != Qt::LeftButton) return;
        const bool wasDrag = dragMoved_;
        drag_ = false; setCursor(Qt::ArrowCursor);
        if (!wasDrag) {
            const int near = nearestScene(e->position());
            if (near >= 0 && onPickScene) onPickScene(scenes_.at(near).id);
        }
        QWidget::mouseReleaseEvent(e);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.fillRect(rect(), QColor(QStringLiteral("#EAF0F6")));
        if (imgPx_ <= 0) {
            p.setPen(QColor(QStringLiteral("#747474")));
            p.drawText(rect(), Qt::AlignCenter, QStringLiteral("未找到离线大地图数据（world_*.csv / world_bg.png）"));
            return;
        }
        const QRectF target(imgToWidget(QPointF(0, 0)), imgToWidget(QPointF(imgPx_, imgPx_)));
        if (!bg_.isNull()) p.drawImage(target, bg_);

        // 全部离线预取道路（513 段场景级路线，淡蓝）——让大地图不是“骨头”，而是一张有路的城市图。
        for (const WorldEdge& e : edges_) {
            if (e.pts.size() < 2) continue;
            QPainterPath edgePath;
            for (int i = 0; i < e.pts.size(); ++i) {
                const QPointF w = imgToWidget(imagePoint(e.pts.at(i).y(), e.pts.at(i).x()));
                if (i == 0) edgePath.moveTo(w); else edgePath.lineTo(w);
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(0x6F, 0x95, 0xC8, 150), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(edgePath);
        }

        if (routePts_.size() >= 2) {
            QPainterPath path;
            for (int i = 0; i < routePts_.size(); ++i) {
                const QPointF w = imgToWidget(imagePoint(routePts_.at(i).y(), routePts_.at(i).x()));
                if (i == 0) path.moveTo(w); else path.lineTo(w);
            }
            p.setPen(QPen(QColor(255, 255, 255, 230), 7.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush); p.drawPath(path);
            p.setPen(QPen(QColor(QStringLiteral("#3478F6")), 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
        }

        // 先画普通点，再画路线节点/起终点，避免被盖住
        for (const WorldScene& s : scenes_) {
            if (s.id == fromId_ || s.id == toId_) continue;
            const QPointF w = imgToWidget(imagePoint(s.lat, s.lon));
            if (w.x() < -20 || w.y() < -20 || w.x() > width() + 20 || w.y() > height() + 20) continue;
            QColor c = s.far ? QColor(QStringLiteral("#9AA5B1"))
                             : (s.type == QStringLiteral("校园") ? QColor(QStringLiteral("#68A68D"))
                                                                  : QColor(QStringLiteral("#3478F6")));
            if (!routeNodes_.isEmpty() && routeNodes_.contains(s.id)) c = QColor(QStringLiteral("#7C3AED"));
            const double r = s.far ? 3.0 : 4.2;
            p.setPen(QPen(Qt::white, 1.4));
            p.setBrush(c);
            p.drawEllipse(w, r, r);
        }
        // 起终点
        auto drawEndpoint = [&](int sid, const QColor& c, const QString& prefix, bool above) {
            const WorldScene* sc = sceneById(sid);
            if (!sc) return;
            const QPointF w = imgToWidget(imagePoint(sc->lat, sc->lon));
            p.setPen(QPen(Qt::white, 2.4)); p.setBrush(c);
            p.drawEllipse(w, 8.0, 8.0);
            const QString text = prefix + QStringLiteral(" · ") + sc->name;
            QFont f = font(); f.setPointSize(9); f.setBold(true); p.setFont(f);
            const QFontMetrics fm(f);
            const int tw = fm.horizontalAdvance(text) + 14;
            const int th = fm.height() + 8;
            QRectF box(w.x() - tw / 2.0, above ? w.y() - 18 - th : w.y() + 16, tw, th);
            box.moveLeft(std::max(4.0, std::min(box.left(), width() - tw - 4.0)));
            if (box.top() < 4) box.moveTop(w.y() + 16);
            if (box.bottom() > height() - 4) box.moveBottom(w.y() - 18);
            p.setPen(QPen(QColor(255, 255, 255, 240), 1.2));
            p.setBrush(QColor(255, 255, 255, 242));
            p.drawRoundedRect(box, 6, 6);
            p.setPen(c.darker(135));
            p.drawText(box, Qt::AlignCenter, text);
            p.setPen(QPen(Qt::white, 1.8)); p.setBrush(c); p.drawEllipse(w, 5.5, 5.5);
        };
        drawEndpoint(fromId_, QColor(QStringLiteral("#68A68D")), QStringLiteral("起点"), true);
        drawEndpoint(toId_, QColor(QStringLiteral("#D95F57")), QStringLiteral("终点"), false);

        // 图例/说明
        p.setFont(QFont(QStringLiteral("Microsoft YaHei UI"), 8));
        const QRectF lg(12, height() - 90, 500, 78);
        p.setPen(Qt::NoPen); p.setBrush(QColor(255, 255, 255, 225)); p.drawRoundedRect(lg, 8, 8);
        p.setPen(QColor(QStringLiteral("#5F5F5D")));
        auto dot = [&](int x, const QColor& c) {
            p.setPen(QPen(Qt::white, 1.0)); p.setBrush(c); p.drawEllipse(QPointF(x, lg.top() + 18), 4, 4);
            p.setPen(QColor(QStringLiteral("#5F5F5D")));
        };
        int x = 26;
        dot(x, QColor(QStringLiteral("#3478F6"))); p.drawText(x + 10, lg.top() + 22, QStringLiteral("景区")); x += 68;
        dot(x, QColor(QStringLiteral("#68A68D"))); p.drawText(x + 10, lg.top() + 22, QStringLiteral("校园")); x += 68;
        dot(x, QColor(QStringLiteral("#9AA5B1"))); p.drawText(x + 10, lg.top() + 22, QStringLiteral("远郊展示点")); x += 110;
        p.setPen(QPen(QColor(QStringLiteral("#3478F6")), 3.0)); p.drawLine(x, lg.top() + 18, x + 20, lg.top() + 18);
        p.setPen(QColor(QStringLiteral("#5F5F5D"))); p.drawText(x + 26, lg.top() + 22, QStringLiteral("跨场景路线"));
        p.drawText(lg.left() + 14, lg.top() + 48, QStringLiteral("滚轮缩放 · 拖动平移 · 点标记设为终点；淡蓝线=全部预取路网，粗蓝线=本次路线"));
        p.drawText(lg.left() + 14, lg.top() + 68, QStringLiteral("底图 © 高德地图（构建期缓存；运行时完全离线）"));
    }

private:
    double fitScale_ = 1.0;
    double viewScale_ = 1.0;
    QPointF pan_ = QPointF(0, 0);
    QPointF pressPos_;
    QPointF lastPos_;
    bool drag_ = false;
    bool dragMoved_ = false;
    bool userView_ = false;
    QImage bg_;
    QVector<WorldScene> scenes_;
    QVector<WorldEdge> edges_;
    double centerLat_ = 39.98, centerLon_ = 116.45;
    int zoom_ = 9, imgPx_ = 2048;
    int fromId_ = -1, toId_ = -1;
    QVector<QPointF> routePts_;
    QVector<int> routeNodes_;

    QPointF imagePoint(double lat, double lon) const {
        const double n = 256.0 * std::pow(2.0, zoom_);
        const double x = (lon + 180.0) / 360.0 * n;
        const double rad = lat * kPi / 180.0;
        const double y = (1.0 - std::log(std::tan(rad) + 1.0 / std::cos(rad)) / kPi) / 2.0 * n;
        const double cx = (centerLon_ + 180.0) / 360.0 * n;
        const double crad = centerLat_ * kPi / 180.0;
        const double cy = (1.0 - std::log(std::tan(crad) + 1.0 / std::cos(crad)) / kPi) / 2.0 * n;
        const double sf = imgPx_ / kLogicalImg;
        return QPointF(imgPx_ / 2.0 + (x - cx) * sf, imgPx_ / 2.0 + (y - cy) * sf);
    }
    QPointF imgToWidget(const QPointF& p) const {
        return QPointF(width() / 2.0, height() / 2.0) +
               (p - QPointF(imgPx_ / 2.0, imgPx_ / 2.0)) * viewScale_ + pan_;
    }
    void computeFit() {
        if (imgPx_ <= 0) return;
        fitScale_ = std::max(0.05, std::min((width() - 12.0) / imgPx_, (height() - 12.0) / imgPx_));
        if (!userView_ || viewScale_ <= 0.0) viewScale_ = fitScale_;
    }
    const WorldScene* sceneById(int id) const {
        for (const WorldScene& s : scenes_) if (s.id == id) return &s;
        return nullptr;
    }
    int nearestScene(const QPointF& pt) const {
        int best = -1; double bd = 12.0 * 12.0;
        for (int i = 0; i < scenes_.size(); ++i) {
            const QPointF w = imgToWidget(imagePoint(scenes_.at(i).lat, scenes_.at(i).lon));
            const double dx = w.x() - pt.x(), dy = w.y() - pt.y();
            const double d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = i; }
        }
        return best;
    }
};

// ------------------------------------------------------------------ WorldMapDialog
WorldMapDialog::WorldMapDialog(const QString& dataDir, int initialFrom, int initialTo,
                               std::function<void(int)> onEnterScene, QWidget* parent)
    : QDialog(parent), dataDir_(dataDir), onEnterScene_(std::move(onEnterScene)) {
    setWindowTitle(QStringLiteral("行迹 · 北京大地图（离线跨场景导航）"));
    setModal(false);
    resize(1200, 820);
    // 读 meta
    double cLat = 39.98, cLon = 116.45;
    int zoom = 9, imgPx = 2048;
    {
        QFile f(dataDir + QStringLiteral("/world_meta.json"));
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
            const QJsonObject c = o.value(QStringLiteral("center")).toObject();
            if (!c.isEmpty()) { cLat = c.value(QStringLiteral("lat")).toDouble(cLat); cLon = c.value(QStringLiteral("lon")).toDouble(cLon); }
            zoom = o.value(QStringLiteral("zoom")).toInt(zoom);
            imgPx = o.value(QStringLiteral("imagePx")).toInt(imgPx);
        }
    }
    // 读 scenes
    {
        QFile f(dataDir + QStringLiteral("/world_scenes.csv"));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            f.readLine();  // header
            while (!f.atEnd()) {
                const QString line = QString::fromUtf8(f.readLine()).trimmed();
                if (line.isEmpty()) continue;
                const QStringList c = parseCsvLine(line);
                if (c.size() < 8) continue;
                WorldScene s; s.id = c[0].toInt(); s.name = c[1]; s.type = c[2]; s.owner = c[3];
                s.lat = c[4].toDouble(); s.lon = c[5].toDouble(); s.distKm = c[6].toDouble(); s.far = c[7].toInt() != 0;
                scenes_.push_back(s);
            }
        }
    }
    // 读 edges
    {
        QFile f(dataDir + QStringLiteral("/world_edges.csv"));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            f.readLine();
            while (!f.atEnd()) {
                const QString line = QString::fromUtf8(f.readLine()).trimmed();
                if (line.isEmpty()) continue;
                const QStringList c = parseCsvLine(line);
                if (c.size() < 7) continue;
                WorldEdge e; e.a = c[0].toInt(); e.b = c[1].toInt();
                e.distanceM = c[2].toDouble(); e.durationS = c[3].toDouble();
                e.mode = c[4]; e.source = c[5];
                for (const QString& seg : c[6].split(';', Qt::SkipEmptyParts)) {
                    const QStringList p = seg.split(',');
                    if (p.size() >= 2) e.pts.push_back(QPointF(p[0].toDouble(), p[1].toDouble()));
                }
                edges_.push_back(e);
            }
        }
    }
    QImage bg(dataDir + QStringLiteral("/world_bg.png"));
    canvas_ = new WorldCanvas(this);
    canvas_->setData(bg, scenes_, edges_, cLat, cLon, zoom, imgPx);
    canvas_->onPickScene = [this](int id) {
        if (id == fromId_) return;
        toId_ = id;
        setEndpoints(fromId_, toId_);
        planRouteByIds(fromId_, toId_);
    };
    buildUi();
    setEndpoints(initialFrom, initialTo);
    planRouteByIds(initialFrom, initialTo);
}

void WorldMapDialog::buildUi() {
    setStyleSheet(QStringLiteral("QDialog{background:#F3F6FA;}"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 14, 18, 14);
    root->setSpacing(9);

    auto* titleRow = new QHBoxLayout();
    auto* title = new QLabel(QStringLiteral("北京大地图 · 跨场景导航"), this);
    title->setStyleSheet(QStringLiteral("font-size:21px;font-weight:bold;color:#111827;"));
    titleRow->addWidget(title);
    auto* sub = new QLabel(QStringLiteral("离线 · 210 个场景点 · 513 段预取道路（205 场景入网，5 个远郊点仅展示）· 场景内导航仍用原地图"), this);
    sub->setStyleSheet(QStringLiteral("font-size:12px;color:#747474;"));
    titleRow->addWidget(sub, 1);
    root->addLayout(titleRow);

    auto* ctl = new QHBoxLayout();
    ctl->setSpacing(6);
    auto* fromLab = new QLabel(QStringLiteral("起点"), this);
    auto* toLab = new QLabel(QStringLiteral("终点"), this);
    fromLab->setStyleSheet(QStringLiteral("font-size:13px;color:#374151;")); toLab->setStyleSheet(fromLab->styleSheet());
    fromBox_ = new QComboBox(this); toBox_ = new QComboBox(this);
    for (QComboBox* box : {fromBox_, toBox_}) {
        box->setEditable(true);
        box->setInsertPolicy(QComboBox::NoInsert);
        box->setMinimumWidth(250);
        box->setMaxVisibleItems(18);
        box->setStyleSheet(QStringLiteral("QComboBox{background:white;border:1px solid #E0DFDB;border-radius:8px;padding:5px 8px;font-size:13px;}"));
        box->completer()->setCompletionMode(QCompleter::PopupCompletion);
        box->completer()->setFilterMode(Qt::MatchContains);
    }
    for (const WorldScene& s : scenes_) {
        const QString label = QStringLiteral("%1  %2%3").arg(s.id, 3, 10, QLatin1Char('0')).arg(s.name,
                                   s.far ? QStringLiteral("  [远郊]") : QString());
        fromBox_->addItem(label, s.id); toBox_->addItem(label, s.id);
    }
    swapBtn_ = new QPushButton(QStringLiteral("⇄ 交换"), this);
    planBtn_ = new QPushButton(QStringLiteral("规划跨场景路线"), this);
    planBtn_->setStyleSheet(QStringLiteral("QPushButton{background:#3478F6;color:white;border:none;border-radius:8px;padding:7px 16px;font-weight:bold;} QPushButton:hover{background:#1D4ED8;}"));
    swapBtn_->setStyleSheet(QStringLiteral("QPushButton{background:white;border:1px solid #E0DFDB;border-radius:8px;padding:7px 10px;}"));
    ctl->addWidget(fromLab); ctl->addWidget(fromBox_, 1);
    ctl->addWidget(toLab); ctl->addWidget(toBox_, 1);
    ctl->addWidget(swapBtn_); ctl->addWidget(planBtn_);
    root->addLayout(ctl);

    root->addWidget(canvas_, 1);

    auto* bottom = new QHBoxLayout();
    result_ = new QLabel(this);
    result_->setWordWrap(true); result_->setTextFormat(Qt::PlainText); result_->setMinimumHeight(66);
    result_->setStyleSheet(QStringLiteral("QLabel{background:white;border:1px solid #E8E8E6;border-radius:9px;padding:8px 12px;font-size:13px;color:#242424;}"));
    bottom->addWidget(result_, 1);
    enterFromBtn_ = new QPushButton(QStringLiteral("进入起点场景"), this);
    enterToBtn_ = new QPushButton(QStringLiteral("进入终点场景"), this);
    for (QPushButton* b : {enterFromBtn_, enterToBtn_}) {
        b->setStyleSheet(QStringLiteral("QPushButton{background:white;border:1px solid #E0DFDB;border-radius:8px;padding:8px 12px;} QPushButton:disabled{color:#9CA3AF;}"));
        b->setEnabled(false);
    }
    auto* closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    closeBtn->setStyleSheet(QStringLiteral("QPushButton{background:#F3F3F1;border:none;border-radius:8px;padding:8px 18px;}"));
    auto* resetBtn = new QPushButton(QStringLiteral("重置视图"), this);
    resetBtn->setStyleSheet(QStringLiteral("QPushButton{background:white;border:1px solid #E0DFDB;border-radius:8px;padding:8px 10px;}"));
    bottom->addWidget(resetBtn); bottom->addWidget(enterFromBtn_); bottom->addWidget(enterToBtn_); bottom->addWidget(closeBtn);
    root->addLayout(bottom);

    connect(planBtn_, &QPushButton::clicked, this, [this] { onPlanClicked(); });
    connect(swapBtn_, &QPushButton::clicked, this, [this] {
        const int a = comboId(fromBox_), b = comboId(toBox_);
        if (a > 0 && b > 0) { setEndpoints(b, a); planRouteByIds(b, a); }
    });
    connect(resetBtn, &QPushButton::clicked, this, [this] { canvas_->resetView(); });
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(enterFromBtn_, &QPushButton::clicked, this, [this] {
        if (onEnterScene_ && fromId_ > 0) { onEnterScene_(fromId_); accept(); }
    });
    connect(enterToBtn_, &QPushButton::clicked, this, [this] {
        if (onEnterScene_ && toId_ > 0) { onEnterScene_(toId_); accept(); }
    });
    connect(fromBox_, &QComboBox::currentIndexChanged, this, [this](int) { fromId_ = comboId(fromBox_); canvas_->setEndpoints(fromId_, toId_); });
    connect(toBox_, &QComboBox::currentIndexChanged, this, [this](int) { toId_ = comboId(toBox_); canvas_->setEndpoints(fromId_, toId_); });
}

int WorldMapDialog::comboId(QComboBox* box) const {
    if (!box) return -1;
    const int i = box->currentIndex();
    if (i >= 0 && box->itemData(i).isValid()) return box->itemData(i).toInt();
    const QString t = box->currentText().trimmed();
    for (const WorldScene& s : scenes_) if (t.contains(s.name)) return s.id;
    return -1;
}

void WorldMapDialog::setEndpoints(int fromId, int toId) {
    fromId_ = fromId; toId_ = toId;
    const int fi = fromBox_ ? fromBox_->findData(fromId) : -1;
    const int ti = toBox_ ? toBox_->findData(toId) : -1;
    if (fromBox_ && fi >= 0) { const QSignalBlocker b(fromBox_); fromBox_->setCurrentIndex(fi); }
    if (toBox_ && ti >= 0) { const QSignalBlocker b(toBox_); toBox_->setCurrentIndex(ti); }
    if (canvas_) canvas_->setEndpoints(fromId_, toId_);
}

bool WorldMapDialog::planRouteByIds(int fromId, int toId) {
    fromId_ = fromId; toId_ = toId;
    routeOk_ = false; routeNodes_.clear(); routePts_.clear(); routeDistanceM_ = 0; routeDurationS_ = 0; routeMode_.clear(); routeError_.clear();
    auto fail = [&](const QString& msg) {
        routeError_ = msg; if (canvas_) { canvas_->clearRoute(); canvas_->setEndpoints(fromId_, toId_); }
        updateResult(); return false;
    };
    if (fromId <= 0 || toId <= 0) return fail(QStringLiteral("请先选择起点和终点场景。"));
    if (fromId == toId) return fail(QStringLiteral("起点和终点是同一个场景，请换一个终点。"));
    const WorldScene* sf = nullptr; const WorldScene* st = nullptr;
    for (const WorldScene& s : scenes_) { if (s.id == fromId) sf = &s; if (s.id == toId) st = &s; }
    if (!sf || !st) return fail(QStringLiteral("场景 id 不在离线大地图数据中。"));
    if (sf->far || st->far) return fail(QStringLiteral("远郊展示点（>80 km）只在大地图上展示，不接入跨场景路线；请改选城区/近郊场景。"));
    // 建场景索引图
    const int n = scenes_.size();
    QVector<QVector<std::pair<int, int>>> adj(n);  // neighbor index -> edge index
    for (int ei = 0; ei < edges_.size(); ++ei) {
        const WorldEdge& e = edges_.at(ei);
        int a = -1, b = -1;
        for (int i = 0; i < n; ++i) { if (scenes_.at(i).id == e.a) a = i; if (scenes_.at(i).id == e.b) b = i; }
        if (a < 0 || b < 0) continue;
        adj[a].push_back({b, ei}); adj[b].push_back({a, ei});
    }
    int si = -1, ti = -1;
    for (int i = 0; i < n; ++i) { if (scenes_.at(i).id == fromId) si = i; if (scenes_.at(i).id == toId) ti = i; }
    const double INF = 1e100;
    QVector<double> dist(n, INF); QVector<int> pnode(n, -1), pedge(n, -1);
    using Q = std::pair<double, int>;
    std::priority_queue<Q, std::vector<Q>, std::greater<Q>> pq;
    dist[si] = 0; pq.push({0.0, si});
    while (!pq.empty()) {
        const auto [du, u] = pq.top(); pq.pop();
        if (du > dist[u] + 1e-9) continue;
        if (u == ti) break;
        for (const auto& [v, ei] : adj[u]) {
            const WorldEdge& e = edges_.at(ei);
            const double w = std::max(1.0, e.distanceM);
            if (du + w < dist[v] - 1e-9) {
                dist[v] = du + w; pnode[v] = u; pedge[v] = ei; pq.push({dist[v], v});
            }
        }
    }
    if (dist[ti] >= INF / 2) return fail(QStringLiteral("离线路网中找不到这两个场景之间的路线（图不连通）。"));
    QVector<int> revNodes, revEdges;
    for (int v = ti; v != -1; v = pnode[v]) {
        revNodes.push_back(v);
        if (v != si) revEdges.push_back(pedge[v]);
        if (v == si) break;
    }
    std::reverse(revNodes.begin(), revNodes.end());
    std::reverse(revEdges.begin(), revEdges.end());
    QVector<QPointF> pts;
    QStringList modes;
    for (int k = 0; k < revEdges.size(); ++k) {
        const WorldEdge& e = edges_.at(revEdges.at(k));
        const bool forward = (e.a == scenes_.at(revNodes.at(k)).id && e.b == scenes_.at(revNodes.at(k + 1)).id);
        const QVector<QPointF>& ep = e.pts;
        if (forward) for (const QPointF& p : ep) pts.push_back(p);
        else for (int j = ep.size() - 1; j >= 0; --j) pts.push_back(ep.at(j));
        modes << e.mode;
        routeDistanceM_ += e.distanceM; routeDurationS_ += e.durationS;
    }
    // 去重相邻
    QVector<QPointF> clean;
    for (const QPointF& p : pts) if (clean.isEmpty() || std::hypot(clean.last().x() - p.x(), clean.last().y() - p.y()) > 1e-8) clean.push_back(p);
    routePts_ = clean; routeNodes_.clear();
    for (int v : revNodes) routeNodes_.push_back(scenes_.at(v).id);
    bool hasWalk = false, hasDrive = false, hasEst = false;
    for (const QString& m : modes) {
        if (m == QStringLiteral("walk") || m == QStringLiteral("walking")) hasWalk = true;
        else if (m == QStringLiteral("drive") || m == QStringLiteral("driving")) hasDrive = true;
        else hasEst = true;
    }
    if (hasEst) routeMode_ = "estimate";
    else if (hasWalk && hasDrive) routeMode_ = "walk+drive";
    else if (hasWalk) routeMode_ = "walk";
    else routeMode_ = "drive";
    // 跨场景远距离：步行段累加会得到十几小时；按驾车 30 km/h 给一个明确标注的估算耗时。
    if (routeDistanceM_ > 8000.0) {
        routeDurationS_ = routeDistanceM_ / (30000.0 / 3600.0);
        routeMode_ = "drive_estimate";
    }
    routeOk_ = true;
    canvas_->setEndpoints(fromId, toId);
    canvas_->setRoute(routePts_, routeNodes_);
    updateResult();
    return true;
}

void WorldMapDialog::updateResult() {
    const QString a = (fromId_ > 0) ? [&]() { for (const auto& s : scenes_) if (s.id == fromId_) return s.name; return QString(); }() : QString();
    const QString b = (toId_ > 0) ? [&]() { for (const auto& s : scenes_) if (s.id == toId_) return s.name; return QString(); }() : QString();
    if (!routeOk_) {
        result_->setText(QStringLiteral("跨场景路线：%1 → %2\n%3").arg(a.isEmpty() ? QStringLiteral("?") : a, b.isEmpty() ? QStringLiteral("?") : b,
                                         routeError_.isEmpty() ? QStringLiteral("请选择起点/终点后点“规划跨场景路线”。") : routeError_));
        result_->setStyleSheet(QStringLiteral("QLabel{background:#FFF7F7;border:1px solid #F3C4C4;border-radius:9px;padding:8px 12px;font-size:13px;color:#991B1B;}"));
        if (enterFromBtn_) enterFromBtn_->setEnabled(a.isEmpty() && false);
        if (enterToBtn_) enterToBtn_->setEnabled(false);
        return;
    }
    QStringList names;
    for (int id : routeNodes_) for (const auto& s : scenes_) if (s.id == id) { names << s.name; break; }
    result_->setText(QStringLiteral("跨场景路线：%1 → %2\n总距离 %3 · 预计 %4 · 方式：%5 · 约 %6 个场景节点\n途经：%7\n数据：离线缓存的高德路线（构建期预取，非实时；不含路况；>8km 的耗时按驾车 30km/h 估算）；场景内继续用原地图。")
                         .arg(a).arg(b).arg(fmtDistance(routeDistanceM_)).arg(fmtDuration(routeDurationS_))
                         .arg(modeLabel(routeMode_)).arg(routeNodes_.size()).arg(names.join(QStringLiteral(" → "))));
    result_->setStyleSheet(QStringLiteral("QLabel{background:white;border:1px solid #E8E8E6;border-radius:9px;padding:8px 12px;font-size:13px;color:#242424;}"));
    if (enterFromBtn_) enterFromBtn_->setEnabled(true);
    if (enterToBtn_) enterToBtn_->setEnabled(true);
}

void WorldMapDialog::onPlanClicked() {
    const int a = comboId(fromBox_), b = comboId(toBox_);
    if (a > 0 && b > 0) planRouteByIds(a, b);
}

}  // namespace ui
