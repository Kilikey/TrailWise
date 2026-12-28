#include "ui/DiaryDialog.h"

#include <cmath>

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSize>
#include <QStringList>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QVariant>

#include "core/Huffman.h"
#include "service/AppService.h"
#include "ui/AigcDialog.h"

namespace ui {
namespace {

const char* kQss = R"QSS(
QDialog{background:#F4F6F9;}
QLabel{color:#1D2129;background:transparent;}
QLineEdit,QComboBox{background:#FFFFFF;border:1px solid #E5E8EF;border-radius:9px;padding:6px 10px;font-size:13px;color:#1D2129;}
QLineEdit:focus,QComboBox:focus{border:1px solid #1677FF;}
QPushButton{background:#FFFFFF;border:1px solid #E5E8EF;border-radius:9px;padding:7px 14px;font-size:13px;color:#1D2129;}
QPushButton:hover{background:#F5F8FD;}
QPushButton:disabled{color:#A8B2C1;background:#F7F8FA;}
QPushButton#primary{background:#1677FF;color:#FFFFFF;border:none;font-weight:bold;}
QPushButton#primary:hover{background:#0E6AE8;}
QPushButton#primary:disabled{background:#B9D3FF;color:#FFFFFF;}
QPushButton#ghost{background:#F2F4F8;border:none;}
QPushButton:checked{background:#E8F1FF;color:#1677FF;border:1px solid #B9D3FF;font-weight:bold;}
QListWidget{background:#FFFFFF;border:1px solid #E5E8EF;border-radius:12px;padding:6px;font-size:13px;color:#1D2129;outline:none;}
QListWidget::item{padding:8px 10px;border-radius:8px;margin-bottom:2px;}
QListWidget::item:hover{background:#F5F8FD;}
QListWidget::item:selected{background:#E8F1FF;color:#1677FF;}
QWidget#detailCard{background:#FFFFFF;border:1px solid #E5E8EF;border-radius:14px;}
QTextBrowser{background:transparent;border:none;font-size:14px;color:#1D2129;}
QCheckBox{font-size:13px;color:#1D2129;spacing:6px;}
QPlainTextEdit{background:#FFFFFF;border:1px solid #E5E8EF;border-radius:10px;padding:8px;font-size:14px;color:#1D2129;}
)QSS";

QString qs(const std::string& s) { return QString::fromStdString(s); }

QString sceneNameOf(const ds::AppService& svc, int sceneId) {
    const int idx = svc.sceneIndexById(sceneId);
    return idx >= 0 ? qs(svc.scene(idx).meta.name) : QStringLiteral("未知目的地");
}

QString dateOf(long long seconds) {
    const QDateTime dt = QDateTime::fromSecsSinceEpoch(seconds);
    return dt.isValid() ? dt.toString("yyyy-MM-dd") : QString();
}

QString tagsText(int mask) {
    QStringList parts;
    for (int b = 0; b < ds::kInterestCount; ++b) {
        if (mask & (1 << b)) parts << qs(ds::interestName(b));
    }
    return parts.join(QStringLiteral(" · "));
}

QString avgText(const ds::Diary& d) {
    if (d.scoreCnt <= 0) return QStringLiteral("暂无评分");
    return QStringLiteral("★ %1（%2 次评分）").arg(d.avgScore(), 0, 'f', 1).arg(d.scoreCnt);
}

QString listItemText(const ds::AppService& svc, const ds::Diary& d) {
    const QString author = qs(svc.userNameById(d.userId));
    return QString("%1\n%2 · %3 · %4 · %5 浏览")
        .arg(qs(d.title), author, sceneNameOf(svc, d.sceneId), avgText(d))
        .arg(d.heat);
}

QString resolveMedia(const ds::AppService& svc, const QString& rel) {
    return QDir::isAbsolutePath(rel) ? rel : qs(svc.dataDir()) + "/" + rel;
}

// 简单模态编辑器：调用 AppService 的 addDiary / updateDiary
class DiaryEditorDialog : public QDialog {
public:
    DiaryEditorDialog(ds::AppService& svc, int actorUserIndex, int diaryId, int defaultSceneId,
                      QWidget* parent = nullptr)
        : QDialog(parent), svc_(svc), actor_(actorUserIndex), diaryId_(diaryId) {
        setWindowTitle(diaryId > 0 ? QStringLiteral("编辑日记") : QStringLiteral("写日记"));
        setModal(true);
        resize(780, 660);
        setMinimumSize(700, 600);
        setStyleSheet(kQss);

        const ds::Diary* existing = diaryId > 0 ? svc_.diaryById(diaryId) : nullptr;
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(22, 18, 22, 18);
        root->setSpacing(12);
        auto* head = new QHBoxLayout();
        auto* titleLbl = new QLabel(diaryId > 0 ? QStringLiteral("编辑日记") : QStringLiteral("写一篇旅游日记"), this);
        titleLbl->setStyleSheet("font-size:20px;font-weight:bold;color:#1D2129;");
        head->addWidget(titleLbl);
        head->addStretch();
        auto* who = new QLabel(userIndexName(), this);
        who->setStyleSheet("font-size:12px;color:#86909C;");
        head->addWidget(who);
        root->addLayout(head);

        auto* form = new QFormLayout();
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form->setHorizontalSpacing(12);
        form->setVerticalSpacing(8);

        titleEdit_ = new QLineEdit(this);
        titleEdit_->setPlaceholderText(QStringLiteral("给这篇日记起个标题（建议包含目的地）"));
        titleEdit_->setMaxLength(160);
        form->addRow(QStringLiteral("标题"), titleEdit_);

        sceneBox_ = new QComboBox(this);
        sceneBox_->setMaxVisibleItems(18);
        for (int i = 0; i < svc_.sceneCount(); ++i) {
            const ds::SceneData& sc = svc_.scene(i);
            sceneBox_->addItem(qs(sc.meta.name) + "  ·  " + qs(sc.meta.type), sc.meta.id);
        }
        form->addRow(QStringLiteral("目的地"), sceneBox_);

        auto* tagWrap = new QWidget(this);
        auto* tagGrid = new QGridLayout(tagWrap);
        tagGrid->setContentsMargins(0, 0, 0, 0);
        tagGrid->setHorizontalSpacing(18);
        tagGrid->setVerticalSpacing(4);
        for (int b = 0; b < ds::kInterestCount; ++b) {
            auto* cb = new QCheckBox(qs(ds::interestName(b)), tagWrap);
            tagBoxes_[b] = cb;
            tagGrid->addWidget(cb, b / 4, b % 4);
        }
        form->addRow(QStringLiteral("兴趣标签"), tagWrap);

        auto* mediaRow = new QHBoxLayout();
        mediaEdit_ = new QLineEdit(this);
        mediaEdit_->setPlaceholderText(QStringLiteral("图片/视频相对路径，分号分隔；也可点右侧选择文件"));
        auto* pick = new QPushButton(QStringLiteral("选择图片/视频…"), this);
        auto* clearMedia = new QPushButton(QStringLiteral("清空"), this);
        clearMedia->setObjectName("ghost");
        connect(pick, &QPushButton::clicked, this, [this] { chooseMedia(); });
        connect(clearMedia, &QPushButton::clicked, this, [this] { mediaEdit_->clear(); });
        mediaRow->addWidget(mediaEdit_, 1);
        mediaRow->addWidget(pick);
        mediaRow->addWidget(clearMedia);
        form->addRow(QStringLiteral("媒体"), mediaRow);

        textEdit_ = new QPlainTextEdit(this);
        textEdit_->setPlaceholderText(QStringLiteral("记录这一路的风景、路线、美食和心情……"));
        textEdit_->setMinimumHeight(220);
        form->addRow(QStringLiteral("正文"), textEdit_);
        root->addLayout(form, 1);

        auto* note = new QLabel(QStringLiteral("提示：图片/视频会复制到 data/media/ 并只保存相对路径；正文可写多行。"), this);
        note->setStyleSheet("font-size:12px;color:#86909C;");
        root->addWidget(note);

        auto* btns = new QHBoxLayout();
        btns->addStretch();
        auto* cancel = new QPushButton(QStringLiteral("取消"), this);
        cancel->setObjectName("ghost");
        auto* saveBtn = new QPushButton(QStringLiteral("保存日记"), this);
        saveBtn->setObjectName("primary");
        connect(cancel, &QPushButton::clicked, this, [this] { reject(); });
        connect(saveBtn, &QPushButton::clicked, this, [this] { save(); });
        btns->addWidget(cancel);
        btns->addWidget(saveBtn);
        root->addLayout(btns);

        if (existing) {
            titleEdit_->setText(qs(existing->title));
            textEdit_->setPlainText(qs(existing->text));
            mediaEdit_->setText(qs(existing->media));
            for (int b = 0; b < ds::kInterestCount; ++b) {
                if (tagBoxes_[b]) tagBoxes_[b]->setChecked((existing->tags & (1 << b)) != 0);
            }
            const int si = sceneBox_->findData(existing->sceneId);
            if (si >= 0) sceneBox_->setCurrentIndex(si);
        } else {
            const int si = sceneBox_->findData(defaultSceneId);
            if (si >= 0) sceneBox_->setCurrentIndex(si);
            if (actor_ >= 0 && actor_ < svc_.userCount()) {
                const int m = svc_.user(actor_).interests;
                for (int b = 0; b < ds::kInterestCount; ++b) {
                    if (tagBoxes_[b]) tagBoxes_[b]->setChecked((m & (1 << b)) != 0);
                }
            }
        }
    }

    int savedId() const { return savedId_; }

private:
    QString userIndexName() const {
        if (actor_ < 0 || actor_ >= svc_.userCount()) return QStringLiteral("未登录");
        const ds::User& u = svc_.user(actor_);
        return qs(u.name) + QStringLiteral("（") + qs(u.role) + QStringLiteral("）");
    }

    void chooseMedia() {
        const QStringList files = QFileDialog::getOpenFileNames(
            this, QStringLiteral("选择图片或视频"), QString(),
            QStringLiteral("图片/视频 (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.mp4 *.mov *.avi);;所有文件 (*.*)"));
        for (const QString& f : files) {
            std::string err;
            const std::string rel = svc_.importMedia(f.toStdString(), &err);
            if (rel.empty()) {
                QMessageBox::warning(this, QStringLiteral("导入失败"),
                                     QString::fromStdString(err));
                continue;
            }
            QString cur = mediaEdit_->text().trimmed();
            if (!cur.isEmpty() && !cur.endsWith(';')) cur += ';';
            cur += qs(rel);
            mediaEdit_->setText(cur);
        }
    }

    void save() {
        ds::Diary d;
        d.title = titleEdit_->text().trimmed().toStdString();
        d.text = textEdit_->toPlainText().toStdString();
        d.media = mediaEdit_->text().trimmed().toStdString();
        d.sceneId = sceneBox_->currentData().toInt();
        int mask = 0;
        for (int b = 0; b < ds::kInterestCount; ++b) {
            if (tagBoxes_[b] && tagBoxes_[b]->isChecked()) mask |= (1 << b);
        }
        d.tags = mask;
        std::string err;
        if (diaryId_ > 0) {
            if (svc_.updateDiary(actor_, diaryId_, d, &err)) {
                savedId_ = diaryId_;
                accept();
            } else {
                QMessageBox::warning(this, QStringLiteral("保存失败"), QString::fromStdString(err));
            }
        } else {
            if (actor_ < 0 || actor_ >= svc_.userCount()) {
                QMessageBox::warning(this, QStringLiteral("请先登录"), QStringLiteral("登录后才能写日记。"));
                return;
            }
            const int uid = svc_.user(actor_).id;
            const int id = svc_.addDiary(uid, d, &err);
            if (id > 0) {
                savedId_ = id;
                accept();
            } else {
                QMessageBox::warning(this, QStringLiteral("保存失败"), QString::fromStdString(err));
            }
        }
    }

    ds::AppService& svc_;
    int actor_ = -1;
    int diaryId_ = -1;
    int savedId_ = -1;
    QLineEdit* titleEdit_ = nullptr;
    QComboBox* sceneBox_ = nullptr;
    QLineEdit* mediaEdit_ = nullptr;
    QPlainTextEdit* textEdit_ = nullptr;
    QCheckBox* tagBoxes_[ds::kInterestCount] = {nullptr, nullptr, nullptr, nullptr,
                                                nullptr, nullptr, nullptr, nullptr};
};

}  // namespace

DiaryDialog::DiaryDialog(ds::AppService& svc, int currentUserIndex, int currentSceneId,
                         QWidget* parent)
    : QDialog(parent), svc_(svc), userIndex_(currentUserIndex), defaultSceneId_(currentSceneId) {
    setWindowTitle(QStringLiteral("旅游日记 · 行迹"));
    setModal(true);
    resize(1080, 720);
    setMinimumSize(940, 620);
    buildUi();
    updateUserLabel();
    reloadList();
}

void DiaryDialog::buildUi() {
    setStyleSheet(kQss);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 16);
    root->setSpacing(12);

    auto* header = new QHBoxLayout();
    auto* titleLbl = new QLabel(QStringLiteral("旅游日记"), this);
    titleLbl->setStyleSheet("font-size:24px;font-weight:bold;color:#1D2129;");
    auto* sub = new QLabel(QStringLiteral("记录旅途 · 浏览 · 评分 · 搜索 · 推荐 · 旅游动画"), this);
    sub->setStyleSheet("font-size:12px;color:#86909C;");
    userLabel_ = new QLabel(this);
    userLabel_->setStyleSheet("font-size:12px;color:#4E5969;");
    auto* closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    closeBtn->setObjectName("ghost");
    connect(closeBtn, &QPushButton::clicked, this, [this] { reject(); });
    header->addWidget(titleLbl);
    header->addWidget(sub);
    header->addStretch();
    header->addWidget(userLabel_);
    header->addSpacing(8);
    header->addWidget(closeBtn);
    root->addLayout(header);

    auto* bar = new QHBoxLayout();
    bar->setSpacing(8);
    search_ = new QLineEdit(this);
    search_->setPlaceholderText(QStringLiteral("搜索日记标题或正文…"));
    search_->setClearButtonEnabled(true);
    search_->setMinimumWidth(260);
    searchMode_ = new QComboBox(this);
    searchMode_->addItem(QStringLiteral("全文检索"));
    searchMode_->addItem(QStringLiteral("标题精确"));
    searchMode_->setFixedWidth(106);
    sort_ = new QComboBox(this);
    sort_->addItem(QStringLiteral("按目的地排序"));
    sort_->addItem(QStringLiteral("按热度排序"));
    sort_->addItem(QStringLiteral("按评分排序"));
    sort_->setFixedWidth(126);
    recommendBtn_ = new QPushButton(QStringLiteral("推荐"), this);
    recommendBtn_->setCheckable(true);
    recommendBtn_->setToolTip(QStringLiteral("按用户兴趣、评分与热度推荐日记 Top 10"));
    mineBtn_ = new QPushButton(QStringLiteral("我的日记"), this);
    mineBtn_->setCheckable(true);
    compressBtn_ = new QPushButton(QStringLiteral("本机存档"), this);
    compressBtn_->setObjectName("ghost");
    compressBtn_->setToolTip(QStringLiteral("在本机保存压缩备份，离线也能校验"));
    newBtn_ = new QPushButton(QStringLiteral("写日记"), this);
    newBtn_->setObjectName("primary");
    bar->addWidget(search_);
    bar->addWidget(searchMode_);
    bar->addWidget(sort_);
    bar->addStretch();
    bar->addWidget(recommendBtn_);
    bar->addWidget(mineBtn_);
    bar->addWidget(compressBtn_);
    bar->addWidget(newBtn_);
    root->addLayout(bar);

    auto* body = new QHBoxLayout();
    body->setSpacing(12);
    auto* left = new QVBoxLayout();
    left->setSpacing(6);
    listHint_ = new QLabel(QStringLiteral("共 0 条"), this);
    listHint_->setStyleSheet("font-size:12px;color:#86909C;");
    left->addWidget(listHint_);
    list_ = new QListWidget(this);
    list_->setMinimumWidth(340);
    list_->setMaximumWidth(400);
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    left->addWidget(list_, 1);
    body->addLayout(left, 0);

    auto* card = new QWidget(this);
    card->setObjectName("detailCard");
    auto* dl = new QVBoxLayout(card);
    dl->setContentsMargins(20, 16, 20, 16);
    dl->setSpacing(7);
    title_ = new QLabel(QStringLiteral("选择左侧日记查看"), this);
    title_->setWordWrap(true);
    title_->setStyleSheet("font-size:21px;font-weight:bold;color:#1D2129;");
    meta_ = new QLabel(this);
    meta_->setWordWrap(true);
    meta_->setStyleSheet("font-size:12px;color:#86909C;");
    tags_ = new QLabel(this);
    tags_->setWordWrap(true);
    tags_->setStyleSheet("font-size:12px;color:#1677FF;");
    media_ = new QLabel(this);
    media_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    media_->setMaximumHeight(150);
    media_->hide();
    text_ = new QTextBrowser(this);
    text_->setOpenExternalLinks(false);
    text_->setMinimumHeight(150);
    comp_ = new QLabel(this);
    comp_->setWordWrap(true);
    comp_->setStyleSheet("font-size:12px;color:#86909C;");
    dl->addWidget(title_);
    dl->addWidget(meta_);
    dl->addWidget(tags_);
    dl->addWidget(media_);
    dl->addWidget(text_, 1);
    dl->addWidget(comp_);

    auto* rateRow = new QHBoxLayout();
    rateRow->setSpacing(8);
    auto* rateLbl = new QLabel(QStringLiteral("评分"), this);
    rateLbl->setStyleSheet("font-size:12px;color:#4E5969;");
    rateBox_ = new QComboBox(this);
    for (int s = 5; s >= 1; --s) rateBox_->addItem(QString("%1 分").arg(s), s);
    rateBox_->setFixedWidth(74);
    rateBtn_ = new QPushButton(QStringLiteral("提交评分"), this);
    aigcBtn_ = new QPushButton(QStringLiteral("预览旅游动画"), this);
    aigcBtn_->setObjectName("primary");
    aigcBtn_->setToolTip(QStringLiteral("在窗口内预览旅游分镜；目前不导出视频"));
    verifyBtn_ = new QPushButton(QStringLiteral("校验存档"), this);
    rateRow->addWidget(rateLbl);
    rateRow->addWidget(rateBox_);
    rateRow->addWidget(rateBtn_);
    rateRow->addStretch();
    rateRow->addWidget(verifyBtn_);
    rateRow->addWidget(aigcBtn_);
    dl->addLayout(rateRow);

    auto* editRow = new QHBoxLayout();
    editRow->setSpacing(8);
    editBtn_ = new QPushButton(QStringLiteral("编辑"), this);
    deleteBtn_ = new QPushButton(QStringLiteral("删除"), this);
    editRow->addWidget(editBtn_);
    editRow->addWidget(deleteBtn_);
    editRow->addStretch();
    dl->addLayout(editRow);
    body->addWidget(card, 1);
    root->addLayout(body, 1);

    connect(search_, &QLineEdit::textChanged, this, [this](const QString&) { onSearchChanged(); });
    connect(searchMode_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!search_->text().trimmed().isEmpty()) reloadList();
            });
    connect(sort_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { onSortChanged(); });
    connect(recommendBtn_, &QPushButton::clicked, this, [this] { onRecommendClicked(); });
    connect(mineBtn_, &QPushButton::clicked, this, [this] { onMineClicked(); });
    connect(newBtn_, &QPushButton::clicked, this, [this] { onNewDiary(); });
    connect(compressBtn_, &QPushButton::clicked, this, [this] { onCompressAll(); });
    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) { onCurrentItemChanged(row); });
    connect(rateBtn_, &QPushButton::clicked, this, [this] { onRate(); });
    connect(aigcBtn_, &QPushButton::clicked, this, [this] { onAigc(); });
    connect(editBtn_, &QPushButton::clicked, this, [this] { onEditDiary(); });
    connect(deleteBtn_, &QPushButton::clicked, this, [this] { onDeleteDiary(); });
    connect(verifyBtn_, &QPushButton::clicked, this, [this] { onVerifyComp(); });
    clearDetail();
}

void DiaryDialog::updateUserLabel() {
    if (!userLabel_) return;
    if (userIndex_ >= 0 && userIndex_ < svc_.userCount()) {
        const ds::User& u = svc_.user(userIndex_);
        userLabel_->setText(QStringLiteral("当前：%1（%2）").arg(qs(u.name), qs(u.role)));
    } else {
        userLabel_->setText(QStringLiteral("未登录 · 可浏览/搜索；登录后可写日记与评分"));
    }
}

void DiaryDialog::fillList(const ds::Vector<int>& ids, const QString& hint, int selectId) {
    updating_ = true;
    list_->blockSignals(true);
    list_->clear();
    QListWidgetItem* selected = nullptr;
    for (int id : ids) {
        const ds::Diary* d = svc_.diaryById(id);
        if (!d) continue;
        auto* item = new QListWidgetItem(listItemText(svc_, *d), list_);
        item->setData(Qt::UserRole, id);
        item->setSizeHint(QSize(0, 60));
        if (id == selectId) selected = item;
    }
    if (!selected && list_->count() > 0) selected = list_->item(0);
    if (selected) list_->setCurrentItem(selected);
    list_->blockSignals(false);
    updating_ = false;
    listHint_->setText(hint);
    if (selected) {
        currentDiaryId_ = selected->data(Qt::UserRole).toInt();
        showDetail(currentDiaryId_, false);
    } else {
        clearDetail();
    }
}

void DiaryDialog::reloadList() {
    const QString q = search_->text().trimmed();
    const int sortKey = sort_->currentIndex();
    const bool searching = !q.isEmpty();
    sort_->setEnabled(!searching);
    ds::Vector<int> ids;
    QString hint;
    if (searching) {
        if (searchMode_->currentIndex() == 1) {
            int id = -1;
            if (svc_.findDiaryByName(q.toStdString(), id)) {
                ids.push_back(id);
                hint = QStringLiteral("标题精确匹配 · 1 条");
            } else {
                hint = QStringLiteral("没有找到标题完全匹配的日记");
            }
        } else {
            svc_.searchDiaries(q.toStdString(), 200, ids);
            hint = QStringLiteral("全文检索 “%1” · %2 条").arg(q).arg(static_cast<int>(ids.size()));
            if (ids.empty()) hint = QStringLiteral("没有找到包含 “%1” 的日记").arg(q);
        }
    } else if (recommendMode_) {
        svc_.recommendDiaries(userIndex_, 10, ids);
    hint = userIndex_ >= 0 ? QStringLiteral("为你推荐 Top 10 · 按兴趣标签和评分/热度")
                               : QStringLiteral("热门推荐 Top 10 · 未登录按评分/热度");
    } else if (myOnly_ && userIndex_ >= 0 && userIndex_ < svc_.userCount()) {
        svc_.listUserDiaries(svc_.user(userIndex_).id, sortKey, 0, ids);
        hint = QStringLiteral("我的日记 · %1 条").arg(static_cast<int>(ids.size()));
    } else {
        static const char* kSortNames[] = {"按目的地", "按热度", "按评分"};
        svc_.listDiaries(sortKey, 0, ids);
        hint = QStringLiteral("共 %1 条 · %2").arg(static_cast<int>(ids.size()))
                   .arg(QString::fromUtf8(kSortNames[qBound(0, sortKey, 2)]));
    }
    fillList(ids, hint, currentDiaryId_);
}

void DiaryDialog::clearDetail() {
    currentDiaryId_ = -1;
    title_->setText(QStringLiteral("选择左侧日记查看"));
    meta_->clear();
    tags_->clear();
    media_->clear();
    media_->hide();
    text_->clear();
    comp_->clear();
    rateBox_->setEnabled(false);
    rateBtn_->setEnabled(false);
    aigcBtn_->setEnabled(false);
    editBtn_->setEnabled(false);
    deleteBtn_->setEnabled(false);
    verifyBtn_->setEnabled(false);
}

void DiaryDialog::onCurrentItemChanged(int row) {
    if (updating_ || row < 0) return;
    QListWidgetItem* item = list_->item(row);
    if (!item) return;
    const int id = item->data(Qt::UserRole).toInt();
    currentDiaryId_ = id;
    showDetail(id, true);
    if (const ds::Diary* d = svc_.diaryById(id)) item->setText(listItemText(svc_, *d));
}

void DiaryDialog::showDetail(int diaryId, bool countView) {
    if (countView) svc_.viewDiary(diaryId);
    const ds::Diary* d = svc_.diaryById(diaryId);
    if (!d) {
        clearDetail();
        return;
    }
    currentDiaryId_ = diaryId;
    title_->setText(qs(d->title));
    const QString author = qs(svc_.userNameById(d->userId));
    const QString scene = sceneNameOf(svc_, d->sceneId);
    const QString date = dateOf(d->createdAt);
    meta_->setText(QStringLiteral("%1 · %2%3 · %4 · %5 浏览")
                       .arg(author)
                       .arg(scene)
                       .arg(date.isEmpty() ? QString() : " · " + date)
                       .arg(avgText(*d))
                       .arg(d->heat));
    const QString tg = tagsText(d->tags);
    tags_->setText(tg.isEmpty() ? QStringLiteral("未设置兴趣标签") : QStringLiteral("兴趣标签：") + tg);

    // 第一张图片作为封面缩略图；视频等只显示文件名
    media_->clear();
    media_->hide();
    QStringList allMedia = qs(d->media).split(';', Qt::SkipEmptyParts);
    bool shownImage = false;
    for (const QString& raw : allMedia) {
        const QString rel = raw.trimmed();
        if (rel.isEmpty()) continue;
        const QFileInfo fi(resolveMedia(svc_, rel));
        const QString suffix = fi.suffix().toLower();
        if (!shownImage && (suffix == "png" || suffix == "jpg" || suffix == "jpeg" ||
                            suffix == "webp" || suffix == "bmp" || suffix == "gif")) {
            QPixmap pm(fi.absoluteFilePath());
            if (!pm.isNull()) {
                media_->setPixmap(pm.scaledToHeight(140, Qt::SmoothTransformation));
                media_->show();
                shownImage = true;
            }
        }
    }
    if (!shownImage && !allMedia.isEmpty()) {
        media_->setText(QStringLiteral("媒体：") + allMedia.join(QStringLiteral(" · ")));
        media_->show();
    }
    text_->setPlainText(qs(d->text));

    if (!d->comp.empty()) {
        const int compBytes = static_cast<int>(ds::base64Decode(d->comp).size());
        const int textBytes = static_cast<int>(d->text.size());
        const double pct = textBytes > 0 ? 100.0 * compBytes / textBytes : 0.0;
        comp_->setText(QStringLiteral("本机存档：原 %1 B → 压缩后 %2 B（%3%）；占用 %4 B")
                           .arg(textBytes).arg(compBytes).arg(pct, 0, 'f', 1).arg(static_cast<int>(d->comp.size())));
    } else {
        comp_->setText(QStringLiteral("本机存档：尚未生成（点顶部“本机存档”生成）"));
    }

    const bool logged = userIndex_ >= 0 && userIndex_ < svc_.userCount();
    const bool canModify = svc_.canModifyDiary(userIndex_, diaryId);
    rateBox_->setEnabled(logged);
    rateBtn_->setEnabled(logged);
    rateBtn_->setToolTip(logged ? QStringLiteral("为这篇日记打 1–5 分") : QStringLiteral("登录后可评分"));
    aigcBtn_->setEnabled(true);
    editBtn_->setEnabled(canModify);
    deleteBtn_->setEnabled(canModify);
    editBtn_->setToolTip(canModify ? QStringLiteral("编辑这篇日记") : QStringLiteral("只能编辑自己的日记（管理员除外）"));
    deleteBtn_->setToolTip(canModify ? QStringLiteral("删除这篇日记") : QStringLiteral("只能删除自己的日记（管理员除外）"));
    verifyBtn_->setEnabled(!d->comp.empty());
}

void DiaryDialog::onSearchChanged() {
    if (!search_->text().trimmed().isEmpty()) {
        if (recommendMode_) {
            recommendMode_ = false;
            QSignalBlocker b(recommendBtn_);
            recommendBtn_->setChecked(false);
        }
        if (myOnly_) {
            myOnly_ = false;
            QSignalBlocker b(mineBtn_);
            mineBtn_->setChecked(false);
        }
    }
    reloadList();
}

void DiaryDialog::onSortChanged() {
    if (!search_->text().trimmed().isEmpty()) return;
    if (recommendMode_) {
        recommendMode_ = false;
        QSignalBlocker b(recommendBtn_);
        recommendBtn_->setChecked(false);
    }
    reloadList();
}

void DiaryDialog::onRecommendClicked() {
    recommendMode_ = recommendBtn_->isChecked();
    if (recommendMode_) {
        myOnly_ = false;
        {
            QSignalBlocker b(mineBtn_);
            mineBtn_->setChecked(false);
        }
        {
            QSignalBlocker b(search_);
            search_->clear();
        }
    }
    reloadList();
}

void DiaryDialog::onMineClicked() {
    if (mineBtn_->isChecked()) {
        if (userIndex_ < 0 || userIndex_ >= svc_.userCount()) {
            {
                QSignalBlocker b(mineBtn_);
                mineBtn_->setChecked(false);
            }
            QMessageBox::information(this, QStringLiteral("请先登录"),
                                     QStringLiteral("登录后才能查看“我的日记”。\n请关闭本窗口，点击左上角账号入口登录。"));
            return;
        }
        myOnly_ = true;
        recommendMode_ = false;
        {
            QSignalBlocker b(recommendBtn_);
            recommendBtn_->setChecked(false);
        }
        {
            QSignalBlocker b(search_);
            search_->clear();
        }
    } else {
        myOnly_ = false;
    }
    reloadList();
}

void DiaryDialog::onNewDiary() {
    if (userIndex_ < 0 || userIndex_ >= svc_.userCount()) {
        QMessageBox::information(this, QStringLiteral("请先登录"),
                                 QStringLiteral("登录后才能写日记。\n请关闭本窗口，点击左上角账号入口登录。"));
        return;
    }
    DiaryEditorDialog dlg(svc_, userIndex_, 0, defaultSceneId_, this);
    if (dlg.exec() == QDialog::Accepted) {
        recommendMode_ = false;
        myOnly_ = false;
        {
            QSignalBlocker b(recommendBtn_);
            recommendBtn_->setChecked(false);
        }
        {
            QSignalBlocker b(mineBtn_);
            mineBtn_->setChecked(false);
        }
        {
            QSignalBlocker b(search_);
            search_->clear();
        }
        currentDiaryId_ = dlg.savedId();
        reloadList();
    }
}

void DiaryDialog::onEditDiary() {
    if (currentDiaryId_ < 0) return;
    if (!svc_.canModifyDiary(userIndex_, currentDiaryId_)) {
        QMessageBox::information(this, QStringLiteral("无法编辑"), QStringLiteral("只能编辑自己的日记（管理员除外）。"));
        return;
    }
    const int id = currentDiaryId_;
    DiaryEditorDialog dlg(svc_, userIndex_, id, defaultSceneId_, this);
    if (dlg.exec() == QDialog::Accepted) {
        currentDiaryId_ = id;
        reloadList();
    }
}

void DiaryDialog::onDeleteDiary() {
    if (currentDiaryId_ < 0) return;
    const int id = currentDiaryId_;
    const ds::Diary* d = svc_.diaryById(id);
    if (!d) return;
    if (!svc_.canModifyDiary(userIndex_, id)) {
        QMessageBox::information(this, QStringLiteral("无法删除"), QStringLiteral("只能删除自己的日记（管理员除外）。"));
        return;
    }
    const auto ans = QMessageBox::question(
        this, QStringLiteral("删除日记"),
        QStringLiteral("确定删除《%1》吗？该操作不可撤销。").arg(qs(d->title)));
    if (ans != QMessageBox::Yes) return;
    std::string err;
    if (!svc_.deleteDiary(userIndex_, id, &err)) {
        QMessageBox::warning(this, QStringLiteral("删除失败"), QString::fromStdString(err));
        return;
    }
    currentDiaryId_ = -1;
    reloadList();
}

void DiaryDialog::onRate() {
    if (currentDiaryId_ < 0) return;
    if (userIndex_ < 0 || userIndex_ >= svc_.userCount()) {
        QMessageBox::information(this, QStringLiteral("请先登录"),
                                 QStringLiteral("登录后才能评分。\n请关闭本窗口，点击左上角账号入口登录。"));
        return;
    }
    const int score = rateBox_->currentData().toInt();
    std::string err;
    if (!svc_.rateDiary(currentDiaryId_, score, &err)) {
        QMessageBox::warning(this, QStringLiteral("评分失败"), QString::fromStdString(err));
        return;
    }
    const int id = currentDiaryId_;
    reloadList();
    QMessageBox::information(this, QStringLiteral("评分成功"),
                             QStringLiteral("已打 %1 分；当前平均分 %2。")
                                 .arg(score)
                                 .arg(avgText(*svc_.diaryById(id))));
}

void DiaryDialog::onAigc() {
    if (currentDiaryId_ < 0) return;
    AigcDialog dlg(svc_, currentDiaryId_, this);
    dlg.exec();
}

void DiaryDialog::onVerifyComp() {
    if (currentDiaryId_ < 0) return;
    std::string out;
    std::string err;
    if (!svc_.decompressDiary(currentDiaryId_, out, &err)) {
        QMessageBox::warning(this, QStringLiteral("存档校验失败"), QString::fromStdString(err));
        return;
    }
    const ds::Diary* d = svc_.diaryById(currentDiaryId_);
    const bool same = d && out == d->text;
    if (same) {
        QMessageBox::information(this, QStringLiteral("校验存档"),
                                 QStringLiteral("存档校验成功，与原文完全一致（%1 字节）。")
                                     .arg(static_cast<int>(out.size())));
    } else {
        QMessageBox::warning(this, QStringLiteral("校验存档"), QStringLiteral("存档内容与原文不一致，请重新生成存档。"));
    }
}

void DiaryDialog::onCompressAll() {
    std::string err;
    if (!svc_.compressAllDiaries(&err)) {
        QMessageBox::warning(this, QStringLiteral("存档失败"), QString::fromStdString(err));
        return;
    }
    int raw = 0, packed = 0;
    ds::Vector<int> ids;
    svc_.listDiaries(ds::kDiaryByHeat, 0, ids);
    for (int id : ids) {
        const ds::Diary* d = svc_.diaryById(id);
        if (!d) continue;
        raw += static_cast<int>(d->text.size());
        packed += static_cast<int>(ds::base64Decode(d->comp).size());
    }
    reloadList();
    QMessageBox::information(this, QStringLiteral("本机存档"),
                             QStringLiteral("已为 %1 条日记生成压缩备份。\n原文 %2 B → 压缩后 %3 B（%4%）。")
                                 .arg(static_cast<int>(ids.size()))
                                 .arg(raw).arg(packed)
                                 .arg(raw > 0 ? 100.0 * packed / raw : 0.0, 0, 'f', 1));
}

void DiaryDialog::applySearch(int searchMode, const QString& query) {
    recommendMode_ = false;
    myOnly_ = false;
    {
        QSignalBlocker b(recommendBtn_);
        recommendBtn_->setChecked(false);
    }
    {
        QSignalBlocker b(mineBtn_);
        mineBtn_->setChecked(false);
    }
    {
        QSignalBlocker b(searchMode_);
        searchMode_->setCurrentIndex(searchMode == 1 ? 1 : 0);
    }
    {
        QSignalBlocker b(search_);
        search_->setText(query);
    }
    reloadList();
}

void DiaryDialog::showRecommendForDemo() {
    recommendMode_ = true;
    myOnly_ = false;
    {
        QSignalBlocker b(recommendBtn_);
        recommendBtn_->setChecked(true);
    }
    {
        QSignalBlocker b(mineBtn_);
        mineBtn_->setChecked(false);
    }
    {
        QSignalBlocker b(search_);
        search_->clear();
    }
    reloadList();
}

void DiaryDialog::showMyForDemo() {
    if (userIndex_ < 0 || userIndex_ >= svc_.userCount()) return;
    myOnly_ = true;
    recommendMode_ = false;
    {
        QSignalBlocker b(recommendBtn_);
        recommendBtn_->setChecked(false);
    }
    {
        QSignalBlocker b(mineBtn_);
        mineBtn_->setChecked(true);
    }
    {
        QSignalBlocker b(search_);
        search_->clear();
    }
    reloadList();
}

void DiaryDialog::openDiaryForDemo(int diaryId) {
    if (!svc_.diaryById(diaryId)) return;
    recommendMode_ = false;
    myOnly_ = false;
    {
        QSignalBlocker b(recommendBtn_);
        recommendBtn_->setChecked(false);
    }
    {
        QSignalBlocker b(mineBtn_);
        mineBtn_->setChecked(false);
    }
    {
        QSignalBlocker b(search_);
        search_->clear();
    }
    currentDiaryId_ = diaryId;
    reloadList();
}

void DiaryDialog::openNewForDemo() {
    if (userIndex_ < 0 || userIndex_ >= svc_.userCount()) return;
    auto* dlg = new DiaryEditorDialog(svc_, userIndex_, 0, defaultSceneId_, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    connect(dlg, &QDialog::accepted, this, [this, dlg] {
        currentDiaryId_ = dlg->savedId();
        recommendMode_ = false;
        myOnly_ = false;
        {
            QSignalBlocker b(recommendBtn_);
            recommendBtn_->setChecked(false);
        }
        {
            QSignalBlocker b(mineBtn_);
            mineBtn_->setChecked(false);
        }
        {
            QSignalBlocker b(search_);
            search_->clear();
        }
        reloadList();
    });
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

}  // namespace ui
