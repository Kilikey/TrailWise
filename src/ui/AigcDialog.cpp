#include "ui/AigcDialog.h"

#include <memory>
#include <utility>

#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLinearGradient>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QVector>

#include "service/AppService.h"

namespace ui {
namespace {

QString sceneNameOf(const ds::AppService& svc, int sceneId) {
    const int idx = svc.sceneIndexById(sceneId);
    return idx >= 0 ? QString::fromStdString(svc.scene(idx).meta.name) : QStringLiteral("旅途");
}

QString dateOf(long long seconds) {
    const QDateTime dt = QDateTime::fromSecsSinceEpoch(seconds);
    return dt.isValid() ? dt.toString("yyyy-MM-dd") : QString();
}

QStringList splitSentences(const QString& text) {
    QStringList out;
    QString buf;
    for (const QChar c : text) {
        if (c == QChar(u'。') || c == QChar(u'！') || c == QChar(u'？') || c == QChar(u'；') ||
            c == QChar(u'!') || c == QChar(u'?') || c == QChar(u';') || c == QChar(u'\n')) {
            const QString s = buf.trimmed();
            if (!s.isEmpty()) out << s;
            buf.clear();
        } else {
            buf += c;
        }
    }
    const QString s = buf.trimmed();
    if (!s.isEmpty()) out << s;
    return out;
}

QStringList envCaptions(const ds::AppService& svc, const ds::Diary& d, QString* outProvider,
                        QString* outNote, bool* outUsedRemote) {
    *outUsedRemote = false;
    *outNote = QStringLiteral("未连接在线 AI");
    const QString endpoint = qEnvironmentVariable("TRAILWISE_AIGC_ENDPOINT").trimmed();
    const QString key = qEnvironmentVariable("TRAILWISE_AIGC_KEY").trimmed();
    QString model = qEnvironmentVariable("TRAILWISE_AIGC_MODEL").trimmed();
    if (model.isEmpty()) model = QStringLiteral("trailwise-remote");
    *outProvider = QStringLiteral("在线 AI · ") + model;
    if (endpoint.isEmpty() || key.isEmpty()) {
        if (endpoint.isEmpty() && key.isEmpty()) *outNote = QStringLiteral("未连接在线 AI，使用本机动画");
        else if (key.isEmpty()) *outNote = QStringLiteral("在线 AI 配置不完整，使用本机动画");
        else *outNote = QStringLiteral("缺少在线字幕地址，使用本机动画");
        *outProvider = QStringLiteral("本机动画（离线可用）");
        return QStringList();
    }
    const QUrl url(endpoint);
    if (!url.isValid() || url.scheme().isEmpty()) {
        *outNote = QStringLiteral("在线 AI 地址无效，使用本机动画");
        *outProvider = QStringLiteral("本机动画（离线可用）");
        return QStringList();
    }

    const QString scene = sceneNameOf(svc, d.sceneId);
    QString prompt = QStringLiteral(
                         "你是旅游短片导演。请根据下面这篇旅游日记，生成 4 条动画分镜字幕"
                         "（每条 12–24 个汉字，依次对应：开篇、风景、体验、结尾）。"
                         "只输出 JSON，格式为 {\"captions\":[\"...\",\"...\",\"...\",\"...\"]}，不要解释。\n");
    prompt += QStringLiteral("标题：") + QString::fromStdString(d.title) + "\n";
    prompt += QStringLiteral("地点：") + scene + "\n";
    prompt += QStringLiteral("正文：") + QString::fromStdString(d.text.substr(0, 600));

    QJsonObject body;
    body.insert(QStringLiteral("model"), model);
    body.insert(QStringLiteral("prompt"), prompt);
    QJsonObject diaryObj;
    diaryObj.insert(QStringLiteral("title"), QString::fromStdString(d.title));
    diaryObj.insert(QStringLiteral("scene"), scene);
    diaryObj.insert(QStringLiteral("text"), QString::fromStdString(d.text));
    body.insert(QStringLiteral("diary"), diaryObj);

    QNetworkAccessManager nam;
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Authorization", ("Bearer " + key).toUtf8());
    req.setRawHeader("Accept", "application/json");
    QNetworkReply* reply = nam.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    if (!reply) {
        *outNote = QStringLiteral("在线 AI 请求创建失败，使用本机动画");
        *outProvider = QStringLiteral("本机动画（离线可用）");
        return QStringList();
    }
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timer.start(6000);
    loop.exec();
    QString error;
    const int http = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (!reply->isFinished()) {
        reply->abort();
        error = QStringLiteral("在线 AI 响应超时");
    } else if (reply->error() != QNetworkReply::NoError && http == 0) {
        error = QStringLiteral("在线 AI 网络不可用");
    } else if (http < 200 || http >= 300) {
        error = QStringLiteral("在线 AI 返回错误（%1）").arg(http);
    }
    const QByteArray data = reply->readAll();
    reply->deleteLater();
    if (!error.isEmpty()) {
        *outNote = error + QStringLiteral("，使用本机动画");
        *outProvider = QStringLiteral("本机动画（离线可用）");
        return QStringList();
    }

    QStringList caps;
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error == QJsonParseError::NoError) {
        QJsonValue v;
        if (doc.isObject()) {
            const QJsonObject o = doc.object();
            v = o.value(QStringLiteral("captions"));
            if (!v.isArray()) {
                const QJsonArray frames = o.value(QStringLiteral("frames")).toArray();
                for (const QJsonValue& f : frames) {
                    const QString c = f.toObject().value(QStringLiteral("caption")).toString().trimmed();
                    if (!c.isEmpty()) caps << c;
                }
            }
        } else if (doc.isArray()) {
            v = doc.array();
        }
        if (caps.isEmpty() && v.isArray()) {
            for (const QJsonValue& x : v.toArray()) {
                const QString c = x.toString().trimmed();
                if (!c.isEmpty()) caps << c;
            }
        }
        if (caps.isEmpty() && doc.isObject()) {
            const QString text = doc.object().value(QStringLiteral("text")).toString().trimmed();
            if (!text.isEmpty()) caps = splitSentences(text);
        }
    }
    if (caps.isEmpty()) {
        *outNote = QStringLiteral("在线 AI 没有返回可用分镜，使用本机动画");
        *outProvider = QStringLiteral("本机动画（离线可用）");
        return QStringList();
    }
    *outUsedRemote = true;
    *outNote = QStringLiteral("在线 AI 生成字幕，本机渲染画面");
    return caps;
}

void appendAigcLog(const ds::AppService& svc, int diaryId, const QString& provider,
                   bool usedRemote, const QString& status) {
    if (svc.dataDir().empty()) return;
    const QString path = QString::fromStdString(svc.dataDir()) + "/aigc_log.csv";
    const bool fresh = !QFileInfo::exists(path);
    QFile f(path);
    if (!f.open(QIODevice::Append | QIODevice::Text)) return;
    if (fresh) f.write("time,diaryId,provider,usedRemote,status\n");
    auto safe = [](QString s) {
        s.replace(',', QStringLiteral(";"));
        s.replace('\n', QStringLiteral(" "));
        s.replace('\r', QStringLiteral(" "));
        return s;
    };
    const QString line = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") + "," +
                         QString::number(diaryId) + "," + safe(provider) + "," +
                         (usedRemote ? "1" : "0") + "," + safe(status) + "\n";
    f.write(line.toUtf8());
}

}  // namespace

struct AigcFrame {
    bool image = false;
    bool storyCaption = false;
    QPixmap pixmap;
    QString kicker;
    QString title;
    QString caption;
    QColor c1;
    QColor c2;
};

class AigcCanvas : public QWidget {
public:
    explicit AigcCanvas(QVector<AigcFrame> frames, QWidget* parent = nullptr)
        : QWidget(parent), frames_(std::move(frames)) {
        setMinimumSize(880, 500);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        timer_ = new QTimer(this);
        timer_->setInterval(33);
        connect(timer_, &QTimer::timeout, this, [this] {
            const qint64 now = clock_.elapsed();
            if (paused_) {
                lastMs_ = now;
                return;
            }
            const double dt = static_cast<double>(now - lastMs_);
            lastMs_ = now;
            elapsed_ += dt;
            while (elapsed_ >= durationMs_) {
                elapsed_ -= durationMs_;
                index_ = (index_ + 1) % frames_.size();
            }
            update();
        });
        clock_.start();
        lastMs_ = 0;
        timer_->start();
    }

    void setPaused(bool paused) {
        paused_ = paused;
    }
    bool paused() const { return paused_; }
    void restart() {
        index_ = 0;
        elapsed_ = 0.0;
        paused_ = false;
        clock_.restart();
        lastMs_ = 0;
        update();
    }

    void setStoryCaptions(const QStringList& caps) {
        int ci = 0;
        for (AigcFrame& f : frames_) {
            if (!f.storyCaption) continue;
            if (ci >= caps.size()) break;
            f.caption = caps[ci++];
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        const QRectF r(rect());
        if (frames_.isEmpty()) {
            p.fillRect(r, QColor(0x0B, 0x12, 0x20));
            return;
        }
        const AigcFrame& f = frames_[index_];
        const double t = qBound(0.0, elapsed_ / durationMs_, 1.0);
        QLinearGradient bg(r.topLeft(), r.bottomRight());
        bg.setColorAt(0.0, f.c1);
        bg.setColorAt(1.0, f.c2);
        p.fillRect(r, bg);

        if (f.image && !f.pixmap.isNull()) {
            const double zoom = 1.08 - 0.08 * t;
            const double sw = f.pixmap.width() / zoom;
            const double sh = f.pixmap.height() / zoom;
            const double sx = (f.pixmap.width() - sw) / 2.0;
            const double sy = (f.pixmap.height() - sh) / 2.0;
            p.drawPixmap(r, f.pixmap, QRectF(sx, sy, sw, sh));
            QLinearGradient shade(0, r.height() * 0.35, 0, r.height());
            shade.setColorAt(0.0, QColor(0, 0, 0, 0));
            shade.setColorAt(1.0, QColor(0, 0, 0, 205));
            p.fillRect(r, shade);
        } else {
            // 装饰：柔和的光斑与细线
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 20));
            p.drawEllipse(QPointF(r.width() * 0.82, r.height() * 0.20), r.height() * 0.34,
                          r.height() * 0.34);
            p.setBrush(QColor(255, 255, 255, 12));
            p.drawEllipse(QPointF(r.width() * 0.12, r.height() * 0.88), r.height() * 0.42,
                          r.height() * 0.42);
            p.setPen(QPen(QColor(255, 255, 255, 38), 1.2));
            for (int i = 0; i < 5; ++i) {
                const double y = r.height() * (0.30 + 0.11 * i);
                p.drawLine(QPointF(r.width() * 0.08, y), QPointF(r.width() * 0.92, y));
            }
        }

        const double alpha = qBound(0.0, elapsed_ / 420.0, 1.0);
        p.setOpacity(alpha);
        const double left = 56.0;
        const double right = 56.0;
        const double textW = r.width() - left - right;

        QFont small(QStringLiteral("Microsoft YaHei UI"));
        small.setPixelSize(13);
        small.setBold(true);
        p.setFont(small);
        p.setPen(QColor(255, 255, 255, 215));
        p.drawText(QRectF(left, 42, textW, 24), Qt::AlignLeft | Qt::AlignVCenter,
                   f.kicker + QStringLiteral("    TRAILWISE · 行迹"));

        if (!f.title.isEmpty()) {
            QFont titleFont(QStringLiteral("Microsoft YaHei UI"));
            titleFont.setPixelSize(f.image ? 24 : 34);
            titleFont.setBold(true);
            p.setFont(titleFont);
            p.setPen(QColor(0, 0, 0, 120));
            const double ty = f.image ? 88 : 140;
            p.drawText(QRectF(left + 2, ty + 3, textW, 120), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                       f.title);
            p.setPen(Qt::white);
            p.drawText(QRectF(left, ty, textW, 120), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                       f.title);
        }

        if (!f.caption.isEmpty()) {
            QFont capFont(QStringLiteral("Microsoft YaHei UI"));
            capFont.setPixelSize(f.image ? 16 : 18);
            p.setFont(capFont);
            const double cy = f.image ? r.height() - 128 : r.height() - 142;
            p.setPen(QColor(0, 0, 0, 120));
            p.drawText(QRectF(left + 2, cy + 3, textW, 92), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                       f.caption);
            p.setPen(QColor(255, 255, 255, 240));
            p.drawText(QRectF(left, cy, textW, 92), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                       f.caption);
        }

        // 底部进度条
        p.setOpacity(1.0);
        const int n = frames_.size();
        const double gap = 8.0;
        const double barW = (r.width() - 2 * left - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i) {
            const double x = left + i * (barW + gap);
            const double y = r.height() - 24.0;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 255, 255, 65));
            p.drawRoundedRect(QRectF(x, y, barW, 3.0), 1.5, 1.5);
            const double frac = i < index_ ? 1.0 : (i == index_ ? t : 0.0);
            if (frac > 0.0) {
                p.setBrush(Qt::white);
                p.drawRoundedRect(QRectF(x, y, barW * frac, 3.0), 1.5, 1.5);
            }
        }
        p.setFont(small);
        p.setPen(QColor(255, 255, 255, 180));
        p.drawText(QRectF(left, r.height() - 58, textW, 22), Qt::AlignRight | Qt::AlignVCenter,
                   QString("%1 / %2").arg(index_ + 1).arg(n));
    }

private:
    QVector<AigcFrame> frames_;
    int index_ = 0;
    double elapsed_ = 0.0;
    const double durationMs_ = 3400.0;
    bool paused_ = false;
    QTimer* timer_ = nullptr;
    QElapsedTimer clock_;
    qint64 lastMs_ = 0;
};

struct AigcRemoteResult {
    QStringList captions;
    QString provider;
    QString note;
    bool remote = false;
};

AigcDialog::AigcDialog(const ds::AppService& svc, int diaryId, QWidget* parent)
    : QDialog(parent), svc_(svc), diaryId_(diaryId) {
    setWindowTitle(QStringLiteral("旅游动画 · 行迹"));
    setMinimumSize(940, 640);
    resize(980, 680);
    setStyleSheet("QDialog{background:#0B1220;} QLabel{color:#DCE7F7;font-size:12px;}"
                  "QPushButton{background:#162338;color:#DCE7F7;border:1px solid #2A3D5C;"
                  "border-radius:9px;padding:8px 18px;font-size:13px;}"
                  "QPushButton:hover{background:#1D2E4A;}"
                  "QPushButton#primary{background:#1677FF;color:white;border:none;}"
                  "QPushButton#primary:hover{background:#0E6AE8;}");

    const ds::Diary* diary = svc_.diaryById(diaryId);
    QStringList captions;
    QString note = QStringLiteral("正在检查在线字幕…");
    provider_ = QStringLiteral("本机动画（离线可用）");
    usedRemote_ = false;

    QVector<AigcFrame> frames;
    const QColor palettes[4][2] = {
        {QColor(0x0E, 0x4F, 0xB8), QColor(0x39, 0xA9, 0xF5)},
        {QColor(0x0A, 0x5D, 0x5A), QColor(0x3B, 0xC9, 0xA7)},
        {QColor(0x4B, 0x22, 0x7A), QColor(0xC7, 0x5C, 0xF2)},
        {QColor(0x8A, 0x3E, 0x0E), QColor(0xF4, 0x9B, 0x45)},
    };
    if (!diary) {
        AigcFrame f;
        f.kicker = QStringLiteral("行迹 · 行迹");
        f.title = QStringLiteral("未找到这篇日记");
        f.caption = QStringLiteral("请返回日记列表重新选择。");
        f.c1 = palettes[0][0];
        f.c2 = palettes[0][1];
        frames.push_back(f);
    } else {
        const QString scene = sceneNameOf(svc_, diary->sceneId);
        const QString author = QString::fromStdString(svc_.userNameById(diary->userId));
        const QString date = dateOf(diary->createdAt);
        const int pal = qBound(0, diary->sceneId % 4, 3);

        // 把正文拆成句子；有媒体时优先用远程/本地句子做每张图字幕
        QStringList local = splitSentences(QString::fromStdString(diary->text));
        QStringList caps = captions.isEmpty() ? local : captions;
        if (caps.isEmpty()) caps << QStringLiteral("在%1，留下了一段属于自己的旅程。").arg(scene);
        if (caps.size() > 6) caps = caps.mid(0, 6);

        // 读取媒体图片（视频等非图片只显示文件名，不参与画面）
        QStringList imageFiles;
        for (const QString& raw : QString::fromStdString(diary->media).split(';', Qt::SkipEmptyParts)) {
            const QString rel = raw.trimmed();
            if (rel.isEmpty()) continue;
            const QString path = QDir::isAbsolutePath(rel) ? rel
                                                           : QString::fromStdString(svc_.dataDir()) + "/" + rel;
            const QFileInfo fi(path);
            const QString suffix = fi.suffix().toLower();
            if (suffix == "png" || suffix == "jpg" || suffix == "jpeg" || suffix == "webp" ||
                suffix == "bmp" || suffix == "gif") {
                QPixmap pm(path);
                if (!pm.isNull()) imageFiles << path;
            }
        }

        AigcFrame cover;
        cover.kicker = QStringLiteral("旅行日记 · %1").arg(scene);
        cover.title = QString::fromStdString(diary->title);
        cover.caption = QStringLiteral("%1 · %2%3").arg(author,
                                                          date.isEmpty() ? QString() : date + " · ",
                                                          QStringLiteral("共 %1 张图片").arg(imageFiles.size()));
        if (imageFiles.isEmpty()) cover.caption = author + (date.isEmpty() ? QString() : " · " + date);
        cover.c1 = palettes[pal][0];
        cover.c2 = palettes[pal][1];
        frames.push_back(cover);

        int ci = 0;
        for (int i = 0; i < imageFiles.size() && i < 4; ++i) {
            QPixmap pm(imageFiles[i]);
            if (pm.isNull()) continue;
            AigcFrame f;
            f.image = true;
            f.storyCaption = true;
            f.pixmap = pm;
            f.kicker = scene;
            f.title = QString();
            f.caption = caps.value(ci, QStringLiteral("旅途中的一帧。"));
            f.c1 = palettes[(pal + i) % 4][0];
            f.c2 = palettes[(pal + i) % 4][1];
            ++ci;
            frames.push_back(f);
        }
        // 文本分镜：没有图片时逐句展示；有图片时补一条正文摘录
        if (imageFiles.isEmpty()) {
            const int take = qMin(3, caps.size());
            for (int i = 0; i < take; ++i) {
                AigcFrame f;
                f.kicker = QStringLiteral("旅行日记 · %1").arg(scene);
                f.title = i == 0 ? QString::fromStdString(diary->title) : QStringLiteral("旅途片段");
                f.caption = caps[i];
                f.storyCaption = true;
                f.c1 = palettes[(pal + i + 1) % 4][0];
                f.c2 = palettes[(pal + i + 1) % 4][1];
                frames.push_back(f);
            }
        } else if (ci < caps.size()) {
            AigcFrame f;
            f.kicker = QStringLiteral("旅行日记 · %1").arg(scene);
            f.title = QStringLiteral("写在路上");
            f.caption = caps[ci];
            f.storyCaption = true;
            f.c1 = palettes[(pal + 2) % 4][0];
            f.c2 = palettes[(pal + 2) % 4][1];
            frames.push_back(f);
        }
        AigcFrame end;
        end.kicker = scene;
        end.title = QStringLiteral("行迹 · TrailWise");
        end.caption = QStringLiteral("把每一次出发，写成自己的故事。");
        end.c1 = QColor(0x0B, 0x17, 0x2C);
        end.c2 = QColor(0x18, 0x3D, 0x78);
        frames.push_back(end);
    }

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);
    auto* top = new QHBoxLayout();
    auto* title = new QLabel(QStringLiteral("旅游动画"), this);
    title->setStyleSheet("color:#FFFFFF;font-size:18px;font-weight:bold;background:transparent;");
    top->addWidget(title);
    auto* sub = new QLabel(QStringLiteral("根据日记文字与照片生成的短视频分镜 · 本地渲染"), this);
    sub->setStyleSheet("color:#7F93B3;font-size:12px;background:transparent;");
    top->addWidget(sub);
    top->addStretch();
    root->addLayout(top);

    canvas_ = new AigcCanvas(frames, this);
    root->addWidget(canvas_, 1);

    auto* bottom = new QHBoxLayout();
    auto* status = new QLabel(
        QStringLiteral("来源：%1 · %2").arg(provider_, note), this);
    status->setStyleSheet("color:#9FB2D0;font-size:12px;background:transparent;");
    status->setWordWrap(true);
    bottom->addWidget(status, 1);
    auto* replay = new QPushButton(QStringLiteral("重播"), this);
    pauseBtn_ = new QPushButton(QStringLiteral("暂停"), this);
    auto* saveFrame = new QPushButton(QStringLiteral("保存当前画面"), this);
    auto* close = new QPushButton(QStringLiteral("关闭"), this);
    close->setObjectName("primary");
    connect(replay, &QPushButton::clicked, this, [this] {
        if (canvas_) canvas_->restart();
        if (pauseBtn_) pauseBtn_->setText(QStringLiteral("暂停"));
    });
    connect(pauseBtn_, &QPushButton::clicked, this, [this] {
        if (!canvas_) return;
        const bool paused = !canvas_->paused();
        canvas_->setPaused(paused);
        pauseBtn_->setText(paused ? QStringLiteral("继续") : QStringLiteral("暂停"));
    });
    connect(saveFrame, &QPushButton::clicked, this, [this] {
        if (!canvas_) return;
        QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("保存当前画面"),
            QDir::homePath() + QStringLiteral("/trailwise_frame.png"),
            QStringLiteral("PNG 图片 (*.png)"));
        if (path.isEmpty()) return;
        if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)) path += QStringLiteral(".png");
        if (!canvas_->grab().save(path)) {
            QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("这个位置无法保存图片，请换一个文件夹。"));
        }
    });
    connect(close, &QPushButton::clicked, this, [this] { accept(); });
    bottom->addWidget(replay);
    bottom->addWidget(pauseBtn_);
    bottom->addWidget(saveFrame);
    bottom->addWidget(close);
    root->addLayout(bottom);

    // 不阻塞窗口出现：先播放本地分镜，外部字幕在后台取回后再替换故事字幕。
    if (diary) {
        auto result = std::make_shared<AigcRemoteResult>();
        const ds::Diary diaryCopy = *diary;
        const ds::AppService* svcPtr = &svc_;
        QThread* thread = QThread::create([svcPtr, diaryCopy, result] {
            result->captions = envCaptions(*svcPtr, diaryCopy, &result->provider, &result->note,
                                           &result->remote);
        });
        connect(thread, &QThread::finished, this, [this, result, status] {
            provider_ = result->provider;
            usedRemote_ = result->remote;
            if (canvas_ && result->remote) canvas_->setStoryCaptions(result->captions);
            if (status) {
                status->setText(QStringLiteral("来源：%1 · %2").arg(provider_, result->note));
            }
            appendAigcLog(svc_, diaryId_, provider_, usedRemote_, result->note);
        });
        connect(thread, &QThread::finished, thread, &QObject::deleteLater);
        thread->start();
    } else {
        if (status) status->setText(QStringLiteral("来源：%1 · 未找到这篇日记").arg(provider_));
    }
}

}  // namespace ui
