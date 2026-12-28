#include "ui/AssistantDialog.h"

#include <cmath>
#include <algorithm>
#include <utility>

#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>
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

QString joinNames(const ds::SceneData& sc, const ds::Vector<int>& ids,
                  const QString& sep = QStringLiteral(" → ")) {
    QString out;
    for (int id : ids) {
        if (id < 0 || id >= static_cast<int>(sc.pois.size())) continue;
        if (!out.isEmpty()) out += sep;
        out += QString::fromStdString(sc.pois[static_cast<std::size_t>(id)].name);
    }
    return out;
}

const char* kExampleQss =
    "QPushButton{background:#F2F6FF;color:#1D2129;border:1px solid #E5ECFB;border-radius:8px;"
    "padding:7px 11px;text-align:left;font-size:12px;}"
    "QPushButton:hover{background:#E8F1FF;border-color:#B9D3FF;color:#0E6AE8;}";

struct AiConfig {
    QString key;
    QString baseUrl;
    QString model;
    bool available() const { return !key.isEmpty(); }
};

AiConfig loadAiConfig() {
    AiConfig cfg;
    cfg.key = qEnvironmentVariable("TRAILWISE_AI_KEY").trimmed();
    cfg.baseUrl = qEnvironmentVariable("TRAILWISE_AI_BASE_URL").trimmed();
    cfg.model = qEnvironmentVariable("TRAILWISE_AI_MODEL").trimmed();
    const bool forceOffline = !qEnvironmentVariable("TRAILWISE_AI_OFFLINE").trimmed().isEmpty();
    if (forceOffline) cfg.key.clear();
    if (!forceOffline && cfg.key.isEmpty()) {
        QStringList candidates;
        const QString appdata = qEnvironmentVariable("APPDATA");
        if (!appdata.isEmpty()) candidates << appdata + QStringLiteral("/TrailWise/ai_config.json");
        candidates << QCoreApplication::applicationDirPath() + QStringLiteral("/ai_config.json");
        candidates << QDir::homePath() + QStringLiteral("/.trailwise/ai_config.json");
        for (const QString& path : candidates) {
            QFile f(path);
            if (!f.exists() || !f.open(QIODevice::ReadOnly)) continue;
            QJsonParseError pe{};
            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
            if (pe.error != QJsonParseError::NoError || !doc.isObject()) continue;
            const QJsonObject o = doc.object();
            QString key = o.value(QStringLiteral("apiKey")).toString().trimmed();
            if (key.isEmpty()) key = o.value(QStringLiteral("key")).toString().trimmed();
            if (key.isEmpty()) continue;
            cfg.key = key;
            if (cfg.baseUrl.isEmpty()) cfg.baseUrl = o.value(QStringLiteral("baseUrl")).toString().trimmed();
            if (cfg.model.isEmpty()) cfg.model = o.value(QStringLiteral("model")).toString().trimmed();
            break;
        }
    }
    if (cfg.baseUrl.isEmpty()) cfg.baseUrl = QStringLiteral("https://api.deepseek.com");
    while (cfg.baseUrl.endsWith(QLatin1Char('/'))) cfg.baseUrl.chop(1);
    if (cfg.model.isEmpty()) cfg.model = QStringLiteral("deepseek-chat");
    return cfg;
}

QString aiTimeLabel(int slice) {
    const int mins = std::max(0, std::min(95, slice)) * 15;
    return QStringLiteral("%1:%2").arg(mins / 60, 2, 10, QLatin1Char('0'))
        .arg(mins % 60, 2, 10, QLatin1Char('0'));
}

int aiModeFromString(const QString& raw, int fallback) {
    const QString s = raw.trimmed().toLower();
    if (s.contains(QStringLiteral("混合")) || s.contains(QStringLiteral("mixed")) ||
        s.contains(QStringLiteral("换乘"))) return 3;
    if (s.contains(QStringLiteral("电瓶")) || s.contains(QStringLiteral("观光车")) ||
        s.contains(QStringLiteral("shuttle"))) return 2;
    if (s.contains(QStringLiteral("自行车")) || s.contains(QStringLiteral("骑行")) ||
        s.contains(QStringLiteral("bike")) || s.contains(QStringLiteral("cycle"))) return 1;
    if (s.contains(QStringLiteral("步行")) || s.contains(QStringLiteral("walk")) ||
        s.contains(QStringLiteral("走路"))) return 0;
    return fallback;
}

int aiDepartSlice(const QString& raw) {
    const QString s = raw.trimmed();
    if (s.isEmpty()) return -1;
    int h = -1, m = 0;
    QRegularExpressionMatch ma = QRegularExpression(QStringLiteral("(\\d{1,2})\\s*[:：]\\s*(\\d{2})")).match(s);
    if (ma.hasMatch()) {
        h = ma.captured(1).toInt();
        m = ma.captured(2).toInt();
    } else {
        QRegularExpressionMatch mb = QRegularExpression(QStringLiteral("(\\d{1,2})\\s*点\\s*(半|\\d{1,2})?")).match(s);
        if (!mb.hasMatch()) return -1;
        h = mb.captured(1).toInt();
        const QString mm = mb.captured(2);
        m = mm == QStringLiteral("半") ? 30 : (mm.isEmpty() ? 0 : mm.toInt());
    }
    if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
    if (h < 12 && (s.contains(QStringLiteral("下午")) || s.contains(QStringLiteral("晚上")) ||
                   s.contains(QStringLiteral("傍晚")))) h += 12;
    if (h < 11 && s.contains(QStringLiteral("中午"))) h += 12;
    const int slice = (h * 60 + m) / 15;
    return std::max(0, std::min(95, slice));
}

QJsonObject extractAiObject(const QByteArray& data, QString* error) {
    QJsonParseError pe{};
    QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    QString text;
    if (pe.error == QJsonParseError::NoError && doc.isObject()) {
        const QJsonObject root = doc.object();
        if (root.contains(QStringLiteral("choices"))) {
            const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
            if (choices.isEmpty()) { *error = QStringLiteral("在线 AI 没有返回内容"); return {}; }
            text = choices.at(0).toObject().value(QStringLiteral("message")).toObject()
                       .value(QStringLiteral("content")).toString();
        } else {
            text = QString::fromUtf8(data);
        }
    } else {
        *error = QStringLiteral("在线 AI 返回格式异常");
        return {};
    }
    text = text.trimmed();
    if (text.startsWith(QStringLiteral("```"))) {
        const int firstNl = text.indexOf(QLatin1Char('\n'));
        if (firstNl >= 0) text = text.mid(firstNl + 1);
        if (text.endsWith(QStringLiteral("```"))) text.chop(3);
    }
    const int a = text.indexOf(QLatin1Char('{'));
    const int b = text.lastIndexOf(QLatin1Char('}'));
    if (a < 0 || b <= a) { *error = QStringLiteral("在线 AI 返回格式异常"); return {}; }
    QJsonParseError pe2{};
    const QJsonDocument inner = QJsonDocument::fromJson(text.mid(a, b - a + 1).toUtf8(), &pe2);
    if (pe2.error != QJsonParseError::NoError || !inner.isObject()) {
        *error = QStringLiteral("在线 AI 返回格式异常");
        return {};
    }
    return inner.object();
}

bool postOnlineChat(const AiConfig& cfg, const QString& userPrompt, QJsonObject* out, QString* error,
                    const std::function<bool()>& cancelled = {}) {
    QUrl url(cfg.baseUrl);
    QString path = url.path();
    if (!path.endsWith(QStringLiteral("/chat/completions"))) {
        while (path.endsWith(QLatin1Char('/'))) path.chop(1);
        url.setPath(path + QStringLiteral("/chat/completions"));
    }
    QJsonArray msgs;
    QJsonObject sys;
    sys.insert(QStringLiteral("role"), QStringLiteral("system"));
    sys.insert(QStringLiteral("content"), QStringLiteral(
        "你是行迹 TrailWise 的旅游规划助手。你只负责理解用户的一句话、在给定场景的候选景点里选择目标并给出简短中文解释；"
        "路线距离、时间和 TSP 顺序由本地程序计算，不要编造不存在的景点或路线时间。只输出一个 JSON 对象，不要 markdown。"));
    QJsonObject usr;
    usr.insert(QStringLiteral("role"), QStringLiteral("user"));
    usr.insert(QStringLiteral("content"), userPrompt);
    msgs.append(sys); msgs.append(usr);
    QJsonObject body;
    body.insert(QStringLiteral("model"), cfg.model);
    body.insert(QStringLiteral("messages"), msgs);
    body.insert(QStringLiteral("temperature"), 0.2);
    body.insert(QStringLiteral("max_tokens"), 500);
    body.insert(QStringLiteral("stream"), false);

    QNetworkAccessManager nam;
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Authorization", (QStringLiteral("Bearer ") + cfg.key).toUtf8());
    req.setRawHeader("Accept", "application/json");
    QNetworkReply* reply = nam.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    if (!reply) { *error = QStringLiteral("创建在线请求失败"); return false; }
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer poll;
    if (cancelled) {
        poll.setInterval(100);
        QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
            if (cancelled()) {
                if (reply->isRunning()) reply->abort();
                loop.quit();
            }
        });
        poll.start();
    }
    timer.start(20000);
    loop.exec();
    const bool wasCancelled = cancelled && cancelled();
    const bool finished = reply->isFinished();
    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError ne = reply->error();
    const QByteArray data = reply->readAll();
    if (!finished) reply->abort();
    reply->deleteLater();
    if (wasCancelled) { *error = QStringLiteral("已取消在线请求"); return false; }
    if (!finished) { *error = QStringLiteral("响应超时"); return false; }
    if (ne != QNetworkReply::NoError && http == 0) {
        *error = QStringLiteral("网络不可用，请检查网络后重试"); return false;
    }
    if (http < 200 || http >= 300) {
        *error = QStringLiteral("在线服务返回错误（%1）").arg(http); return false;
    }
    *out = extractAiObject(data, error);
    return !out->isEmpty();
}

bool planWithOnlineAi(const ds::AppService& svc, int currentScene, const std::string& sentence,
                      const ds::AssistantPlan& local, const AiConfig& cfg,
                      ds::AssistantPlan* out, QString* explanation, QString* error,
                      const std::function<bool()>& cancelled = {}) {
    (void)currentScene;
    if (local.sceneIndex < 0 || local.sceneIndex >= svc.sceneCount()) {
        *error = QStringLiteral("没有可用场景"); return false;
    }
    const ds::SceneData& sc = svc.scene(local.sceneIndex);
    // 给模型的候选景点：按热度/评分取前 120，再补上本地初解点到的 POI。
    ds::Vector<int> order;
    for (int i = 0; i < static_cast<int>(sc.pois.size()); ++i) order.push_back(i);
    // 手写插入排序（按热度降序、评分降序），生产 src 不依赖 std::sort。
    for (std::size_t i = 1; i < order.size(); ++i) {
        const int key = order[i];
        const ds::Poi& pk = sc.pois[static_cast<std::size_t>(key)];
        std::size_t j = i;
        while (j > 0) {
            const ds::Poi& pj = sc.pois[static_cast<std::size_t>(order[j - 1])];
            const bool keyBefore = pk.heat > pj.heat || (pk.heat == pj.heat && pk.rating > pj.rating);
            if (!keyBefore) break;
            order[j] = order[j - 1];
            --j;
        }
        order[j] = key;
    }
    QStringList names;
    auto addName = [&names](const std::string& n) {
        const QString q = QString::fromStdString(n).trimmed();
        if (!q.isEmpty() && !names.contains(q)) names << q;
    };
    for (int id : local.targets) {
        if (id >= 0 && id < static_cast<int>(sc.pois.size())) addName(sc.pois[static_cast<std::size_t>(id)].name);
    }
    for (int i = 0; i < static_cast<int>(order.size()) && names.size() < 120; ++i) {
        addName(sc.pois[static_cast<std::size_t>(order[static_cast<std::size_t>(i)])].name);
    }
    QString prompt = QStringLiteral("场景：%1（%2）\n候选景点（targets 只能从这里选，名字必须原样）：%3\n")
                         .arg(QString::fromStdString(sc.meta.name), QString::fromStdString(sc.meta.type),
                              names.join(QStringLiteral("、")));
    prompt += QStringLiteral("本地规则初解参考（可修正）：%1\n").arg(QString::fromStdString(local.summary));
    prompt += QStringLiteral("用户这句话：%1\n").arg(QString::fromStdString(sentence));
    prompt += QStringLiteral(
        "请输出 JSON：{\"mode\":\"walk|bike|shuttle|mixed\",\"depart\":\"HH:MM 或空\","
        "\"targets\":[\"候选景点名\"],\"recommended\":true/false,\"explanation\":\"不超过80字中文说明\"}\n"
        "规则：用户点名景点必须保留；用户说“一个”就选1个，“三个”就选3个，“半日游/推荐”没说数量选3个；"
        "目标最多8个。用户说“带老人/少走路/拍照/好玩”等偏好时，在候选里选合适的并在 explanation 说明。"
        "完全无法理解时 targets 为空。");
    QJsonObject obj;
    if (!postOnlineChat(cfg, prompt, &obj, error, cancelled)) return false;

    QStringList picked;
    ds::Vector<int> ids;
    for (const QJsonValue& v : obj.value(QStringLiteral("targets")).toArray()) {
        const QString want = v.toString().trimmed();
        if (want.isEmpty()) continue;
        int best = -1;
        int bestScore = -1;
        for (int i = 0; i < static_cast<int>(sc.pois.size()); ++i) {
            const QString pn = QString::fromStdString(sc.pois[static_cast<std::size_t>(i)].name).trimmed();
            if (pn.isEmpty()) continue;
            int score = -1;
            if (pn == want) score = 1000 + static_cast<int>(pn.size());
            else if (pn.contains(want) || want.contains(pn))
                score = static_cast<int>(std::min(pn.size(), want.size()));
            if (score > bestScore) { bestScore = score; best = i; }
        }
        if (best < 0 || bestScore < 2) continue;
        if (std::find(ids.begin(), ids.end(), best) == ids.end()) {
            ids.push_back(best);
            picked << QString::fromStdString(sc.pois[static_cast<std::size_t>(best)].name);
            if (ids.size() >= 8) break;
        }
    }
    // 用户明确说“一个”时不要把单点擅自扩成多点；明确说“三个”/“半日游”等则按用户。
    const QString userText = QString::fromStdString(sentence);
    const bool asksOne = (userText.contains(QStringLiteral("一个")) || userText.contains(QStringLiteral("1个")) ||
                          userText.contains(QStringLiteral("一处")) || userText.contains(QStringLiteral("1处"))) &&
                         !userText.contains(QStringLiteral("三个")) && !userText.contains(QStringLiteral("3个")) &&
                         !userText.contains(QStringLiteral("半日游")) && !userText.contains(QStringLiteral("一日游"));
    bool truncatedOne = false;
    if (asksOne && ids.size() > 1) {
        truncatedOne = true;
        ids.resize(1);
        picked = picked.mid(0, 1);
    }
    if (ids.empty()) { *error = QStringLiteral("AI 没选出可用候选景点"); return false; }
    const QString modeStr = obj.value(QStringLiteral("mode")).toString();
    const int mode = aiModeFromString(modeStr, local.mode);
    int depart = local.departSlice;
    const int dp = aiDepartSlice(obj.value(QStringLiteral("depart")).toString());
    if (dp >= 0) depart = dp;
    const bool tour = ids.size() > 1;
    QString summary = QStringLiteral("在%1 · %2 · %3 出发")
                          .arg(QString::fromStdString(sc.meta.name),
                               QString::fromUtf8(ds::AppService::modeName(mode)), aiTimeLabel(depart));
    if (tour) {
        summary += QStringLiteral(" · 游览 %1 个地点").arg(ids.size());
    } else {
        summary += QStringLiteral(" · 前往 %1").arg(picked.first());
    }
    if (obj.value(QStringLiteral("recommended")).toBool(local.recommended)) summary += QStringLiteral("（AI 推荐）");
    out->ok = true;
    out->sceneIndex = local.sceneIndex;
    out->mode = mode;
    out->departSlice = depart;
    out->tour = tour;
    out->recommended = obj.value(QStringLiteral("recommended")).toBool(local.recommended);
    out->category = 0;
    out->targets.clear();
    for (int id : ids) out->targets.push_back(id);
    out->sceneName = sc.meta.name;
    out->summary = summary.toStdString();
    out->error.clear();
    QString expl = obj.value(QStringLiteral("explanation")).toString().trimmed().left(200);
    if (truncatedOne) {
        expl = QStringLiteral("按你的要求只选 1 个推荐点：%1（按评分与热度推荐，路线为单点）。").arg(picked.first());
    }
    if (explanation) *explanation = expl;
    return true;
}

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
    resize(720, 640);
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
    auto* limits = new QLabel(
        QStringLiteral("支持：场景 + 方式 + 时间 + POI/类别；未写时间默认 08:00，未写起点从景区默认入口出发。"
                       "“一个上午”暂不按固定时长解析，也暂不支持“从 A 到 B”的路线。"),
        this);
    limits->setWordWrap(true);
    limits->setStyleSheet(QStringLiteral("font-size:11px;color:#86909C;"));
    root->addWidget(limits);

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

    auto* aiRow = new QHBoxLayout();
    onlineBox_ = new QCheckBox(this);
    const AiConfig aiCfg = loadAiConfig();
    if (aiCfg.available()) {
        onlineBox_->setChecked(true);
        onlineBox_->setText(QStringLiteral("在线 AI · %1（失败自动用本地规则）").arg(aiCfg.model));
    } else {
        onlineBox_->setChecked(false);
        onlineBox_->setEnabled(false);
        onlineBox_->setText(QStringLiteral("未连接在线 AI · 使用本地规则"));
    }
    onlineBox_->setStyleSheet(QStringLiteral("font-size:12px;color:#4E5969;"));
    aiRow->addWidget(onlineBox_, 1);
    alternateBtn_ = new QPushButton(QStringLiteral("换一种解析"), this);
    alternateBtn_->setCursor(Qt::PointingHandCursor);
    alternateBtn_->setFixedHeight(28);
    alternateBtn_->setStyleSheet(
        "QPushButton{background:#F2F4F8;color:#1D2129;border:none;border-radius:8px;"
        "padding:0 10px;font-size:11px;} QPushButton:hover{background:#E9EDF4;}");
    alternateBtn_->setVisible(aiCfg.available());
    connect(alternateBtn_, &QPushButton::clicked, this, [this] {
        if (!onlineBox_ || !onlineBox_->isEnabled()) return;
        onlineBox_->setChecked(!onlineBox_->isChecked());
        runQuery();
    });
    aiRow->addWidget(alternateBtn_, 0);
    root->addLayout(aiRow);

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
    connect(planBtn_, &QPushButton::clicked, this, [this] {
        if (onlineBusy_) {
            cancelRequested_ = true;
            return;
        }
        runQuery();
    });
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
    result_->setMinimumHeight(220);
    root->addWidget(result_, 1);

    auto* footer = new QHBoxLayout();
    footer->setSpacing(8);
    auto* note = new QLabel(QStringLiteral("路线在本机计算；在线 AI 只负责理解与解释"), this);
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
    if (onlineBusy_) return;
    applyBtn_->setEnabled(false);
    aiSource_.clear();
    aiExplanation_.clear();
    const QString query = input_->text().trimmed();
    if (query.isEmpty()) {
        plan_ = ds::AssistantPlan{};
        result_->setText(QStringLiteral("请先输入一句话，或点上面的示例。"));
        return;
    }
    const ds::AssistantPlan localPlan =
        ds::planRouteFromSentence(svc_, currentScene_, query.toStdString(), defaultDepart_);
    ds::AssistantPlan chosen = localPlan;
    const AiConfig cfg = loadAiConfig();
    const bool onlineRequested = onlineBox_ && onlineBox_->isChecked() && cfg.available();
    if (onlineRequested) {
        onlineBusy_ = true;
        cancelRequested_ = false;
        planBtn_->setText(QStringLiteral("取消请求"));
        planBtn_->setEnabled(true);
        if (alternateBtn_) alternateBtn_->setEnabled(false);
        result_->setText(QStringLiteral("正在请在线 AI 理解…可点“取消请求”改用本地规则"));
        QCoreApplication::processEvents();
        ds::AssistantPlan aiPlan;
        QString explanation, err;
        if (planWithOnlineAi(svc_, currentScene_, query.toStdString(), localPlan, cfg,
                             &aiPlan, &explanation, &err,
                             [this] { return cancelRequested_; })) {
            chosen = aiPlan;
            aiExplanation_ = explanation;
            aiSource_ = QStringLiteral("在线 AI · %1").arg(cfg.model);
        } else {
            aiSource_ = err == QStringLiteral("已取消在线请求")
                            ? QStringLiteral("本地规则（已取消在线 AI 请求）")
                            : QStringLiteral("本地规则（在线 AI 失败：%1）").arg(err);
        }
        onlineBusy_ = false;
        planBtn_->setText(QStringLiteral("帮我规划"));
        planBtn_->setEnabled(true);
    } else if (!onlineBox_ || !onlineBox_->isChecked()) {
        aiSource_ = QStringLiteral("本地规则");
    } else {
        aiSource_ = QStringLiteral("本地规则（未连接在线 AI）");
    }
    if (alternateBtn_) {
        alternateBtn_->setVisible(cfg.available());
        alternateBtn_->setEnabled(cfg.available());
        alternateBtn_->setText(onlineBox_ && onlineBox_->isChecked()
                                   ? QStringLiteral("换本地规则候选")
                                   : QStringLiteral("换在线 AI 候选"));
    }
    plan_ = chosen;
    if (!plan_.ok) {
        QString msg = QString::fromStdString(plan_.error);
        if (!aiSource_.isEmpty()) msg += QStringLiteral("\n解析来源：") + aiSource_;
        result_->setText(msg);
        return;
    }

    const ds::SceneData& sc = svc_.scene(plan_.sceneIndex);
    QString body;
    if (!aiSource_.isEmpty()) body += QStringLiteral("解析来源：") + aiSource_ + QStringLiteral("\n");
    body += QStringLiteral("我理解为：") + QString::fromStdString(plan_.summary) + "\n\n";
    if (plan_.tour) {
        const ds::TourResult tr = svc_.tour(plan_.sceneIndex, sc.meta.startNode, plan_.targets,
                                            plan_.mode, plan_.departSlice, ds::kTourAuto);
        if (!tr.ok) {
            result_->setText(QStringLiteral("这条多点路线没有规划成功：") + QString::fromStdString(tr.error));
            return;
        }
        body += QStringLiteral("候选地点（未排序）：") +
                joinNames(sc, plan_.targets, QStringLiteral("、")) + "\n";
        body += QStringLiteral("闭环顺序：") + joinNames(sc, tr.order) + QStringLiteral(" → 起点\n");
        body += QStringLiteral("总里程 %1 · 路上约 %2\n")
                    .arg(distText(tr.length), minuteText(tr.time));
        body += QStringLiteral("访问顺序已按路程时间在本机优化");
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
        body += QStringLiteral("总里程 %1 · 路上约 %2 · 已匹配到 %3")
                    .arg(distText(r.length), minuteText(r.time),
                         QString::fromStdString(target.name));
    }
    body += QStringLiteral("\n提示：预计时间为路上用时，不含游览/排队/休息。");
    if (plan_.recommended && !aiSource_.startsWith(QStringLiteral("在线 AI"))) {
        body += QStringLiteral("\n提示：没有点名具体地点，按评分与热度选出了推荐项。");
    }
    if (!aiExplanation_.isEmpty()) body += QStringLiteral("\n\nAI 解读：") + aiExplanation_;
    result_->setText(body);
    applyBtn_->setEnabled(true);
}

}  // namespace ui
