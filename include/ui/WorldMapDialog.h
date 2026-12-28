// 离线「北京大地图」：210 个场景点 + 跨场景路线。
// 数据 world_*.csv / world_bg.png 由 tools/build_world.py 在高德构建期生成；
// 运行时不联网，不调用高德 API。
#pragma once

#include <QDialog>
#include <QPointF>
#include <QString>
#include <QVector>
#include <functional>

class QComboBox;
class QLabel;
class QPushButton;

namespace ui {

struct WorldScene {
    int id = 0;
    QString name;
    QString type;
    QString owner;
    double lat = 0.0;
    double lon = 0.0;
    double distKm = 0.0;
    bool far = false;
};

struct WorldEdge {
    int a = 0;
    int b = 0;
    double distanceM = 0.0;
    double durationS = 0.0;
    QString mode;
    QString source;
    QVector<QPointF> pts;  // x = lon, y = lat (GCJ-02)
};

class WorldCanvas;

class WorldMapDialog : public QDialog {
public:
    WorldMapDialog(const QString& dataDir, int initialFrom = 1, int initialTo = 36,
                   std::function<void(int)> onEnterScene = {}, QWidget* parent = nullptr);

    bool routePlanned() const { return routeOk_; }
    bool planRouteByIds(int fromId, int toId);

private:
    void buildUi();
    void onPlanClicked();
    void updateResult();
    void setEndpoints(int fromId, int toId);
    int comboId(QComboBox* box) const;

    QString dataDir_;
    std::function<void(int)> onEnterScene_;
    int fromId_ = 1;
    int toId_ = 36;
    bool routeOk_ = false;
    QVector<WorldScene> scenes_;
    QVector<WorldEdge> edges_;
    QVector<int> routeNodes_;
    QVector<QPointF> routePts_;
    double routeDistanceM_ = 0.0;
    double routeDurationS_ = 0.0;
    QString routeMode_;
    QString routeError_;

    WorldCanvas* canvas_ = nullptr;
    QComboBox* fromBox_ = nullptr;
    QComboBox* toBox_ = nullptr;
    QLabel* result_ = nullptr;
    QPushButton* planBtn_ = nullptr;
    QPushButton* swapBtn_ = nullptr;
    QPushButton* enterFromBtn_ = nullptr;
    QPushButton* enterToBtn_ = nullptr;
};

}  // namespace ui
