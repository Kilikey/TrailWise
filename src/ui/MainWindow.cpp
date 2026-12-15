#include "ui/MainWindow.h"

#include <cmath>

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include "ui/LoginDialog.h"
#include "ui/MapCanvas.h"
#include "ui/Theme.h"
#include "ui/Widgets.h"

namespace ui {
namespace {

QLabel* makeLabel(const QString& text, int px, const QColor& color, bool bold = false) {
    auto* l = new QLabel(text);
    l->setStyleSheet(QString("QLabel{font-size:%1px;color:%2;font-weight:%3;background:transparent;}")
                         .arg(px)
                         .arg(color.name(QColor::HexRgb))
                         .arg(bold ? "bold" : "normal"));
    l->setAttribute(Qt::WA_TranslucentBackground);
    return l;
}

QString fmtDist(double meters) {
    if (meters >= 1000.0) return QString("%1 公里").arg(meters / 1000.0, 0, 'f', 1);
    return QString("%1 米").arg(qRound(meters));
}

QString fmtMinutes(double seconds) {
    const int mins = static_cast<int>(std::ceil(seconds / 60.0));
    return mins <= 0 ? QStringLiteral("<1 分钟") : QString("%1 分钟").arg(mins);
}

QString timeOfSlice(int slice) {
    const int s = ((slice % 96) + 96) % 96;
    const int mins = s * 15;
    return QString("%1:%2")
        .arg(mins / 60, 2, 10, QChar('0'))
        .arg(mins % 60, 2, 10, QChar('0'));
}

QString segModeName(unsigned char bit) {
    if (bit == ds::kBike) return QStringLiteral("自行车");
    if (bit == ds::kShuttle) return QStringLiteral("电瓶车");
    return QStringLiteral("步行");
}

QString fmtHeat(double heat) {
    return QLocale(QLocale::Chinese, QLocale::China).toString(static_cast<qlonglong>(heat));
}

QString qs(const std::string& s) { return QString::fromUtf8(s.c_str()); }

QString poiMetaText(const ds::Poi& p) {
    return QString("%1 · ★ %2 · 热度 %3")
        .arg(qs(ds::AppService::catName(p.cat)))
        .arg(p.rating, 0, 'f', 1)
        .arg(fmtHeat(p.heat));
}

const char* kPrimaryQss =
    "QPushButton{background:#1677FF;color:#FFFFFF;border:none;border-radius:10px;"
    "padding:0 16px;font-size:13px;font-weight:bold;}"
    "QPushButton:hover{background:#0E6AE8;}"
    "QPushButton:pressed{background:#0B5CD0;}";

const char* kGhostQss =
    "QPushButton{background:#F2F4F8;color:#1D2129;border:none;border-radius:10px;"
    "padding:0 16px;font-size:13px;}"
    "QPushButton:hover{background:#E9EDF4;}";

const char* kSegQss =
    "QPushButton{background:#F5F7FA;color:#4E5969;border:none;border-radius:9px;"
    "padding:0 10px;font-size:12px;}"
    "QPushButton:hover{background:#EDF2FA;}"
    "QPushButton:checked{background:#E8F1FF;color:#1677FF;font-weight:bold;}";

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("行迹 · 个性化旅游系统"));
    setWindowIcon(QIcon(logoPixmap(64)));
    resize(1440, 900);
    setMinimumSize(1180, 760);
    buildUi();
}

void MainWindow::buildUi() {
    host_ = new QWidget(this);
    setCentralWidget(host_);

    auto* root = new QVBoxLayout(host_);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    canvas_ = new MapCanvas(host_);
    root->addWidget(canvas_);

    // ---- 品牌（左上角）
    brand_ = new Card(host_);
    brand_->setFixedSize(118, 44);
    auto* bl = new QHBoxLayout(brand_);
    bl->setContentsMargins(10, 0, 10, 0);
    bl->setSpacing(6);
    auto* logo = new QLabel(brand_);
    logo->setPixmap(logoPixmap(26));
    logo->setFixedSize(26, 26);
    bl->addWidget(logo);
    bl->addWidget(makeLabel(QStringLiteral("行迹"), 15, theme::ink(), true));
    bl->addStretch();

    // ---- 场景切换
    sceneBtn_ = new ChipButton(QStringLiteral("场景 ▾"), host_);
    sceneBtn_->setCheckable(false);
    sceneBtn_->setFixedHeight(32);
    applyShadow(sceneBtn_, 20, 5, 26);

    // ---- 账号入口（F15）
    userBtn_ = new ChipButton(QStringLiteral("未登录 ▾"), host_);
    userBtn_->setCheckable(false);
    userBtn_->setFixedHeight(32);
    userBtn_->setToolTip(QStringLiteral("点击登录 / 注册 / 切换用户"));
    applyShadow(userBtn_, 16, 4, 20);
    connect(userBtn_, &QAbstractButton::clicked, this, [this] { openLoginDialog(); });

    // ---- 搜索框
    search_ = new SearchBox(host_);
    search_->setFixedWidth(440);
    connect(search_->edit(), &QLineEdit::textChanged, this, &MainWindow::onSearchChanged);

    // ---- 类别 chip
    const struct {
        const char* name;
        int cat;
    } kChips[] = {
        {"全部", 0}, {"景点", 1}, {"教学楼", 2}, {"食堂", 5},
        {"超市", 6}, {"洗手间", 8}, {"图书馆", 9},
    };
    for (const auto& c : kChips) {
        auto* chip = new ChipButton(QString::fromUtf8(c.name), host_);
        const int cat = c.cat;
        connect(chip, &QAbstractButton::clicked, this, [this, cat] { onFilterClicked(cat); });
        chips_.push_back(chip);
        chipCats_.push_back(cat);
    }
    chips_.first()->setChecked(true);
    applyShadow(chips_.first(), 16, 4, 20);

    // ---- 搜索排序（综合 / 热度 / 评分）
    sortBtn_ = new ChipButton(QStringLiteral("综合排序 ▾"), host_);
    sortBtn_->setFixedHeight(32);
    sortBtn_->setToolTip(QStringLiteral("点击切换搜索排序：综合 → 热度 → 评分"));
    applyShadow(sortBtn_, 16, 4, 20);
    connect(sortBtn_, &QAbstractButton::clicked, this, [this] {
        static const char* kSortNames[] = {"综合排序 ▾", "按热度 ▾", "按评分 ▾"};
        searchSort_ = (searchSort_ + 1) % 3;
        sortBtn_->setLabelText(QString::fromUtf8(kSortNames[searchSort_]));
        const QString q = search_->edit()->text().trimmed();
        if (!q.isEmpty()) hidePopovers();
    });

    // ---- 推荐入口（F1/F2）
    recommendBtn_ = new ChipButton(QStringLiteral("推荐 ▾"), host_);
    recommendBtn_->setCheckable(false);
    recommendBtn_->setFixedHeight(32);
    recommendBtn_->setToolTip(QStringLiteral("按兴趣、评分和热度推荐 Top 10"));
    applyShadow(recommendBtn_, 16, 4, 20);
    connect(recommendBtn_, &QAbstractButton::clicked, this, [this] { showRecommend(); });

    // ---- 搜索结果 / 周边设施面板
    panel_ = new Card(host_);
    panel_->setFixedWidth(440);
    panelLay_ = new QVBoxLayout(panel_);
    panelLay_->setContentsMargins(6, 8, 6, 8);
    panelLay_->setSpacing(0);
    panel_->hide();

    // ---- POI 详情卡
    detail_ = new Card(host_);
    detail_->setFixedWidth(340);
    auto* dl = new QVBoxLayout(detail_);
    dl->setContentsMargins(18, 14, 14, 14);
    dl->setSpacing(6);

    auto* dTop = new QHBoxLayout();
    detailName_ = makeLabel(QString(), 17, theme::ink(), true);
    auto* dClose = new IconButton(Icon::Close, detail_);
    dClose->setFixedSize(28, 28);
    dClose->setStyleSheet("background:transparent;border:none;");
    dClose->setGraphicsEffect(nullptr);
    connect(dClose, &QAbstractButton::clicked, this, [this] { hideDetail(); });
    dTop->addWidget(detailName_, 1);
    dTop->addWidget(dClose, 0, Qt::AlignTop);
    dl->addLayout(dTop);

    detailMeta_ = makeLabel(QString(), 12, theme::muted());
    detailDist_ = makeLabel(QString(), 12, theme::ink2());
    dl->addWidget(detailMeta_);
    dl->addWidget(detailDist_);

    auto* dBtns = new QHBoxLayout();
    dBtns->setSpacing(8);
    auto* bGo = new QPushButton(QStringLiteral("到这里"), detail_);
    bGo->setStyleSheet(kPrimaryQss);
    bGo->setFixedHeight(34);
    bGo->setCursor(Qt::PointingHandCursor);
    connect(bGo, &QPushButton::clicked, this, [this] {
        if (selectedPoi_ >= 0) requestRoute(selectedPoi_);
    });
    auto* bNear = new QPushButton(QStringLiteral("周边"), detail_);
    bNear->setStyleSheet(kGhostQss);
    bNear->setFixedHeight(34);
    bNear->setCursor(Qt::PointingHandCursor);
    connect(bNear, &QPushButton::clicked, this, [this] {
        if (selectedPoi_ < 0 || sceneIdx_ < 0) return;
        showNearby(selectedPoi_, filterCat_);
    });
    auto* bLike = new QPushButton(QStringLiteral("点赞"), detail_);
    bLike->setStyleSheet(kGhostQss);
    bLike->setFixedHeight(34);
    bLike->setFixedWidth(64);
    bLike->setCursor(Qt::PointingHandCursor);
    bLike->setToolTip(QStringLiteral("增加该地点热度（+100），推荐排序会随之刷新"));
    connect(bLike, &QPushButton::clicked, this, [this] {
        if (selectedPoi_ < 0 || sceneIdx_ < 0) return;
        svc_.bumpHeat(sceneIdx_, selectedPoi_, 100.0);
        const ds::Poi& p = svc_.scene(sceneIdx_).pois[static_cast<std::size_t>(selectedPoi_)];
        detailMeta_->setText(poiMetaText(p));
        showToast(QStringLiteral("已点赞，热度 +100；推荐会在下次打开时刷新"));
    });
    dBtns->addWidget(bGo, 1);
    dBtns->addWidget(bNear, 1);
    dBtns->addWidget(bLike, 0);
    dl->addLayout(dBtns);
    detail_->hide();

    // ---- 路线卡
    routeCard_ = new Card(host_);
    routeCard_->setFixedWidth(480);
    auto* rl = new QVBoxLayout(routeCard_);
    rl->setContentsMargins(18, 12, 14, 14);
    rl->setSpacing(8);

    auto* rTop = new QHBoxLayout();
    rTop->addWidget(makeLabel(QStringLiteral("路线规划"), 13, theme::muted()));
    rTop->addStretch();
    auto* rClose = new IconButton(Icon::Close, routeCard_);
    rClose->setFixedSize(26, 26);
    rClose->setStyleSheet("background:transparent;border:none;");
    rClose->setGraphicsEffect(nullptr);
    connect(rClose, &QAbstractButton::clicked, this, [this] { clearRoute(); });
    rTop->addWidget(rClose);
    rl->addLayout(rTop);

    auto* seg = new QHBoxLayout();
    seg->setSpacing(6);
    const char* kModes[] = {"步行", "自行车", "电瓶车", "混合"};
    for (int i = 0; i < 4; ++i) {
        auto* b = new QPushButton(QString::fromUtf8(kModes[i]), routeCard_);
        b->setCheckable(true);
        b->setStyleSheet(kSegQss);
        b->setFixedHeight(32);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, i] { applyMode(i); });
        modeBtns_[i] = b;
        seg->addWidget(b, 1);
    }
    modeBtns_[0]->setChecked(true);
    rl->addLayout(seg);

    auto* departRow = new QHBoxLayout();
    departRow->setSpacing(6);
    departRow->addWidget(makeLabel(QStringLiteral("出发时段"), 12, theme::muted()));
    departBox_ = new QComboBox(routeCard_);
    for (int s = 0; s < 96; ++s) {
        const int mins = s * 15;
        departBox_->addItem(QString("%1:%2")
                                .arg(mins / 60, 2, 10, QChar('0'))
                                .arg(mins % 60, 2, 10, QChar('0')),
                            s);
    }
    departBox_->setCurrentIndex(32);  // 默认 08:00
    departBox_->setFixedHeight(30);
    departBox_->setStyleSheet(
        "QComboBox{background:#F5F7FA;border:1px solid #E5E8EF;border-radius:8px;"
        "padding:2px 8px;font-size:12px;color:#1D2129;}"
        "QComboBox::drop-down{border:none;}"
        "QComboBox QAbstractItemView{background:#FFFFFF;selection-background-color:#E8F1FF;}");
    departRow->addWidget(departBox_);
    departRow->addStretch();
    rl->addLayout(departRow);
    connect(departBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        departSlice_ = idx;
        if (routePoi_ >= 0 && modeBtns_[0]) applyMode(mode_);
    });

    routeStat_ = makeLabel(QString(), 20, theme::ink(), true);
    routeSub_ = makeLabel(QString(), 12, theme::muted());
    routeDetail_ = makeLabel(QString(), 12, theme::ink2());
    routeSub_->setWordWrap(true);
    routeDetail_->setWordWrap(true);
    rl->addWidget(routeStat_);
    rl->addWidget(routeSub_);
    rl->addWidget(routeDetail_);

    auto* rBtns = new QHBoxLayout();
    rBtns->setSpacing(8);
    auto* bNav = new QPushButton(QStringLiteral("开始导航"), routeCard_);
    bNav->setStyleSheet(kPrimaryQss);
    bNav->setFixedHeight(36);
    bNav->setCursor(Qt::PointingHandCursor);
    connect(bNav, &QPushButton::clicked, this, [this] {
        if (routePoi_ < 0 || sceneIdx_ < 0) return;
        const ds::SceneData& sc = svc_.scene(sceneIdx_);
        navigating_ = true;
        showToast(QStringLiteral("导航中 · 沿高亮路线前往 %1")
                      .arg(qs(sc.pois[static_cast<std::size_t>(routePoi_)].name)));
    });
    auto* bClear = new QPushButton(QStringLiteral("清除"), routeCard_);
    bClear->setStyleSheet(kGhostQss);
    bClear->setFixedHeight(36);
    bClear->setCursor(Qt::PointingHandCursor);
    connect(bClear, &QPushButton::clicked, this, [this] { clearRoute(); });
    rBtns->addWidget(bNav, 1);
    rBtns->addWidget(bClear, 0);
    rl->addLayout(rBtns);
    routeCard_->hide();
    routeCard_->adjustSize();

    // ---- 右侧按钮
    btnLayers_ = new IconButton(Icon::Layers, host_);
    btnLocate_ = new IconButton(Icon::Locate, host_);
    btnZoomIn_ = new IconButton(Icon::Plus, host_);
    btnZoomOut_ = new IconButton(Icon::Minus, host_);
    connect(btnLayers_, &QAbstractButton::clicked, this, &MainWindow::showLayersPanel);
    connect(btnLocate_, &QAbstractButton::clicked, this, [this] { canvas_->resetView(); });
    connect(btnZoomIn_, &QAbstractButton::clicked, this, [this] { canvas_->zoomBy(1.35); });
    connect(btnZoomOut_, &QAbstractButton::clicked, this, [this] { canvas_->zoomBy(1.0 / 1.35); });

    // ---- 图层面板
    layersPanel_ = new Card(host_);
    layersPanel_->setFixedWidth(232);
    auto* ll = new QVBoxLayout(layersPanel_);
    ll->setContentsMargins(18, 14, 18, 10);
    ll->setSpacing(2);
    ll->addWidget(makeLabel(QStringLiteral("图层"), 13, theme::ink(), true));
    struct {
        const char* text;
        bool on;
        int kind;
    } kLayers[] = {
        {"建筑与楼宇", true, 0},
        {"服务设施", true, 1},
        {"名称标签", true, 2},
        {"路网", true, 3},
    };
    for (const auto& item : kLayers) {
        auto* sw = new SwitchRow(QString::fromUtf8(item.text), item.on, layersPanel_);
        const int kind = item.kind;
        connect(sw, &QAbstractButton::toggled, this, [this, kind](bool on) {
            if (kind == 0) canvas_->setShowBuildings(on);
            else if (kind == 1) canvas_->setShowFacilities(on);
            else if (kind == 2) canvas_->setShowLabels(on);
            else canvas_->setShowRoads(on);
        });
        ll->addWidget(sw);
    }
    layersPanel_->hide();
    layersPanel_->adjustSize();

    // ---- 场景菜单（210 个场景：搜索 + 滚动）
    scenePanel_ = new Card(host_);
    scenePanel_->setFixedSize(300, 460);
    auto* sceneRoot = new QVBoxLayout(scenePanel_);
    sceneRoot->setContentsMargins(6, 8, 6, 8);
    sceneRoot->setSpacing(6);

    sceneSearch_ = new QLineEdit(scenePanel_);
    sceneSearch_->setPlaceholderText(QStringLiteral("搜索场景名称或类型…"));
    sceneSearch_->setClearButtonEnabled(true);
    sceneSearch_->setFixedHeight(32);
    sceneSearch_->setStyleSheet(
        "QLineEdit{background:#F5F7FA;border:1px solid #E5E8EF;border-radius:8px;"
        "padding:6px 9px;font-size:12px;color:#1D2129;}"
        "QLineEdit:focus{border-color:#1677FF;background:#FFFFFF;}");
    sceneRoot->addWidget(sceneSearch_);

    sceneScroll_ = new QScrollArea(scenePanel_);
    sceneScroll_->setWidgetResizable(true);
    sceneScroll_->setFrameShape(QFrame::NoFrame);
    sceneScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sceneScroll_->setStyleSheet(
        "QScrollArea{background:transparent;border:none;}"
        "QScrollArea > QWidget > QWidget{background:transparent;}");
    sceneList_ = new QWidget(sceneScroll_);
    sceneList_->setStyleSheet("background:transparent;");
    sceneLay_ = new QVBoxLayout(sceneList_);
    sceneLay_->setContentsMargins(0, 0, 0, 0);
    sceneLay_->setSpacing(0);
    sceneLay_->setAlignment(Qt::AlignTop);
    sceneScroll_->setWidget(sceneList_);
    sceneRoot->addWidget(sceneScroll_, 1);

    connect(sceneSearch_, &QLineEdit::textChanged, this, [this](const QString&) { fillSceneMenu(); });
    scenePanel_->hide();
    connect(sceneBtn_, &QAbstractButton::clicked, this, &MainWindow::showSceneMenu);

    // ---- Toast
    toast_ = new QLabel(host_);
    toast_->setStyleSheet(
        "QLabel{background:rgba(29,33,41,0.88);color:white;border-radius:16px;"
        "padding:8px 18px;font-size:12px;}");
    toast_->setAttribute(Qt::WA_TransparentForMouseEvents);
    toast_->hide();
    toastTimer_ = new QTimer(this);
    toastTimer_->setSingleShot(true);
    connect(toastTimer_, &QTimer::timeout, toast_, &QLabel::hide);

    connect(canvas_, &MapCanvas::poiClicked, this, &MainWindow::selectPoi);
    connect(canvas_, &MapCanvas::mapClicked, this, &MainWindow::hidePopovers);

    relayout();
}

// ---------------------------------------------------------------- 布局

void MainWindow::resizeEvent(QResizeEvent* e) {
    QMainWindow::resizeEvent(e);
    relayout();
}

void MainWindow::relayout() {
    if (!host_ || !canvas_) return;
    const QSize s = host_->size();
    const int M = 16;

    brand_->move(M, M);
    sceneBtn_->move(M + brand_->width() + 8, M + 6);
    if (userBtn_) userBtn_->move(sceneBtn_->x() + sceneBtn_->width() + 8, M + 6);

    const int searchY = M + 44 + 10;
    search_->move(M, searchY);

    const int chipY = searchY + 46 + 10;
    int x = M;
    for (auto* c : chips_) {
        c->move(x, chipY);
        x += c->width() + 8;
    }
    if (sortBtn_) sortBtn_->move(x + 8, chipY);
    if (recommendBtn_) {
        const int rx = sortBtn_ ? sortBtn_->x() + sortBtn_->width() + 8 : x + 8;
        recommendBtn_->move(rx, chipY);
    }

    const int panelY = chipY + 32 + 10;
    panel_->move(M, panelY);
    detail_->move(M, panelY);

    routeCard_->move((s.width() - routeCard_->width()) / 2,
                     s.height() - routeCard_->height() - 22);

    btnLayers_->move(s.width() - M - 44, M);
    btnLocate_->move(s.width() - M - 44, M + 52);
    btnZoomIn_->move(s.width() - M - 44, M + 104);
    btnZoomOut_->move(s.width() - M - 44, M + 156);

    layersPanel_->move(s.width() - M - 44 - layersPanel_->width() - 10, M);
    scenePanel_->move(sceneBtn_->x(), M + 44 + 6);

    if (toast_ && toast_->isVisible()) {
        toast_->move((s.width() - toast_->width()) / 2, 20);
    }
}

// ---------------------------------------------------------------- 场景

bool MainWindow::loadData(const QString& dir) {
    std::string err;
    if (!svc_.load(dir.toStdString(), &err)) {
        showToast(QStringLiteral("数据装载失败：%1").arg(QString::fromStdString(err)));
        return false;
    }
    applyScene(0);
    return true;
}

void MainWindow::switchScene(int index) { applyScene(index); }

void MainWindow::setSearchText(const QString& text) { search_->edit()->setText(text); }

void MainWindow::setModeForDemo(int mode) { applyMode(mode); }

void MainWindow::setDepartForDemo(int departSlice) {
    const int s = ((departSlice % 96) + 96) % 96;
    departSlice_ = s;
    if (departBox_) {
        const bool blocked = departBox_->blockSignals(true);
        departBox_->setCurrentIndex(s);
        departBox_->blockSignals(blocked);
    }
    if (routePoi_ >= 0 && modeBtns_[0]) applyMode(mode_);
}

void MainWindow::routeToForDemo(int poiIndex) {
    if (sceneIdx_ < 0) return;
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    if (poiIndex < 0 || poiIndex >= static_cast<int>(sc.pois.size())) return;
    hideDetail();
    requestRoute(poiIndex);
}

void MainWindow::openLayersForDemo() { showLayersPanel(); }

void MainWindow::openSceneMenuForDemo() { showSceneMenu(); }

void MainWindow::setSceneSearchForDemo(const QString& text) {
    if (sceneSearch_) sceneSearch_->setText(text);
}

void MainWindow::setSearchSortForDemo(int sortKey) {
    if (sortKey < 0 || sortKey > 2) return;
    searchSort_ = sortKey;
    static const char* kSortNames[] = {"综合排序 ▾", "按热度 ▾", "按评分 ▾"};
    if (sortBtn_) sortBtn_->setLabelText(QString::fromUtf8(kSortNames[searchSort_]));
    if (!search_->edit()->text().trimmed().isEmpty()) hidePopovers();
}

void MainWindow::openNearbyForDemo(int centerPoi, int cat) {
    if (sceneIdx_ < 0) return;
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    int idx = centerPoi >= 0 ? centerPoi : selectedPoi_;
    if (idx < 0) {
        for (std::size_t i = 0; i < sc.pois.size(); ++i) {
            const int c = sc.pois[i].cat;
            if (c == 8 || c == 5 || c == 6) {
                idx = static_cast<int>(i);
                break;
            }
        }
    }
    if (idx >= 0 && idx < static_cast<int>(sc.pois.size())) showNearby(idx, cat);
}

void MainWindow::openRecommendForDemo() { showRecommend(); }

void MainWindow::openLoginForDemo(bool startRegister) { openLoginDialog(startRegister); }

void MainWindow::loginUserForDemo(int oneBased) {
    const int idx = oneBased - 1;
    if (idx < 0 || idx >= svc_.userCount()) return;
    currentUser_ = idx;
    recMask_ = -1;
    hidePanel();
    updateUserChip();
}

void MainWindow::applyScene(int index) {
    if (index < 0 || index >= svc_.sceneCount()) return;
    sceneIdx_ = index;
    if (sceneSearch_ && !sceneSearch_->text().isEmpty()) sceneSearch_->clear();
    selectedPoi_ = -1;
    routePoi_ = -1;
    navigating_ = false;
    filterCat_ = 0;

    const ds::SceneData& sc = svc_.scene(index);
    canvas_->setScene(&sc);
    canvas_->resetView();
    canvas_->setCategoryFilter(0);

    sceneBtn_->setLabelText(qs(sc.meta.name) + QStringLiteral(" ▾"));
    for (int i = 0; i < chips_.size(); ++i) chips_[i]->setChecked(i == 0);

    detail_->hide();
    routeCard_->hide();
    hidePanel();
    scenePanel_->hide();
    layersPanel_->hide();
    relayout();
}

// ---------------------------------------------------------------- 搜索

void MainWindow::onSearchChanged(const QString&) { hidePopovers(); }

void MainWindow::clearPanel() {
    while (QLayoutItem* it = panelLay_->takeAt(0)) {
        if (QWidget* w = it->widget()) w->deleteLater();
        delete it;
    }
}

void MainWindow::showPanelTitle(const QString& title) {
    auto* l = makeLabel(title, 12, theme::muted());
    l->setContentsMargins(12, 4, 12, 6);
    panelLay_->addWidget(l);
    l->show();  // 面板已显示时，新加的子控件需要显式 show，否则 adjustSize 会算成 0 高
}

void MainWindow::addResultRow(const QString& title, const QString& meta, const QColor& dot,
                              int poiIndex) {
    auto* row = new ResultRow(title, meta, dot, panel_);
    connect(row, &QAbstractButton::clicked, this, [this, poiIndex] { selectPoi(poiIndex); });
    panelLay_->addWidget(row);
    row->show();
}

void MainWindow::hidePanel() {
    panel_->hide();
}

void MainWindow::hidePopovers() {
    const QString q = search_->edit()->text().trimmed();
    if (!q.isEmpty() && sceneIdx_ >= 0) {
        // 有输入时：重新弹出搜索结果
        ds::Vector<int> ids;
        svc_.searchSort(sceneIdx_, q.toStdString(), filterCat_, searchSort_, 6, ids);
        clearPanel();
        if (ids.empty()) {
            showPanelTitle(QStringLiteral("没有找到匹配的地点"));
        } else {
            static const char* kSortShort[] = {"综合", "热度", "评分"};
            showPanelTitle(QStringLiteral("搜索 “%1” · %2")
                               .arg(q)
                               .arg(QString::fromUtf8(kSortShort[searchSort_])));
            const ds::SceneData& sc = svc_.scene(sceneIdx_);
            for (int i : ids) {
                const ds::Poi& p = sc.pois[static_cast<std::size_t>(i)];
                addResultRow(qs(p.name),
                             QString("%1 · ★ %2")
                                 .arg(qs(ds::AppService::catName(p.cat)))
                                 .arg(p.rating, 0, 'f', 1),
                             theme::catColor(p.cat), i);
            }
        }
        panel_->adjustSize();
        panel_->show();
        panel_->raise();
    } else {
        panel_->hide();
    }
    scenePanel_->hide();
    layersPanel_->hide();
}

// ---------------------------------------------------------------- 类别

void MainWindow::onFilterClicked(int cat) {
    filterCat_ = cat;
    for (int i = 0; i < chips_.size(); ++i) {
        chips_[i]->setChecked(chipCats_[i] == cat);
    }
    canvas_->setCategoryFilter(cat);
    if (selectedPoi_ >= 0 && sceneIdx_ >= 0) {
        const ds::SceneData& sc = svc_.scene(sceneIdx_);
        const ds::Poi& p = sc.pois[static_cast<std::size_t>(selectedPoi_)];
        if (cat != 0 && p.cat != cat) hideDetail();
    }
    hidePopovers();
}

// ---------------------------------------------------------------- POI 详情

void MainWindow::selectPoi(int index) {
    if (sceneIdx_ < 0) return;
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    if (index < 0 || index >= static_cast<int>(sc.pois.size())) return;

    selectedPoi_ = index;
    canvas_->setSelectedPoi(index);
    if (routePoi_ >= 0 && routePoi_ != index) clearRoute();
    if (!search_->edit()->text().isEmpty()) search_->edit()->clear();  // 收起搜索下拉

    const ds::Poi& p = sc.pois[static_cast<std::size_t>(index)];

    // 如果目标点落在卡片遮挡区，平移到安全区边缘（最小位移，避免整图跳动）
    const QPointF sp = canvas_->screenPos(p.x, p.y);
    const double cw = canvas_->width(), ch = canvas_->height();
    const double safeL = 430, safeT = 230;
    const double safeR = cw - 90, safeB = ch - 250;
    double fx = sp.x() / cw, fy = sp.y() / ch;
    bool needPan = false;
    if (sp.x() < safeL) { fx = (safeL + 24) / cw; needPan = true; }
    else if (sp.x() > safeR) { fx = (safeR - 24) / cw; needPan = true; }
    if (sp.y() < safeT) { fy = (safeT + 24) / ch; needPan = true; }
    else if (sp.y() > safeB) { fy = (safeB - 24) / ch; needPan = true; }
    if (needPan) canvas_->focusPoint(p.x, p.y, fx, fy);
    detailName_->setText(qs(p.name));
    detailMeta_->setText(poiMetaText(p));

    const ds::RouteResult r = svc_.route(sceneIdx_, sc.meta.startNode, p.nodeId, 0);
    if (r.ok) {
        detailDist_->setText(QString("距当前位置 %1 · 步行约 %2")
                                 .arg(fmtDist(r.length))
                                 .arg(fmtMinutes(r.time)));
    } else {
        detailDist_->setText(QStringLiteral("当前不可达"));
    }

    detail_->adjustSize();
    detail_->show();
    detail_->raise();
    hidePanel();
    scenePanel_->hide();
    layersPanel_->hide();
    relayout();
}

void MainWindow::hideDetail() {
    selectedPoi_ = -1;
    canvas_->setSelectedPoi(-1);
    detail_->hide();
}

void MainWindow::showNearby(int centerPoi, int cat) {
    if (sceneIdx_ < 0) return;
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    if (centerPoi < 0 || centerPoi >= static_cast<int>(sc.pois.size())) return;
    const ds::Poi& poi = sc.pois[static_cast<std::size_t>(centerPoi)];
    if (poi.nodeId < 0) return;

    ds::Vector<ds::NearbyHit> hits;
    svc_.nearby(sceneIdx_, poi.nodeId, 300.0, 6, cat, hits);

    clearPanel();
    QString title = QStringLiteral("附近设施 · 300 米内");
    if (cat != 0) title += QStringLiteral(" · ") + qs(ds::AppService::catName(cat));
    showPanelTitle(title);

    // 类别选择 / 类别名输入（查找类别）
    auto* filterRow = new QWidget(panel_);
    filterRow->setStyleSheet("background:transparent;");
    auto* fl = new QHBoxLayout(filterRow);
    fl->setContentsMargins(12, 2, 12, 6);
    fl->setSpacing(6);
    fl->addWidget(makeLabel(QStringLiteral("类别"), 12, theme::muted()));
    auto* box = new QComboBox(filterRow);
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);
    box->setFixedHeight(30);
    box->setStyleSheet(
        "QComboBox{background:#F5F7FA;border:1px solid #E5E8EF;border-radius:8px;"
        "padding:2px 8px;font-size:12px;color:#1D2129;}"
        "QComboBox::drop-down{border:none;}"
        "QComboBox QAbstractItemView{background:#FFFFFF;selection-background-color:#E8F1FF;}");
    box->addItem(QStringLiteral("全部"), 0);
    for (int c = 1; c <= 22; ++c) box->addItem(qs(ds::AppService::catName(c)), c);
    const int initial = box->findData(cat);
    if (initial >= 0) box->setCurrentIndex(initial);
    fl->addWidget(box);
    fl->addStretch();
    panelLay_->addWidget(filterRow);
    filterRow->show();

    const int center = centerPoi;
    connect(box, QOverload<int>::of(&QComboBox::activated), this, [this, center, box](int) {
        showNearby(center, box->currentData().toInt());
    });
    connect(box->lineEdit(), &QLineEdit::returnPressed, this, [this, center, box]() {
        const int c = ds::AppService::categoryForName(box->currentText().trimmed().toStdString());
        showNearby(center, c);
    });

    if (hits.empty()) {
        auto* empty = makeLabel(QStringLiteral("300 米内没有找到符合条件的设施"), 12, theme::muted());
        empty->setContentsMargins(12, 8, 12, 10);
        panelLay_->addWidget(empty);
        empty->show();
    } else {
        for (const ds::NearbyHit& h : hits) {
            const ds::Poi& p = sc.pois[static_cast<std::size_t>(h.poi)];
            addResultRow(qs(p.name), QString("%1 · %2")
                                         .arg(qs(ds::AppService::catName(p.cat)))
                                         .arg(fmtDist(h.dist)),
                         theme::catColor(p.cat), h.poi);
        }
    }

    panel_->adjustSize();
    panel_->show();
    panel_->raise();
    relayout();
}

void MainWindow::showRecommend() {
    if (sceneIdx_ < 0) return;
    if (recMask_ < 0) {
        recMask_ = (currentUser_ >= 0 && currentUser_ < svc_.userCount())
                       ? svc_.user(currentUser_).interests
                       : 0;
    }

    ds::Vector<int> ids;
    svc_.recommendByMask(sceneIdx_, recMask_, filterCat_, 10, ids);
    const ds::SceneData& sc = svc_.scene(sceneIdx_);

    clearPanel();
    QString title = QStringLiteral("为你推荐");
    if (currentUser_ >= 0 && currentUser_ < svc_.userCount()) {
        title += QStringLiteral(" · ") + qs(svc_.user(currentUser_).name);
    }
    title += QStringLiteral(" · Top 10");
    if (filterCat_ != 0) title += QStringLiteral(" · ") + qs(ds::AppService::catName(filterCat_));
    if (recMask_ == 0) title += QStringLiteral(" · 全部");
    showPanelTitle(title);

    // 兴趣多选（4 列 × 2 行）
    auto* filterBox = new QWidget(panel_);
    filterBox->setStyleSheet("background:transparent;");
    auto* fv = new QVBoxLayout(filterBox);
    fv->setContentsMargins(12, 2, 12, 6);
    fv->setSpacing(4);
    fv->addWidget(makeLabel(QStringLiteral("兴趣（可多选）"), 11, theme::muted()));
    auto* grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(6);
    for (int bit = 0; bit < ds::kInterestCount; ++bit) {
        auto* chip = new ChipButton(qs(ds::interestName(bit)), filterBox);
        chip->setChecked((recMask_ & (1 << bit)) != 0);
        connect(chip, &QAbstractButton::clicked, this, [this, bit] {
            recMask_ ^= (1 << bit);
            showRecommend();
        });
        grid->addWidget(chip, bit / 4, bit % 4);
    }
    fv->addLayout(grid);
    panelLay_->addWidget(filterBox);
    filterBox->show();

    if (ids.empty()) {
        auto* empty = makeLabel(QStringLiteral("当前兴趣和类别下没有可推荐的地点，试试多选几个兴趣"), 12,
                                theme::muted());
        empty->setContentsMargins(12, 8, 12, 10);
        panelLay_->addWidget(empty);
        empty->show();
    } else {
        for (int i : ids) {
            const ds::Poi& p = sc.pois[static_cast<std::size_t>(i)];
            addResultRow(qs(p.name), poiMetaText(p), theme::catColor(p.cat), i);
        }
    }

    panel_->adjustSize();
    panel_->show();
    panel_->raise();
    relayout();
    scenePanel_->hide();
    layersPanel_->hide();
}

void MainWindow::openLoginDialog(bool startRegister) {
    LoginDialog dlg(&svc_, currentUser_, startRegister, this);
    if (dlg.exec() == QDialog::Accepted && dlg.changed()) {
        currentUser_ = dlg.selectedUser();
        recMask_ = -1;
        updateUserChip();
        hidePanel();
        scenePanel_->hide();
        layersPanel_->hide();
        if (currentUser_ >= 0 && currentUser_ < svc_.userCount()) {
            const QString name = qs(svc_.user(currentUser_).name);
            if (dlg.registered()) {
                showToast(QStringLiteral("注册成功，已登录：%1").arg(name));
            } else {
                showToast(QStringLiteral("已登录：%1").arg(name));
            }
        } else {
            showToast(QStringLiteral("已退出登录"));
        }
    }
}

void MainWindow::updateUserChip() {
    if (!userBtn_) return;
    if (currentUser_ >= 0 && currentUser_ < svc_.userCount()) {
        const ds::User& u = svc_.user(currentUser_);
        userBtn_->setLabelText(qs(u.name) + QStringLiteral(" ▾"));
        userBtn_->setToolTip(QString("当前用户：%1（%2）；点击切换 / 退出")
                                 .arg(qs(u.name))
                                 .arg(qs(u.role)));
    } else {
        userBtn_->setLabelText(QStringLiteral("未登录 ▾"));
        userBtn_->setToolTip(QStringLiteral("点击登录 / 注册"));
    }
    relayout();
}

// ---------------------------------------------------------------- 路线

void MainWindow::requestRoute(int poiIndex) {
    if (sceneIdx_ < 0) return;
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    if (poiIndex < 0 || poiIndex >= static_cast<int>(sc.pois.size())) return;
    routePoi_ = poiIndex;
    routeCard_->show();
    routeCard_->raise();
    applyMode(mode_);
    relayout();
}

void MainWindow::applyMode(int mode) {
    if (mode < 0 || mode > 3) mode = 0;
    mode_ = mode;
    for (int i = 0; i < 4; ++i) modeBtns_[i]->setChecked(i == mode);
    if (routePoi_ < 0 || sceneIdx_ < 0) return;

    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    const ds::Poi& target = sc.pois[static_cast<std::size_t>(routePoi_)];
    const ds::RouteResult r =
        svc_.routeTime(sceneIdx_, sc.meta.startNode, target.nodeId, mode, departSlice_);

    const QString label = QString("出发 %1 · %2 · 我的位置 → %3")
                              .arg(timeOfSlice(departSlice_))
                              .arg(qs(ds::AppService::modeName(mode)))
                              .arg(qs(target.name));
    if (!r.ok) {
        routeStat_->setText(QStringLiteral("该方式暂不可达"));
        routeSub_->setText(label);
        routeDetail_->clear();
        canvas_->clearRoute();
        routeCard_->adjustSize();
        relayout();
        return;
    }

    ds::Vector<unsigned char> modes;
    modes.reserve(r.segments.size());
    for (const ds::RouteSegment& seg : r.segments) modes.push_back(seg.mode);
    if (modes.size() + 1 != r.nodes.size()) modes.clear();
    canvas_->setRoute(r.nodes, modes);
    canvas_->focusRoute(r.nodes);
    routeStat_->setText(QString("%1 · %2").arg(fmtDist(r.length)).arg(fmtMinutes(r.time)));
    routeSub_->setText(label);

    // 把连续同方式的路段聚合为“分段”，用于路线卡展示逐段拥挤度与方式序列
    struct Leg {
        unsigned char mode = 0;
        double len = 0.0;
        double time = 0.0;
        double congWeighted = 0.0;
        double minCong = 1e9;
        double maxCong = -1.0;
    };
    ds::Vector<Leg> legs;
    for (const ds::RouteSegment& seg : r.segments) {
        if (legs.empty() || legs.back().mode != seg.mode) {
            Leg l;
            l.mode = seg.mode;
            legs.push_back(l);
        }
        Leg& l = legs.back();
        l.len += seg.len;
        l.time += seg.time;
        l.congWeighted += seg.cong * seg.time;
        if (seg.cong < l.minCong) l.minCong = seg.cong;
        if (seg.cong > l.maxCong) l.maxCong = seg.cong;
    }
    QString detail;
    if (!legs.empty()) {
        if (legs.size() == 1) {
            const Leg& l = legs.front();
            const double avg = l.time > 1e-9 ? l.congWeighted / l.time : l.maxCong;
            if (l.maxCong - l.minCong < 0.005) {
                detail = QString("逐段：%1 %2（均 %3）")
                             .arg(segModeName(l.mode))
                             .arg(avg, 0, 'f', 2)
                             .arg(avg, 0, 'f', 2);
            } else {
                detail = QString("逐段：%1 %2–%3（均 %4）")
                             .arg(segModeName(l.mode))
                             .arg(l.minCong, 0, 'f', 2)
                             .arg(l.maxCong, 0, 'f', 2)
                             .arg(avg, 0, 'f', 2);
            }
        } else {
            QString seq;
            for (const Leg& l : legs) {
                const double avg = l.time > 1e-9 ? l.congWeighted / l.time : l.maxCong;
                if (!seq.isEmpty()) seq += QStringLiteral(" → ");
                seq += QString("%1 %2").arg(segModeName(l.mode)).arg(avg, 0, 'f', 2);
            }
            detail = QStringLiteral("逐段：") + seq;
        }
        if (r.transferTime > 0.5) {
            detail += QString(" · 换乘约 %1 秒").arg(qRound(r.transferTime));
        }
    }
    routeDetail_->setText(detail);
    routeCard_->adjustSize();
    relayout();
}

void MainWindow::clearRoute() {
    routePoi_ = -1;
    navigating_ = false;
    canvas_->clearRoute();
    routeCard_->hide();
}

// ---------------------------------------------------------------- 弹层

void MainWindow::fillSceneMenu() {
    while (QLayoutItem* it = sceneLay_->takeAt(0)) {
        if (QWidget* w = it->widget()) w->deleteLater();
        delete it;
    }
    const QString filter = sceneSearch_ ? sceneSearch_->text().trimmed() : QString();
    int shown = 0;
    for (int i = 0; i < svc_.sceneCount(); ++i) {
        const ds::SceneData& sc = svc_.scene(i);
        const QString name = qs(sc.meta.name);
        const QString type = qs(sc.meta.type);
        if (!filter.isEmpty() && !name.contains(filter, Qt::CaseInsensitive) &&
            !type.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        auto* row = new ResultRow(name, type,
                                  i == sceneIdx_ ? theme::accent() : QColor(0, 0, 0, 0),
                                  sceneList_);
        const int idx = i;
        connect(row, &QAbstractButton::clicked, this, [this, idx] {
            scenePanel_->hide();
            applyScene(idx);
        });
        sceneLay_->addWidget(row);
        ++shown;
    }
    if (shown == 0) {
        auto* empty = new QLabel(QStringLiteral("没有找到匹配的场景"), sceneList_);
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet(
            "QLabel{color:#86909C;font-size:12px;padding:18px 0;background:transparent;}");
        sceneLay_->addWidget(empty);
    }
}

void MainWindow::showSceneMenu() {
    fillSceneMenu();
    scenePanel_->show();
    scenePanel_->raise();
    layersPanel_->hide();
    if (sceneSearch_) {
        sceneSearch_->setFocus();
        sceneSearch_->selectAll();
    }
}

void MainWindow::showLayersPanel() {
    layersPanel_->adjustSize();
    layersPanel_->show();
    layersPanel_->raise();
    scenePanel_->hide();
}

// ---------------------------------------------------------------- 提示

void MainWindow::showToast(const QString& text) {
    toast_->setText(text);
    toast_->adjustSize();
    relayout();
    toast_->show();
    toast_->raise();
    toastTimer_->start(2200);
}

// ---------------------------------------------------------------- 演示

void MainWindow::runDemo() {
    if (sceneIdx_ < 0) return;
    const ds::SceneData& sc = svc_.scene(sceneIdx_);

    // 选“景点/教学楼/图书馆”里路线长度最接近 target 的一栋：既不太近（一眼看完），
    // 也不太远（湖心岛那种要绕 6 公里）。找不到就退而求其次。
    auto pickClosest = [&](double target, bool landmarkOnly, int& outIdx, double& outLen) {
        outIdx = -1;
        outLen = 0.0;
        double bestDiff = 1e18;
        for (std::size_t i = 0; i < sc.pois.size(); ++i) {
            const ds::Poi& p = sc.pois[i];
            if (p.w <= 0.f && p.footprint.empty()) continue;
            if (landmarkOnly && !(p.cat == 1 || p.cat == 2 || p.cat == 9)) continue;
            const ds::RouteResult r = svc_.route(sceneIdx_, sc.meta.startNode, p.nodeId, 0);
            if (!r.ok) continue;
            const double diff = std::fabs(r.length - target);
            if (diff < bestDiff) {
                bestDiff = diff;
                outIdx = static_cast<int>(i);
                outLen = r.length;
            }
        }
    };

    int best = -1;
    double bestLen = 0.0;
    pickClosest(1200.0, true, best, bestLen);
    if (best < 0) pickClosest(1200.0, false, best, bestLen);
    if (best < 0 && !sc.pois.empty()) best = 0;
    if (best >= 0) {
        selectPoi(best);
        requestRoute(best);
    }
}

}  // namespace ui
