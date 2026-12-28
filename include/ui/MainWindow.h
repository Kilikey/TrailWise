// 主窗口：全屏地图 + 悬浮卡片式交互（搜索 / 推荐 / 路径 / 日记入口预留）
#pragma once

#include <QMainWindow>
#include <QVector>

#include "service/AppService.h"
#include "service/AiAssistant.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QComboBox;
class QListWidget;
class QScrollArea;
class QVBoxLayout;
class QTimer;

namespace ui {

class Card;
class ChipButton;
class IconButton;
class MapCanvas;
class SearchBox;
class SwitchRow;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    bool loadData(const QString& dir);
    void switchScene(int index);
    void runDemo();  // 选中一个 POI 并规划路线（用于截图 / 演示）
    void setSearchText(const QString& text);
    void setModeForDemo(int mode);
    void setDepartForDemo(int departSlice);
    void routeToForDemo(int poiIndex);
    void openLayersForDemo();
    void openSceneMenuForDemo();
    void setSceneSearchForDemo(const QString& text);
    void setSearchSortForDemo(int sortKey);
    void openNearbyForDemo(int centerPoi = -1, int cat = 0);
    void openRecommendForDemo();
    void openLoginForDemo(bool startRegister = false);
    void loginUserForDemo(int oneBased);
    void openTourForDemo(const QVector<int>& pois = {});
    void openDiaryForDemo(int mode = 0, const QString& query = QString(), int diaryId = -1);
    void openDiaryNewForDemo();
    void openAigcForDemo(int diaryId = -1);
    void openAssistantForDemo(const QString& query = QString());
    void applyAssistantQueryForDemo(const QString& query);
    void applyAssistantPlan(const ds::AssistantPlan& plan);
    void openWorldMapForDemo(int fromId = 1, int toId = 36);

protected:
    void resizeEvent(QResizeEvent*) override;

private:
    void buildUi();
    void relayout();
    void applyScene(int index);

    void onSearchChanged(const QString& text);
    void clearPanel();
    void showPanelTitle(const QString& title);
    void addResultRow(const QString& title, const QString& meta, const QColor& dot, int poiIndex);
    void hidePanel();

    void onFilterClicked(int cat);
    void selectPoi(int index);
    void hideDetail();
    void showNearby(int centerPoi, int cat);
    void showRecommend();
    void openLoginDialog(bool startRegister = false);
    void updateUserChip();
    void requestRoute(int poiIndex);
    void applyMode(int mode);
    void clearRoute();
    void setTourMode(bool on);
    void toggleTourTarget(int poiIndex);
    void syncTourTargetsFromList();
    void rebuildTourList();
    void updateTourHint();
    void removeSelectedTourTarget();
    void clearTourPlan();
    void markTourStale();
    void planTour();

    void showSceneMenu();
    void fillSceneMenu();
    void showLayersPanel();
    void hidePopovers();
    void showToast(const QString& text);

    ds::AppService svc_;

    int sceneIdx_ = -1;
    int selectedPoi_ = -1;
    int routePoi_ = -1;
    int mode_ = 0;
    int filterCat_ = 0;
    int currentUser_ = -1;
    bool navigating_ = false;
    bool tourMode_ = false;
    static constexpr int kMaxTourTargets = 8;

    QWidget* host_ = nullptr;
    MapCanvas* canvas_ = nullptr;

    Card* brand_ = nullptr;
    Card* exploreCard_ = nullptr;
    ChipButton* sceneBtn_ = nullptr;
    SearchBox* search_ = nullptr;
    QVector<ChipButton*> chips_;
    QVector<int> chipCats_;
    ChipButton* sortBtn_ = nullptr;
    int searchSort_ = 0;
    ChipButton* recommendBtn_ = nullptr;
    int recMask_ = -1;
    ChipButton* tourBtn_ = nullptr;
    ChipButton* diaryBtn_ = nullptr;
    ChipButton* assistantBtn_ = nullptr;
    ChipButton* worldBtn_ = nullptr;
    ChipButton* userBtn_ = nullptr;

    Card* panel_ = nullptr;
    QVBoxLayout* panelLay_ = nullptr;

    Card* detail_ = nullptr;
    QLabel* detailName_ = nullptr;
    QLabel* detailMeta_ = nullptr;
    QLabel* detailDist_ = nullptr;
    QPushButton* detailGoBtn_ = nullptr;

    Card* routeCard_ = nullptr;
    QLabel* routeStat_ = nullptr;
    QLabel* routeSub_ = nullptr;
    QLabel* routeDetail_ = nullptr;
    QComboBox* departBox_ = nullptr;
    int departSlice_ = 32;  // 默认 08:00 出发
    QPushButton* modeBtns_[4] = {nullptr, nullptr, nullptr, nullptr};

    Card* tourCard_ = nullptr;
    QListWidget* tourList_ = nullptr;
    QLabel* tourHint_ = nullptr;
    QLabel* tourResult_ = nullptr;
    QComboBox* tourModeBox_ = nullptr;
    QComboBox* tourDepartBox_ = nullptr;
    QComboBox* tourAlgoBox_ = nullptr;
    ds::Vector<int> tourTargets_;

    IconButton* btnLayers_ = nullptr;
    IconButton* btnLocate_ = nullptr;
    IconButton* btnZoomIn_ = nullptr;
    IconButton* btnZoomOut_ = nullptr;

    Card* layersPanel_ = nullptr;
    Card* scenePanel_ = nullptr;
    QVBoxLayout* sceneLay_ = nullptr;
    QLineEdit* sceneSearch_ = nullptr;
    QScrollArea* sceneScroll_ = nullptr;
    QWidget* sceneList_ = nullptr;

    QLabel* toast_ = nullptr;
    QTimer* toastTimer_ = nullptr;
};

}  // namespace ui
