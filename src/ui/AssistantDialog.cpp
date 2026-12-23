#include "ui/AssistantDialog.h"

#include <cmath>
#include <utility>

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QString>
#include <QStringList>

#include "service/AppService.h"

namespace ui {
namespace {

QString distText(double meters) {
    if (meters >= 1000.0) return QString("%1 公里").arg(meters / 1000.0, 0, 'f', 1);
    return QString("%1 米").arg(qRound(meters));
}

QString minuteText(double seconds) {
    const int mins = static_cast<int>(std::ceil(seconds / 60.0));
    return mins <= 0 ? QStringLiteral("<1 分钟") : QString("%1 分钟").arg(mins);
}

QString joinNames(const ds::SceneData& sc, const ds::Vector<int>& ids) {
    QString out;
    for (int id : ids) {
        if (id < 0 || id >= static_cast<int>(sc.pois.size())) continue;
        if (!out.isEmpty()) out += QStringLiteral(" → ");
        out += QString::fromStdString(sc.pois[static_cast<std::size_t>(id)].name);
    }
    return out;
}

const char* kExampleQss =
    "QPushButton{background:#F2F6FF;color:#1D2129;border:1px solid #E5ECFB;border-radius:8px;"
    "padding:7px 11px;text-align:left;font-size:12px;}"
    "QPushButton:hover{background:#E8F1FF;border-color:#B9D3FF;color:#0E6AE8;}";

}  // namespace

AssistantDialog::AssistantDialog(const ds::AppService& svc, int currentScene, int defaultDepart,
                                 std::function<void(const ds::AssistantPlan&)> onApply,
                                 QWidget* parent)
    : QDialog(parent),
      svc_(svc),
      currentScene_(currentScene),
      defaultDepart_(defaultDepart),
      onApply_(std::move(onApply)) {
    setWindowTitle(QStringLiteral("行迹小助手 · 一句话规划路线"));
    setModal(false);
    resize(720, 590);
    buildUi();
}

void AssistantDialog::buildUi() {
    setStyleSheet(QStringLiteral("QDialog{background:#F4F6F9;}"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(26, 22, 26, 20);
    root->setSpacing(10);

    auto* title = new QLabel(QStringLiteral("行迹小助手"), this);
    title->setStyleSheet(QStringLiteral("font-size:22px;font-weight:bold;color:#1D2129;"));
    root->addWidget(title);

    auto* sub = new QLabel(
        QStringLiteral("把想法说成一句话，我来切场景、选交通方式和出发时间，并接上真实路网规划。"), this);
    sub->setWordWrap(true);
    sub->setStyleSheet(QStringLiteral("font-size:13px;color:#4E5969;"));
    root->addWidget(sub);

    auto* tip = new QLabel(QStringLiteral("可以这样说"), this);
    tip->setStyleSheet(QStringLiteral("font-size:12px;font-weight:bold;color:#86909C;margin-top:4px;"));
    root->addWidget(tip);

    const QStringList examples = {
        QStringLiteral("上午10点步行去颐和园佛香阁"),
        QStringLiteral("颐和园半日游，推荐三个必去景点"),
        QStringLiteral("骑车逛清华，找一家咖啡馆"),
    };
    for (const QString& text : examples) {
        auto* b = new QPushButton(text, this);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QString::fromUtf8(kExampleQss));
        b->setFixedHeight(33);
        connect(b, &QPushButton::clicked, this, [this, text] {
            input_->setText(text);
            runQuery();
        });
        root->addWidget(b);
    }

    auto* inputRow = new QHBoxLayout();
    inputRow->setSpacing(8);
    input_ = new QLineEdit(this);
    input_->setPlaceholderText(QStringLiteral("例如：下午3点骑车去北海公园，想去九龙壁和快雪堂"));
    input_->setClearButtonEnabled(true);
    input_->setFixedHeight(42);
    input_->setStyleSheet(
        "QLineEdit{background:#FFFFFF;border:1px solid #D9E2F0;border-radius:11px;"
        "padding:0 12px;font-size:14px;color:#1D2129;}"
        "QLineEdit:focus{border-color:#1677FF;}");
    connect(input_, &QLineEdit::returnPressed, this, [this] { runQuery(); });
    planBtn_ = new QPushButton(QStringLiteral("帮我规划"), this);
    planBtn_->setCursor(Qt::PointingHandCursor);
    planBtn_->setFixedHeight(42);
    planBtn_->setStyleSheet(
        "QPushButton{background:#1677FF;color:white;border:none;border-radius:11px;"
        "padding:0 18px;font-size:14px;font-weight:bold;}"
        "QPushButton:hover{background:#0E6AE8;}"
        "QPushButton:pressed{background:#0B7BEC;}");
    connect(planBtn_, &QPushButton::clicked, this, [this] { runQuery(); });
    inputRow->addWidget(input_, 1);
    inputRow->addWidget(planBtn_, 0);
    root->addLayout(inputRow);

    result_ = new QLabel(QStringLiteral("输入一句话，或者点上面的示例试试。\n例如：上午10点步行去颐和园佛香阁。"), this);
    result_->setTextFormat(Qt::PlainText);
    result_->setWordWrap(true);
    result_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    result_->setStyleSheet(
        "QLabel{background:#FFFFFF;border:1px solid #E5E8EF;border-radius:12px;"
        "padding:14px 16px;font-size:16px;line-height:1.5;color:#1D2129;}");
    result_->setMinimumHeight(170);
    root->addWidget(result_, 1);

    auto* footer = new QHBoxLayout();
    footer->setSpacing(8);
    auto* note = new QLabel(QStringLiteral("离线语义解析 · 路线由 Dijkstra / TSP 在本地计算"), this);
    note->setStyleSheet(QStringLiteral("font-size:11px;color:#86909C;"));
    footer->addWidget(note, 1);
    applyBtn_ = new QPushButton(QStringLiteral("在地图上打开这条路线"), this);
    applyBtn_->setCursor(Qt::PointingHandCursor);
    applyBtn_->setFixedHeight(36);
    applyBtn_->setEnabled(false);
    applyBtn_->setStyleSheet(
        "QPushButton{background:#1677FF;color:#FFFFFF;border:none;border-radius:10px;"
        "padding:0 16px;font-size:13px;font-weight:bold;}"
        "QPushButton:hover{background:#0E6AE8;}"
        "QPushButton:disabled{background:#DCE3EE;color:#98A2B3;}");
    connect(applyBtn_, &QPushButton::clicked, this, [this] {
        if (!plan_.ok) return;
        const ds::AssistantPlan p = plan_;
        if (onApply_) onApply_(p);
        accept();
    });
    auto* closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setFixedHeight(36);
    closeBtn->setStyleSheet(
        "QPushButton{background:#F2F4F8;color:#1D2129;border:none;border-radius:10px;"
        "padding:0 16px;font-size:13px;}"
        "QPushButton:hover{background:#E9EDF4;}");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    footer->addWidget(closeBtn, 0);
    footer->addWidget(applyBtn_, 0);
    root->addLayout(footer);
}

void AssistantDialog::setQuery(const QString& text) {
    if (input_) input_->setText(text);
}

void AssistantDialog::runQuery() {
    if (!input_ || !result_ || !applyBtn_) return;
    plan_ = ds::planRouteFromSentence(svc_, currentScene_, input_->text().toStdString(), defaultDepart_);
    applyBtn_->setEnabled(false);
    if (!plan_.ok) {
        result_->setText(QString::fromStdString(plan_.error));
        return;
    }

    const ds::SceneData& sc = svc_.scene(plan_.sceneIndex);
    QString body = QString::fromStdString(plan_.summary) + "\n\n";
    if (plan_.tour) {
        const ds::TourResult tr = svc_.tour(plan_.sceneIndex, sc.meta.startNode, plan_.targets,
                                            plan_.mode, plan_.departSlice, ds::kTourAuto);
        if (!tr.ok) {
            result_->setText(QStringLiteral("这条多点路线没有规划成功：") + QString::fromStdString(tr.error));
            return;
        }
        body += QStringLiteral("闭环顺序：") + joinNames(sc, tr.order) + QStringLiteral(" → 起点\n");
        body += QStringLiteral("总里程 %1 · 预计 %2\n")
                    .arg(distText(tr.length), minuteText(tr.time));
        body += QStringLiteral("算法：%1 · 自动按真实路网时间求 TSP 顺序")
                    .arg(QString::fromUtf8(ds::tourAlgorithmName(tr.algorithm)));
    } else {
        const int targetId = plan_.targets[0];
        if (targetId < 0 || targetId >= static_cast<int>(sc.pois.size())) {
            result_->setText(QStringLiteral("没有找到目标地点，请换个说法。"));
            return;
        }
        const ds::Poi& target = sc.pois[static_cast<std::size_t>(targetId)];
        const ds::RouteResult r = svc_.routeTime(plan_.sceneIndex, sc.meta.startNode, target.nodeId,
                                                 plan_.mode, plan_.departSlice);
        if (!r.ok) {
            result_->setText(QStringLiteral("这个方式到不了「%1」，换一种交通方式试试。")
                                 .arg(QString::fromStdString(target.name)));
            return;
        }
        body += QStringLiteral("总里程 %1 · 预计 %2 · 已匹配到 %3")
                    .arg(distText(r.length), minuteText(r.time),
                         QString::fromStdString(target.name));
    }
    if (plan_.recommended) {
        body += QStringLiteral("\n提示：没有点名具体地点，按评分与热度选出了推荐项。");
    }
    result_->setText(body);
    applyBtn_->setEnabled(true);
}

}  // namespace ui
