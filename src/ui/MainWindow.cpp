#include "ui/MainWindow.h"

#include <algorithm>
#include <cmath>

#include <QAbstractItemView>
#include <QAbstractItemModel>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QModelIndex>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QTimer>
#include <QVariant>
#include <QVBoxLayout>
#include "ui/LoginDialog.h"
#include "ui/MapCanvas.h"
#include "ui/AigcDialog.h"
#include "ui/AssistantDialog.h"
#include "ui/WorldMapDialog.h"
#include "ui/DiaryDialog.h"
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
    "QPushButton{background:#3478F6;color:#FFFFFF;border:none;border-radius:10px;"
    "padding:0 16px;font-size:13px;font-weight:bold;}"
    "QPushButton:hover{background:#2F6FE8;}"
    "QPushButton:pressed{background:#245CC9;}";

const char* kGhostQss =
    "QPushButton{background:#F3F3F1;color:#242424;border:none;border-radius:10px;"
    "padding:0 16px;font-size:13px;}"
    "QPushButton:hover{background:#EEEDEA;}";

const char* kSegQss =
    "QPushButton{background:#FAFAF9;color:#5F5F5D;border:none;border-radius:9px;"
    "padding:0 10px;font-size:12px;}"
    "QPushButton:hover{background:#EEEDEA;}"
    "QPushButton:checked{background:#EAF2FF;color:#3478F6;font-weight:bold;}";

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
    brand_->setFixedSize(146, 44);
    auto* bl = new QHBoxLayout(brand_);
    bl->setContentsMargins(10, 0, 10, 0);
    bl->setSpacing(7);
    auto* logo = new QLabel(brand_);
    logo->setPixmap(logoPixmap(28));
    logo->setFixedSize(28, 28);
    bl->addWidget(logo);
    auto* bt = new QVBoxLayout();
    bt->setContentsMargins(0, 0, 0, 0);
    bt->setSpacing(0);
    bt->addWidget(makeLabel(QStringLiteral("行迹"), 15, theme::ink(), true));
    bt->addWidget(makeLabel(QStringLiteral("TrailWise"), 9, theme::muted(), false));
    bl->addLayout(bt);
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

    // ---- 多点闭环入口（F8）
    tourBtn_ = new ChipButton(QStringLiteral("多点"), host_);
    tourBtn_->setCheckable(true);
    tourBtn_->setFixedHeight(32);
    tourBtn_->setToolTip(QStringLiteral("多点闭环：在图上多选目标并规划最省时的闭环顺序"));
    applyShadow(tourBtn_, 16, 4, 20);
    connect(tourBtn_, &QAbstractButton::clicked, this, [this] {
        if (!tourBtn_->isChecked() && !tourTargets_.empty()) {
            const int answer = QMessageBox::question(
                this, QStringLiteral("退出多点闭环"),
                QString("已选 %1 个地点，退出会清空，继续吗？").arg(static_cast<int>(tourTargets_.size())),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer != QMessageBox::Yes) {
                const bool blocked = tourBtn_->blockSignals(true);
                tourBtn_->setChecked(true);
                tourBtn_->blockSignals(blocked);
                return;
            }
        }
        setTourMode(tourBtn_->isChecked());
    });

    // ---- 日记入口（F10–F14 / AIGC）
    diaryBtn_ = new ChipButton(QStringLiteral("日记"), host_);
    diaryBtn_->setCheckable(false);
    diaryBtn_->setFixedHeight(32);
    diaryBtn_->setToolTip(QStringLiteral("旅游日记：浏览、评分、搜索、推荐、生成旅游动画"));
    applyShadow(diaryBtn_, 16, 4, 20);
    connect(diaryBtn_, &QAbstractButton::clicked, this, [this] { openDiaryForDemo(); });

    // ---- 一句话路线助手（提高项：自然语言 → 场景/方式/时间/路线）
    assistantBtn_ = new ChipButton(QStringLiteral("小助手"), host_);
    assistantBtn_->setCheckable(false);
    assistantBtn_->setFixedHeight(32);
    assistantBtn_->setToolTip(QStringLiteral("一句话规划路线：说出去哪儿、怎么去、几点出发"));
    applyShadow(assistantBtn_, 16, 4, 20);
    connect(assistantBtn_, &QAbstractButton::clicked, this, [this] { openAssistantForDemo(); });

    // ---- 离线北京大地图：210 个场景 + 跨场景路线
    worldBtn_ = new ChipButton(QStringLiteral("跨场景导航"), host_);
    worldBtn_->setCheckable(false);
    worldBtn_->setFixedHeight(32);
    worldBtn_->setToolTip(QStringLiteral("离线北京大地图：选起终点，跨场景路线（205 个场景入图，5 个远郊点只展示）"));
    applyShadow(worldBtn_, 16, 4, 20);
    connect(worldBtn_, &QAbstractButton::clicked, this, [this] { openWorldMapForDemo(); });

    // ---- 左侧探索栏（Apple Maps / Codex 式目的地列表 + 快捷入口）
    exploreCard_ = new Card(host_);
    exploreCard_->setFixedWidth(232);
    exploreCard_->setStyleSheet(
        "#Card{background:rgba(243,243,241,0.96);border:1px solid #E8E8E6;border-radius:20px;}");
    auto* ex = new QVBoxLayout(exploreCard_);
    ex->setContentsMargins(14, 15, 12, 12);
    ex->setSpacing(4);
    ex->addWidget(makeLabel(QStringLiteral("探索北京"), 19, theme::ink(), true));
    ex->addWidget(makeLabel(QStringLiteral("210 个真实场景 · 离线可用"), 11, theme::muted(), false));
    ex->addSpacing(8);
    ex->addWidget(makeLabel(QStringLiteral("推荐目的地"), 11, theme::ink2(), true));
    const QString destQss = QStringLiteral(
        "QPushButton{background:transparent;border:none;border-radius:10px;padding:8px 11px;"
        "text-align:left;font-size:13px;color:#242424;}"
        "QPushButton:hover{background:#EAF2FF;color:#3478F6;}"
        "QPushButton:pressed{background:#DCE9FF;}");
    const struct { int id; const char* name; const char* type; } kDest[] = {
        {1, "颐和园", "景区"}, {36, "北京大学", "校园"}, {71, "天坛公园", "景区"},
        {106, "清华大学", "校园"}, {3, "奥林匹克森林公园", "景区"},
        {141, "北海公园", "景区"}, {2, "景山公园", "景区"}, {142, "圆明园", "景区"},
    };
    for (const auto& d : kDest) {
        auto* b = new QPushButton(QStringLiteral("%1  ·  %2")
                                      .arg(QString::fromUtf8(d.name), QString::fromUtf8(d.type)), exploreCard_);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(destQss);
        b->setFixedHeight(35);
        const int id = d.id;
        connect(b, &QPushButton::clicked, this, [this, id] { switchScene(id - 1); });
        ex->addWidget(b);
    }
    auto* sep = new QFrame(exploreCard_);
    sep->setFixedHeight(1);
    sep->setStyleSheet(QStringLiteral("background:#E3E2DE;border:none;margin-top:4px;margin-bottom:4px;"));
    ex->addWidget(sep);
    auto* allBtn = new QPushButton(QStringLiteral("全部 210 个场景  →"), exploreCard_);
    allBtn->setCursor(Qt::PointingHandCursor);
    allBtn->setStyleSheet(destQss);
    allBtn->setFixedHeight(35);
    connect(allBtn, &QPushButton::clicked, this, [this] { showSceneMenu(); });
    ex->addWidget(allBtn);
    ex->addStretch(1);
    auto* aiHint = new QPushButton(QStringLiteral("小助手 · 一句话规划  →"), exploreCard_);
    aiHint->setCursor(Qt::PointingHandCursor);
    aiHint->setStyleSheet(
        "QPushButton{background:#FFFFFF;border:1px solid #E8E8E6;border-radius:12px;padding:9px 11px;"
        "text-align:left;font-size:12px;color:#3478F6;font-weight:bold;}"
        "QPushButton:hover{background:#EAF2FF;border-color:#B9D3F5;}");
    connect(aiHint, &QPushButton::clicked, this, [this] { openAssistantForDemo(); });
    ex->addWidget(aiHint);
    ex->addWidget(makeLabel(QStringLiteral("真实 OSM 路网 · 本机离线数据"), 10, theme::muted(), false));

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
    detailGoBtn_ = new QPushButton(QStringLiteral("到这里"), detail_);
    detailGoBtn_->setStyleSheet(kPrimaryQss);
    detailGoBtn_->setFixedHeight(34);
    detailGoBtn_->setCursor(Qt::PointingHandCursor);
    connect(detailGoBtn_, &QPushButton::clicked, this, [this] {
        if (selectedPoi_ < 0 || sceneIdx_ < 0) return;
        if (svc_.scene(sceneIdx_).meta.type == "大地图") {
            // 大地图 POI 与场景列表一一对应（第 i 个入口就是第 i 个场景）。
            if (selectedPoi_ < svc_.sceneCount() - 1) applyScene(selectedPoi_);
            return;
        }
        requestRoute(selectedPoi_);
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
    dBtns->addWidget(detailGoBtn_, 1);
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
        "QComboBox{background:#FAFAF9;border:1px solid #E8E8E6;border-radius:8px;"
        "padding:2px 8px;font-size:12px;color:#242424;}"
        "QComboBox::drop-down{border:none;}"
        "QComboBox QAbstractItemView{background:#FFFFFF;selection-background-color:#EAF2FF;}");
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
    auto* bNav = new QPushButton(QStringLiteral("查看高亮路线"), routeCard_);
    bNav->setToolTip(QStringLiteral("仅在地图上高亮路线，不提供实时定位或逐向导航"));
    bNav->setStyleSheet(kPrimaryQss);
    bNav->setFixedHeight(36);
    bNav->setCursor(Qt::PointingHandCursor);
    connect(bNav, &QPushButton::clicked, this, [this] {
        if (routePoi_ < 0 || sceneIdx_ < 0) return;
        const ds::SceneData& sc = svc_.scene(sceneIdx_);
        showToast(QStringLiteral("已高亮路线 · 前往 %1")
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

    // ---- 多点闭环卡（F8）
    tourCard_ = new Card(host_);
    tourCard_->setFixedWidth(560);
    auto* tl = new QVBoxLayout(tourCard_);
    tl->setContentsMargins(18, 12, 14, 14);
    tl->setSpacing(8);

    auto* tTop = new QHBoxLayout();
    tTop->addWidget(makeLabel(QStringLiteral("多点闭环"), 13, theme::muted()));
    tTop->addStretch();
    auto* tClose = new IconButton(Icon::Close, tourCard_);
    tClose->setFixedSize(26, 26);
    tClose->setStyleSheet("background:transparent;border:none;");
    tClose->setGraphicsEffect(nullptr);
    connect(tClose, &QAbstractButton::clicked, this, [this] { setTourMode(false); });
    tTop->addWidget(tClose);
    tl->addLayout(tTop);

    tourHint_ = makeLabel(QString(), 12, theme::muted());
    tourHint_->setWordWrap(true);
    tl->addWidget(tourHint_);

    tourList_ = new QListWidget(tourCard_);
    tourList_->setFixedHeight(144);
    tourList_->setSelectionMode(QAbstractItemView::SingleSelection);
    tourList_->setDragDropMode(QAbstractItemView::InternalMove);
    tourList_->setDefaultDropAction(Qt::MoveAction);
    tourList_->setDragEnabled(true);
    tourList_->setAcceptDrops(true);
    tourList_->setDropIndicatorShown(true);
    tourList_->setWordWrap(true);
    tourList_->setStyleSheet(
        "QListWidget{background:#FFFFFF;border:1px solid #E8E8E6;border-radius:9px;"
        "padding:4px;font-size:13px;color:#242424;}"
        "QListWidget::item{padding:6px 8px;border-radius:6px;}"
        "QListWidget::item:hover{background:#FAFAF9;}"
        "QListWidget::item:selected{background:#EAF2FF;color:#3478F6;}");
    connect(tourList_, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem* item) {
                if (!item) return;
                tourList_->setCurrentItem(item);
                removeSelectedTourTarget();
            });
    connect(tourList_->model(), &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex&, int, int, const QModelIndex&, int) {
                syncTourTargetsFromList();
                markTourStale();
                if (canvas_) canvas_->setTourTargets(tourTargets_);
                updateTourHint();
                tourCard_->adjustSize();
                relayout();
            });
    tl->addWidget(tourList_);

    const char* kComboQss =
        "QComboBox{background:#FAFAF9;border:1px solid #E8E8E6;border-radius:8px;"
        "padding:2px 8px;font-size:12px;color:#242424;}"
        "QComboBox::drop-down{border:none;}"
        "QComboBox QAbstractItemView{background:#FFFFFF;selection-background-color:#EAF2FF;}";

    auto* tRow1 = new QHBoxLayout();
    tRow1->setSpacing(6);
    tRow1->addWidget(makeLabel(QStringLiteral("算法"), 12, theme::muted()));
    tourAlgoBox_ = new QComboBox(tourCard_);
    tourAlgoBox_->addItem(QStringLiteral("自动（按规模）"));
    tourAlgoBox_->addItem(QStringLiteral("全排列（≤8）"));
    tourAlgoBox_->addItem(QStringLiteral("Held-Karp（≤14）"));
    tourAlgoBox_->addItem(QStringLiteral("分支限界（≤18）"));
    tourAlgoBox_->addItem(QStringLiteral("最近邻+2-opt"));
    tourAlgoBox_->setFixedHeight(30);
    tourAlgoBox_->setStyleSheet(kComboQss);
    tourAlgoBox_->setVisible(false);
    tourAlgoBox_->setToolTip(QStringLiteral("高级算法：自动按规模选择精确/近似求解；普通使用保持“自动”即可"));
    tRow1->addWidget(tourAlgoBox_, 1);
    auto* advBtn = new QPushButton(QStringLiteral("高级算法 ▾"), tourCard_);
    advBtn->setStyleSheet(kGhostQss);
    advBtn->setFixedHeight(30);
    advBtn->setCursor(Qt::PointingHandCursor);
    connect(advBtn, &QPushButton::clicked, this, [this, advBtn] {
        const bool show = tourAlgoBox_->isHidden();
        tourAlgoBox_->setVisible(show);
        advBtn->setText(show ? QStringLiteral("收起算法 ▴") : QStringLiteral("高级算法 ▾"));
        tourCard_->adjustSize();
        relayout();
    });
    tRow1->addWidget(advBtn, 0);
    tRow1->addWidget(makeLabel(QStringLiteral("方式"), 12, theme::muted()));
    tourModeBox_ = new QComboBox(tourCard_);
    const char* kTourModes[] = {"步行", "自行车", "电瓶车", "混合"};
    for (int i = 0; i < 4; ++i) tourModeBox_->addItem(QString::fromUtf8(kTourModes[i]));
    tourModeBox_->setFixedHeight(30);
    tourModeBox_->setStyleSheet(kComboQss);
    tRow1->addWidget(tourModeBox_, 0);
    tl->addLayout(tRow1);

    auto* tRow2 = new QHBoxLayout();
    tRow2->setSpacing(6);
    tRow2->addWidget(makeLabel(QStringLiteral("出发"), 12, theme::muted()));
    tourDepartBox_ = new QComboBox(tourCard_);
    for (int s = 0; s < 96; ++s) {
        const int mins = s * 15;
        tourDepartBox_->addItem(QString("%1:%2")
                                    .arg(mins / 60, 2, 10, QChar('0'))
                                    .arg(mins % 60, 2, 10, QChar('0')),
                                s);
    }
    tourDepartBox_->setCurrentIndex(32);
    tourDepartBox_->setFixedHeight(30);
    tourDepartBox_->setStyleSheet(kComboQss);
    tRow2->addWidget(tourDepartBox_);
    tRow2->addStretch();
    auto* tRemove = new QPushButton(QStringLiteral("移除"), tourCard_);
    tRemove->setStyleSheet(kGhostQss);
    tRemove->setFixedHeight(32);
    tRemove->setCursor(Qt::PointingHandCursor);
    connect(tRemove, &QPushButton::clicked, this, [this] { removeSelectedTourTarget(); });
    tRow2->addWidget(tRemove);
    auto* tClearBtn = new QPushButton(QStringLiteral("清空"), tourCard_);
    tClearBtn->setStyleSheet(kGhostQss);
    tClearBtn->setFixedHeight(32);
    tClearBtn->setCursor(Qt::PointingHandCursor);
    connect(tClearBtn, &QPushButton::clicked, this, [this] {
        if (!tourTargets_.empty()) {
            const int answer = QMessageBox::question(
                this, QStringLiteral("清空多点目标"),
                QString("已选 %1 个地点，清空后需要重新选择，继续吗？").arg(static_cast<int>(tourTargets_.size())),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (answer != QMessageBox::Yes) return;
        }
        tourTargets_.clear();
        rebuildTourList();
        clearTourPlan();
        canvas_->setTourTargets(tourTargets_);
        updateTourHint();
        tourCard_->adjustSize();
        relayout();
    });
    tRow2->addWidget(tClearBtn);
    auto* tPlan = new QPushButton(QStringLiteral("规划闭环"), tourCard_);
    tPlan->setStyleSheet(kPrimaryQss);
    tPlan->setFixedHeight(34);
    tPlan->setCursor(Qt::PointingHandCursor);
    connect(tPlan, &QPushButton::clicked, this, [this] { planTour(); });
    tRow2->addWidget(tPlan);
    tl->addLayout(tRow2);

    tourResult_ = makeLabel(QString(), 12, theme::ink2());
    tourResult_->setWordWrap(true);
    tl->addWidget(tourResult_);

    connect(tourAlgoBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { markTourStale(); });
    connect(tourModeBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { markTourStale(); });
    connect(tourDepartBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { markTourStale(); });

    tourCard_->hide();
    tourCard_->adjustSize();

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
        "QLineEdit{background:#FAFAF9;border:1px solid #E8E8E6;border-radius:8px;"
        "padding:6px 9px;font-size:12px;color:#242424;}"
        "QLineEdit:focus{border-color:#3478F6;background:#FFFFFF;}");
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
    if (tourBtn_) {
        const int tx = recommendBtn_ ? recommendBtn_->x() + recommendBtn_->width() + 8 : x + 8;
        tourBtn_->move(tx, chipY);
    }
    if (diaryBtn_) {
        const int dx = tourBtn_ ? tourBtn_->x() + tourBtn_->width() + 8 : x + 8;
        diaryBtn_->move(dx, chipY);
    }
    if (assistantBtn_) {
        const int ax = diaryBtn_ ? diaryBtn_->x() + diaryBtn_->width() + 8 : x + 8;
        assistantBtn_->move(ax, chipY);
    }
    if (worldBtn_) {
        const int wx = assistantBtn_ ? assistantBtn_->x() + assistantBtn_->width() + 8 : x + 8;
        worldBtn_->move(wx, chipY);
    }

    const int panelY = chipY + 32 + 10;
    if (exploreCard_) {
        exploreCard_->move(M, panelY);
        exploreCard_->setFixedHeight(std::max(320, s.height() - panelY - 24));
    }
    const int contentX = M + (exploreCard_ ? exploreCard_->width() + 12 : 0);
    panel_->move(contentX, panelY);
    detail_->move(contentX, panelY);

    routeCard_->move((s.width() - routeCard_->width()) / 2,
                     s.height() - routeCard_->height() - 22);
    if (tourCard_) {
        tourCard_->move((s.width() - tourCard_->width()) / 2,
                        s.height() - tourCard_->height() - 22);
    }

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
    int initial = 0;
    for (int i = 0; i < svc_.sceneCount(); ++i) {
        if (svc_.scene(i).meta.type == "大地图") {
            initial = i;
            break;
        }
    }
    applyScene(initial);
    return true;
}

void MainWindow::switchScene(int index) { applyScene(index); }

void MainWindow::setSearchText(const QString& text) { search_->edit()->setText(text); }

void MainWindow::setModeForDemo(int mode) {
    applyMode(mode);
    if (tourMode_ && tourModeBox_) {
        const int m = qBound(0, mode, 3);
        const bool blocked = tourModeBox_->blockSignals(true);
        tourModeBox_->setCurrentIndex(m);
        tourModeBox_->blockSignals(blocked);
        if (!tourTargets_.empty()) planTour();
    }
}

void MainWindow::setDepartForDemo(int departSlice) {
    const int s = ((departSlice % 96) + 96) % 96;
    departSlice_ = s;
    if (departBox_) {
        const bool blocked = departBox_->blockSignals(true);
        departBox_->setCurrentIndex(s);
        departBox_->blockSignals(blocked);
    }
    if (routePoi_ >= 0 && modeBtns_[0]) applyMode(mode_);
    if (tourMode_ && tourDepartBox_) {
        const bool blocked = tourDepartBox_->blockSignals(true);
        tourDepartBox_->setCurrentIndex(s);
        tourDepartBox_->blockSignals(blocked);
        if (!tourTargets_.empty()) planTour();
    }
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

void MainWindow::openTourForDemo(const QVector<int>& pois) {
    if (sceneIdx_ < 0) return;
    if (tourMode_) setTourMode(false);
    setTourMode(true);
    if (tourModeBox_) {
        const bool blocked = tourModeBox_->blockSignals(true);
        tourModeBox_->setCurrentIndex(qBound(0, mode_, 3));
        tourModeBox_->blockSignals(blocked);
    }
    if (tourDepartBox_) {
        const bool blocked = tourDepartBox_->blockSignals(true);
        tourDepartBox_->setCurrentIndex(qBound(0, departSlice_, 95));
        tourDepartBox_->blockSignals(blocked);
    }
    if (tourAlgoBox_) {
        const bool blocked = tourAlgoBox_->blockSignals(true);
        tourAlgoBox_->setCurrentIndex(0);
        tourAlgoBox_->blockSignals(blocked);
    }
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    if (!pois.isEmpty()) {
        for (int idx : pois) {
            if (idx >= 0 && idx < static_cast<int>(sc.pois.size()) && sc.pois[idx].nodeId >= 0) {
                toggleTourTarget(idx);
            }
        }
    } else {
        int added = 0;
        for (std::size_t i = 0; i < sc.pois.size() && added < 3; ++i) {
            if (sc.pois[i].cat == 1 && sc.pois[i].nodeId >= 0) {
                toggleTourTarget(static_cast<int>(i));
                ++added;
            }
        }
    }
    if (!tourTargets_.empty()) planTour();
}

void MainWindow::openDiaryForDemo(int mode, const QString& query, int diaryId) {
    if (sceneIdx_ < 0) return;
    const int sceneId = svc_.scene(sceneIdx_).meta.id;
    auto* dlg = new DiaryDialog(svc_, currentUser_, sceneId, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
    if (mode == 1 || (mode == 0 && !query.isEmpty())) {
        dlg->applySearch(0, query);
    } else if (mode == 2) {
        dlg->applySearch(1, query);
    } else if (mode == 3) {
        dlg->showRecommendForDemo();
    } else if (mode == 4) {
        dlg->showMyForDemo();
    }
    if (diaryId > 0) dlg->openDiaryForDemo(diaryId);
}

void MainWindow::openAigcForDemo(int diaryId) {
    if (diaryId <= 0) {
        ds::Vector<int> ids;
        svc_.listDiaries(ds::kDiaryByHeat, 1, ids);
        if (!ids.empty()) diaryId = ids[0];
    }
    if (diaryId <= 0 || !svc_.diaryById(diaryId)) return;
    auto* dlg = new AigcDialog(svc_, diaryId, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

void MainWindow::openAssistantForDemo(const QString& query) {
    if (sceneIdx_ < 0) return;
    // 大地图只包含入口 POI；没有点名场景时，小助手沿用颐和园（第 0 个内部场景）。
    int baseScene = sceneIdx_;
    if (svc_.scene(sceneIdx_).meta.type == "大地图") baseScene = 0;
    auto* dlg = new AssistantDialog(
        svc_, baseScene, departSlice_,
        [this](const ds::AssistantPlan& plan) { applyAssistantPlan(plan); }, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
    if (!query.isEmpty()) {
        dlg->setQuery(query);
        dlg->runQuery();
    }
}

void MainWindow::openWorldMapForDemo(int fromId, int toId) {
    auto* dlg = new WorldMapDialog(
        QString::fromStdString(svc_.dataDir()), fromId, toId,
        [this](int id) {
            if (id >= 1 && id <= svc_.sceneCount()) switchScene(id - 1);
        },
        this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

void MainWindow::applyAssistantPlan(const ds::AssistantPlan& plan) {
    if (!plan.ok || plan.sceneIndex < 0 || plan.sceneIndex >= svc_.sceneCount() ||
        plan.targets.empty()) {
        return;
    }
    if (plan.sceneIndex != sceneIdx_) switchScene(plan.sceneIndex);
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    clearRoute();
    if (plan.tour) {
        if (tourMode_) setTourMode(false);
        setTourMode(true);
        tourTargets_.clear();
        for (int t : plan.targets) {
            if (t < 0 || t >= static_cast<int>(sc.pois.size())) continue;
            if (sc.pois[static_cast<std::size_t>(t)].nodeId < 0) continue;
            bool exists = false;
            for (int cur : tourTargets_) {
                if (cur == t) {
                    exists = true;
                    break;
                }
            }
            if (!exists && static_cast<int>(tourTargets_.size()) < kMaxTourTargets) {
                tourTargets_.push_back(t);
            }
        }
        if (tourTargets_.empty()) {
            setTourMode(false);
            showToast(QStringLiteral("小助手没有找到可达的目标地点"));
            return;
        }
        if (tourModeBox_) {
            const bool blocked = tourModeBox_->blockSignals(true);
            tourModeBox_->setCurrentIndex(qBound(0, plan.mode, 3));
            tourModeBox_->blockSignals(blocked);
        }
        if (tourDepartBox_) {
            const bool blocked = tourDepartBox_->blockSignals(true);
            tourDepartBox_->setCurrentIndex(qBound(0, plan.departSlice, 95));
            tourDepartBox_->blockSignals(blocked);
        }
        if (tourAlgoBox_) tourAlgoBox_->setCurrentIndex(0);
        rebuildTourList();
        clearTourPlan();
        canvas_->setTourTargets(tourTargets_);
        updateTourHint();
        tourCard_->adjustSize();
        relayout();
        planTour();
        showToast(QStringLiteral("小助手已在地图上规划多点闭环"));
    } else {
        if (tourMode_) setTourMode(false);
        setDepartForDemo(plan.departSlice);
        setModeForDemo(plan.mode);
        int target = plan.targets[0];
        if (target < 0 || target >= static_cast<int>(sc.pois.size())) return;
        if (sc.pois[static_cast<std::size_t>(target)].nodeId < 0) {
            showToast(QStringLiteral("小助手找到的地点暂时没有吸附道路节点"));
            return;
        }
        selectPoi(target);
        requestRoute(target);
        showToast(QStringLiteral("小助手已在地图上打开路线"));
    }
}

void MainWindow::applyAssistantQueryForDemo(const QString& query) {
    if (sceneIdx_ < 0 || query.trimmed().isEmpty()) return;
    const ds::AssistantPlan p =
        ds::planRouteFromSentence(svc_, sceneIdx_, query.toStdString(), departSlice_);
    if (!p.ok) {
        showToast(QString::fromStdString(p.error));
        return;
    }
    applyAssistantPlan(p);
}

void MainWindow::openDiaryNewForDemo() {
    if (sceneIdx_ < 0) return;
    const int sceneId = svc_.scene(sceneIdx_).meta.id;
    auto* dlg = new DiaryDialog(svc_, currentUser_, sceneId, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
    dlg->openNewForDemo();
}

void MainWindow::applyScene(int index) {
    if (index < 0 || index >= svc_.sceneCount()) return;
    sceneIdx_ = index;
    if (sceneSearch_ && !sceneSearch_->text().isEmpty()) sceneSearch_->clear();
    selectedPoi_ = -1;
    routePoi_ = -1;
    navigating_ = false;
    filterCat_ = 0;
    tourMode_ = false;
    tourTargets_.clear();
    if (tourBtn_) {
        const bool blocked = tourBtn_->blockSignals(true);
        tourBtn_->setChecked(false);
        tourBtn_->blockSignals(blocked);
    }
    if (tourList_) tourList_->clear();
    if (tourResult_) tourResult_->clear();
    if (tourCard_) tourCard_->hide();

    const ds::SceneData& sc = svc_.scene(index);
    canvas_->setScene(&sc);
    canvas_->resetView();
    canvas_->setCategoryFilter(0);

    sceneBtn_->setLabelText(qs(sc.meta.name) + QStringLiteral(" ▾"));
    if (sc.meta.type == "大地图") {
        search_->edit()->setPlaceholderText(QStringLiteral("大地图只列景点入口：输入景点/大学名；进入景点后搜设施"));
    } else {
        search_->edit()->setPlaceholderText(
            QString("只搜「%1」：景点、教学楼、食堂、洗手间…").arg(qs(sc.meta.name)));
    }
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
            if (svc_.scene(sceneIdx_).meta.type == "大地图") {
                showPanelTitle(QStringLiteral("大地图只列景点入口；点“进入景点”后搜内部设施"));
            } else {
                showPanelTitle(QString("在「%1」没有找到匹配；切换场景再搜")
                                   .arg(qs(svc_.scene(sceneIdx_).meta.name)));
            }
        } else {
            static const char* kSortShort[] = {"综合", "热度", "评分"};
            showPanelTitle(QStringLiteral("搜索 “%1” · %2 · %3")
                               .arg(q)
                               .arg(QString::fromUtf8(kSortShort[searchSort_]))
                               .arg(qs(svc_.scene(sceneIdx_).meta.name)));
            const ds::SceneData& sc = svc_.scene(sceneIdx_);
            for (int i : ids) {
                const ds::Poi& p = sc.pois[static_cast<std::size_t>(i)];
                const ds::RouteResult rr =
                    svc_.routeTime(sceneIdx_, sc.meta.startNode, p.nodeId, 0, departSlice_);
                QString meta = QString("%1 · ★ %2")
                                   .arg(qs(ds::AppService::catName(p.cat)))
                                   .arg(p.rating, 0, 'f', 1);
                if (rr.ok) {
                    meta += QString(" · 距默认入口 %1 · 步行约%2")
                                .arg(fmtDist(rr.length), fmtMinutes(rr.time));
                } else {
                    meta += QStringLiteral(" · 暂不可达");
                }
                addResultRow(qs(p.name),
                             meta, theme::catColor(p.cat), i);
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
    if (tourMode_) {
        toggleTourTarget(index);
        return;
    }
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

    const bool worldView = sc.meta.type == "大地图";
    if (detailGoBtn_) {
        detailGoBtn_->setText(worldView ? QStringLiteral("进入景点") : QStringLiteral("到这里"));
        detailGoBtn_->setToolTip(worldView ? QStringLiteral("打开该景点的内部地图") : QString());
    }
    if (worldView) {
        detailDist_->setText(QStringLiteral("入口连通示意 · 点“进入景点”查看内部道路与路线"));
    } else {
        const ds::RouteResult r =
            svc_.routeTime(sceneIdx_, sc.meta.startNode, p.nodeId, 0, departSlice_);
        if (r.ok) {
            detailDist_->setText(QString("距默认入口 %1 · 当前时段步行约 %2")
                                     .arg(fmtDist(r.length))
                                     .arg(fmtMinutes(r.time)));
        } else {
            detailDist_->setText(QStringLiteral("当前不可达"));
        }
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
        "QComboBox{background:#FAFAF9;border:1px solid #E8E8E6;border-radius:8px;"
        "padding:2px 8px;font-size:12px;color:#242424;}"
        "QComboBox::drop-down{border:none;}"
        "QComboBox QAbstractItemView{background:#FFFFFF;selection-background-color:#EAF2FF;}");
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
    if (sc.meta.type == "大地图") {
        showPanelTitle(QStringLiteral("推荐 · 大地图"));
        auto* hint = makeLabel(
            QStringLiteral("大地图只列 210 个景点入口；请点入口 →「进入景点」后再使用兴趣推荐。"), 12,
            theme::muted());
        hint->setWordWrap(true);
        hint->setContentsMargins(12, 8, 12, 10);
        panelLay_->addWidget(hint);
        hint->show();
        panel_->adjustSize();
        panel_->show();
        panel_->raise();
        relayout();
        scenePanel_->hide();
        layersPanel_->hide();
        return;
    }
    const QString sceneName = qs(sc.meta.name);
    QString title = QStringLiteral("为你推荐 · ") + sceneName;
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
    auto* why = makeLabel(
        QStringLiteral("排序：命中兴趣优先，再按评分 + 热度；没有命中时会回退到全部兴趣。"), 11,
        theme::muted());
    why->setWordWrap(true);
    why->setContentsMargins(12, 0, 12, 6);
    panelLay_->addWidget(why);
    why->show();

    if (ids.empty()) {
        auto* empty = makeLabel(QString("当前兴趣和类别下在「%1」没有可推荐的地点，试试多选几个兴趣或换个场景")
                                    .arg(sceneName), 12,
                                theme::muted());
        empty->setContentsMargins(12, 8, 12, 10);
        panelLay_->addWidget(empty);
        empty->show();
    } else {
        for (int i : ids) {
            const ds::Poi& p = sc.pois[static_cast<std::size_t>(i)];
            QStringList matched;
            for (int b = 0; b < ds::kInterestCount; ++b) {
                if ((recMask_ & (1 << b)) != 0 && (p.tags & (1 << b)) != 0) {
                    matched << qs(ds::interestName(b));
                }
            }
            QString meta = poiMetaText(p);
            meta += matched.isEmpty() ? QStringLiteral(" · 全部兴趣")
                                      : QStringLiteral(" · 匹配：") + matched.join(QStringLiteral("/"));
            addResultRow(qs(p.name), meta, theme::catColor(p.cat), i);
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

    const QString label = QString("出发 %1 · %2 · 默认入口 → %3")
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
    routeStat_->setText(QString("%1 · 路上约 %2").arg(fmtDist(r.length)).arg(fmtMinutes(r.time)));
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
    auto congWord = [](double c) {
        if (c >= 0.9) return QStringLiteral("畅通");
        if (c >= 0.75) return QStringLiteral("较畅通");
        if (c >= 0.6) return QStringLiteral("一般");
        if (c >= 0.45) return QStringLiteral("较拥挤");
        return QStringLiteral("拥挤");
    };
    auto legText = [&congWord](const Leg& l) {
        const double avg = l.time > 1e-9 ? l.congWeighted / l.time : l.maxCong;
        return QString("%1 %2 · 约%3（%4）")
            .arg(segModeName(l.mode))
            .arg(fmtDist(l.len))
            .arg(fmtMinutes(l.time))
            .arg(congWord(avg));
    };
    QString detail;
    if (!legs.empty()) {
        if (legs.size() == 1) {
            detail = QStringLiteral("逐段：") + legText(legs.front());
        } else {
            QString seq;
            for (const Leg& l : legs) {
                if (!seq.isEmpty()) seq += QStringLiteral(" → ");
                seq += legText(l);
            }
            detail = QStringLiteral("逐段：") + seq;
        }
        if (r.transferTime > 0.5) {
            detail += QString(" · 换乘约 %1 分钟").arg(qMax(1, qRound(r.transferTime / 60.0)));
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

// ---------------------------------------------------------------- 多点闭环（F8）

void MainWindow::setTourMode(bool on) {
    if (!tourCard_ || !tourBtn_) return;
    if (on == tourMode_) {
        const bool blocked = tourBtn_->blockSignals(true);
        tourBtn_->setChecked(on);
        tourBtn_->blockSignals(blocked);
        return;
    }
    tourMode_ = on;
    {
        const bool blocked = tourBtn_->blockSignals(true);
        tourBtn_->setChecked(on);
        tourBtn_->blockSignals(blocked);
    }
    if (on) {
        hideDetail();
        hidePanel();
        if (scenePanel_) scenePanel_->hide();
        if (layersPanel_) layersPanel_->hide();
        clearRoute();
        tourTargets_.clear();
        rebuildTourList();
        clearTourPlan();
        updateTourHint();
        canvas_->setTourTargets(tourTargets_);
        tourCard_->show();
        tourCard_->raise();
        tourCard_->adjustSize();
    } else {
        clearTourPlan();
        tourTargets_.clear();
        canvas_->setTourTargets(tourTargets_);
        if (tourList_) tourList_->clear();
        if (tourResult_) tourResult_->clear();
        tourCard_->hide();
    }
    relayout();
}

void MainWindow::syncTourTargetsFromList() {
    if (!tourList_) return;
    ds::Vector<int> v;
    v.reserve(static_cast<std::size_t>(tourList_->count()));
    for (int i = 0; i < tourList_->count(); ++i) {
        const QVariant d = tourList_->item(i)->data(Qt::UserRole);
        if (d.isValid()) v.push_back(d.toInt());
    }
    tourTargets_ = v;
}

void MainWindow::rebuildTourList() {
    if (!tourList_) return;
    const bool blocked = tourList_->blockSignals(true);
    tourList_->clear();
    if (sceneIdx_ >= 0) {
        const ds::SceneData& sc = svc_.scene(sceneIdx_);
        for (int idx : tourTargets_) {
            if (idx < 0 || idx >= static_cast<int>(sc.pois.size())) continue;
            const ds::Poi& p = sc.pois[static_cast<std::size_t>(idx)];
            auto* item = new QListWidgetItem(
                QString("%1 · %2").arg(qs(p.name), qs(ds::AppService::catName(p.cat))),
                tourList_);
            item->setData(Qt::UserRole, idx);
            item->setToolTip(QStringLiteral("拖动可调整展示顺序；规划时会按路线时间自动重排；双击或点“移除”删除"));
        }
    }
    tourList_->blockSignals(blocked);
}

void MainWindow::updateTourHint() {
    if (!tourHint_) return;
    if (tourTargets_.empty()) {
        tourHint_->setText(QString("点击地图上的地点加入目标（再点一次取消）；规划时会按路线时间自动重排；最多 %1 个")
                               .arg(kMaxTourTargets));
    } else {
        tourHint_->setText(QString("已选 %1 / %2 · 点击地图可加入/取消；列表可拖动调整展示顺序，规划时自动重排")
                               .arg(static_cast<int>(tourTargets_.size()))
                               .arg(kMaxTourTargets));
    }
}

void MainWindow::toggleTourTarget(int poiIndex) {
    if (!tourMode_ || sceneIdx_ < 0) return;
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    if (poiIndex < 0 || poiIndex >= static_cast<int>(sc.pois.size())) return;
    syncTourTargetsFromList();
    int found = -1;
    for (std::size_t i = 0; i < tourTargets_.size(); ++i) {
        if (tourTargets_[i] == poiIndex) {
            found = static_cast<int>(i);
            break;
        }
    }
    if (found >= 0) {
        ds::Vector<int> next;
        next.reserve(tourTargets_.size() - 1);
        for (int i = 0; i < static_cast<int>(tourTargets_.size()); ++i) {
            if (i != found) next.push_back(tourTargets_[static_cast<std::size_t>(i)]);
        }
        tourTargets_ = next;
    } else {
        if (sc.pois[static_cast<std::size_t>(poiIndex)].nodeId < 0) {
            showToast(QStringLiteral("该地点没有吸附道路节点，无法规划"));
            return;
        }
        if (static_cast<int>(tourTargets_.size()) >= kMaxTourTargets) {
            showToast(QStringLiteral("最多选择 %1 个目标地点").arg(kMaxTourTargets));
            return;
        }
        tourTargets_.push_back(poiIndex);
    }
    rebuildTourList();
    markTourStale();
    canvas_->setTourTargets(tourTargets_);
    updateTourHint();
    tourCard_->adjustSize();
    relayout();
}

void MainWindow::removeSelectedTourTarget() {
    if (!tourList_) return;
    syncTourTargetsFromList();
    const int row = tourList_->currentRow();
    if (row < 0 || row >= static_cast<int>(tourTargets_.size())) {
        showToast(QStringLiteral("先在列表里点选要移除的地点"));
        return;
    }
    ds::Vector<int> next;
    next.reserve(tourTargets_.size() - 1);
    for (int i = 0; i < static_cast<int>(tourTargets_.size()); ++i) {
        if (i != row) next.push_back(tourTargets_[static_cast<std::size_t>(i)]);
    }
    tourTargets_ = next;
    rebuildTourList();
    markTourStale();
    canvas_->setTourTargets(tourTargets_);
    updateTourHint();
    tourCard_->adjustSize();
    relayout();
}

void MainWindow::clearTourPlan() {
    if (canvas_) canvas_->clearRoute();
    if (tourResult_) tourResult_->clear();
}

void MainWindow::markTourStale() {
    clearTourPlan();
    if (tourMode_ && tourResult_ && !tourTargets_.empty()) {
        tourResult_->setText(QStringLiteral("参数或目标已修改，请点击「规划闭环」重新计算。"));
        if (tourCard_) {
            tourCard_->adjustSize();
            relayout();
        }
    }
}

void MainWindow::planTour() {
    if (!tourMode_ || sceneIdx_ < 0 || !tourCard_) return;
    syncTourTargetsFromList();
    if (tourTargets_.empty()) {
        clearTourPlan();
        tourResult_->setText(QStringLiteral("请先在地图上点选至少一个目标地点"));
        tourCard_->adjustSize();
        relayout();
        return;
    }
    const ds::SceneData& sc = svc_.scene(sceneIdx_);
    const int mode = tourModeBox_ ? tourModeBox_->currentIndex() : 0;
    const int depart = tourDepartBox_ ? tourDepartBox_->currentIndex() : 32;
    const int algo = tourAlgoBox_ ? tourAlgoBox_->currentIndex() : 0;
    const ds::Vector<int> beforeOrder = tourTargets_;
    const ds::TourResult tr =
        svc_.tour(sceneIdx_, sc.meta.startNode, tourTargets_, mode, depart, algo);
    clearTourPlan();
    if (!tr.ok) {
        tourResult_->setText(QStringLiteral("规划失败：%1").arg(qs(tr.error)));
        tourCard_->adjustSize();
        relayout();
        return;
    }

    ds::Vector<unsigned char> modeBits;
    modeBits.reserve(tr.segments.size());
    for (const ds::RouteSegment& seg : tr.segments) modeBits.push_back(seg.mode);
    if (modeBits.size() + 1 != tr.nodes.size()) modeBits.clear();

    // 访问顺序即新的列表/地图编号顺序
    tourTargets_ = tr.order;
    rebuildTourList();
    canvas_->setTourTargets(tourTargets_);
    canvas_->setRoute(tr.nodes, modeBits);

    QString seq;
    for (int poi : tr.order) {
        if (poi < 0 || poi >= static_cast<int>(sc.pois.size())) continue;
        if (!seq.isEmpty()) seq += QStringLiteral(" → ");
        seq += qs(sc.pois[static_cast<std::size_t>(poi)].name);
    }
    QString gapText;
    if (tr.exact) {
        gapText = QStringLiteral("最优解");
    } else {
        gapText = QString("近似解（误差 ≤ %1%）").arg(tr.gap * 100.0, 0, 'f', 1);
    }
    QString text = QString("%1 · %2 · 路上约 %3 · %4\n访问顺序：%5 → 起点")
                       .arg(qs(ds::AppService::modeName(mode)))
                       .arg(fmtDist(tr.length))
                       .arg(fmtMinutes(tr.time))
                       .arg(gapText)
                       .arg(seq);
    bool reordered = beforeOrder.size() == tr.order.size();
    if (reordered) {
        for (std::size_t i = 0; i < tr.order.size(); ++i) {
            if (beforeOrder[i] != tr.order[i]) {
                reordered = false;
                break;
            }
        }
    }
    if (!reordered) text += QStringLiteral("\n已按路线时间重排访问顺序。");
    text += QStringLiteral("\n提示：预计时间为路上用时，不含游览/排队/休息。");
    if (tr.capped) text += QStringLiteral("\n已达到计算上限，返回当前最好解。");
    tourResult_->setText(text);
    updateTourHint();
    tourCard_->adjustSize();
    relayout();
    canvas_->focusRoute(tr.nodes, tourCard_->height() + 40.0);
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
            "QLabel{color:#8A8A88;font-size:12px;padding:18px 0;background:transparent;}");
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
