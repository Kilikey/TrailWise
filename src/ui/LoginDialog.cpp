#include "ui/LoginDialog.h"

#include <QColor>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "service/AppService.h"
#include "ui/Theme.h"
#include "ui/Widgets.h"

namespace ui {
namespace {

QString qs(const std::string& s) { return QString::fromUtf8(s.c_str()); }

QLabel* mkLabel(const QString& text, int px, const QColor& color, bool bold = false) {
    auto* l = new QLabel(text);
    l->setStyleSheet(QString("QLabel{font-size:%1px;color:%2;font-weight:%3;background:transparent;}")
                         .arg(px)
                         .arg(color.name(QColor::HexRgb))
                         .arg(bold ? "bold" : "normal"));
    l->setAttribute(Qt::WA_TranslucentBackground);
    return l;
}

QPushButton* mkPrimary(const QString& text, QWidget* parent) {
    auto* b = new QPushButton(text, parent);
    b->setStyleSheet(
        "QPushButton{background:#1677FF;color:#FFFFFF;border:none;border-radius:10px;"
        "padding:0 16px;font-size:13px;font-weight:bold;}"
        "QPushButton:hover{background:#0E6AE8;}"
        "QPushButton:pressed{background:#0B5CD0;}");
    b->setFixedHeight(38);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QPushButton* mkGhost(const QString& text, QWidget* parent) {
    auto* b = new QPushButton(text, parent);
    b->setStyleSheet(
        "QPushButton{background:#F2F4F8;color:#1D2129;border:none;border-radius:10px;"
        "padding:0 16px;font-size:13px;}"
        "QPushButton:hover{background:#E9EDF4;}");
    b->setFixedHeight(38);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QString roleText(const std::string& role) {
    if (role == "admin") return QStringLiteral("管理员");
    if (role == "user") return QStringLiteral("普通用户");
    return qs(role);
}

}  // namespace

LoginDialog::LoginDialog(ds::AppService* svc, int currentUser, bool startRegister, QWidget* parent)
    : QDialog(parent), svc_(svc), currentUser_(currentUser) {
    setWindowTitle(QStringLiteral("登录 / 注册 · 行迹"));
    setModal(true);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setFixedWidth(470);
    setStyleSheet(
        "QDialog{background:#FFFFFF;}"
        "QLineEdit{background:#F5F7FA;border:1px solid #E5E8EF;border-radius:9px;"
        "padding:8px 10px;font-size:13px;color:#1D2129;selection-background-color:#1677FF;}"
        "QLineEdit:focus{border:1px solid #1677FF;background:#FFFFFF;}");

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 22);
    root->setSpacing(8);

    root->addWidget(mkLabel(QStringLiteral("登录行迹"), 22, theme::ink(), true));
    root->addWidget(mkLabel(QStringLiteral("多用户系统 · 口令以 salt + SHA-256 保存"), 12, theme::muted()));

    if (svc_ && currentUser_ >= 0 && currentUser_ < svc_->userCount()) {
        const ds::User& u = svc_->user(currentUser_);
        auto* row = new QWidget(this);
        auto* hl = new QHBoxLayout(row);
        hl->setContentsMargins(0, 6, 0, 2);
        hl->addWidget(mkLabel(QString("当前用户：%1（%2）").arg(qs(u.name)).arg(roleText(u.role)), 12,
                              theme::ink2()),
                      1);
        auto* out = mkGhost(QStringLiteral("退出登录"), row);
        out->setFixedHeight(30);
        out->setFixedWidth(88);
        connect(out, &QPushButton::clicked, this, [this] {
            selectedUser_ = -1;
            changed_ = true;
            registered_ = false;
            accept();
        });
        hl->addWidget(out, 0);
        root->addWidget(row);
    }
    root->addSpacing(2);

    stack_ = new QStackedWidget(this);
    stack_->addWidget(buildLoginPage());
    stack_->addWidget(buildRegisterPage());
    root->addWidget(stack_);

    auto* hint = mkLabel(
        QStringLiteral("演示账号初始密码：TrailWise@2026（闭君耀 / 石同学 / 王同学 等，详见 docs/测试账号.md）"),
        11, theme::muted());
    hint->setWordWrap(true);
    root->addWidget(hint);

    switchPage(startRegister ? 1 : 0);
}

QWidget* LoginDialog::buildLoginPage() {
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 6, 0, 0);
    v->setSpacing(7);

    v->addWidget(mkLabel(QStringLiteral("用户名"), 12, theme::ink2()));
    loginName_ = new QLineEdit(page);
    loginName_->setPlaceholderText(QStringLiteral("登录名，如：闭君耀"));
    loginName_->setFixedHeight(38);
    v->addWidget(loginName_);

    v->addWidget(mkLabel(QStringLiteral("密码"), 12, theme::ink2()));
    loginPwd_ = new QLineEdit(page);
    loginPwd_->setEchoMode(QLineEdit::Password);
    loginPwd_->setPlaceholderText(QStringLiteral("初始密码见 docs/测试账号.md"));
    loginPwd_->setFixedHeight(38);
    v->addWidget(loginPwd_);

    loginError_ = mkLabel(QString(), 12, QColor(0xD9, 0x39, 0x39));
    loginError_->setMinimumHeight(18);
    v->addWidget(loginError_);

    auto* btns = new QHBoxLayout();
    btns->setSpacing(8);
    auto* loginBtn = mkPrimary(QStringLiteral("登录"), page);
    auto* regBtn = mkGhost(QStringLiteral("注册新账号"), page);
    btns->addWidget(loginBtn, 1);
    btns->addWidget(regBtn, 0);
    v->addLayout(btns);
    v->addStretch(1);

    connect(loginBtn, &QPushButton::clicked, this, &LoginDialog::attemptLogin);
    connect(regBtn, &QPushButton::clicked, this, [this] { switchPage(1); });
    connect(loginPwd_, &QLineEdit::returnPressed, this, &LoginDialog::attemptLogin);
    connect(loginName_, &QLineEdit::returnPressed, this, [this] { loginPwd_->setFocus(); });
    return page;
}

QWidget* LoginDialog::buildRegisterPage() {
    auto* page = new QWidget(this);
    auto* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 6, 0, 0);
    v->setSpacing(6);

    v->addWidget(mkLabel(QStringLiteral("用户名（注册后作为登录名）"), 12, theme::ink2()));
    regName_ = new QLineEdit(page);
    regName_->setPlaceholderText(QStringLiteral("例如：新同学"));
    regName_->setFixedHeight(38);
    v->addWidget(regName_);

    v->addWidget(mkLabel(QStringLiteral("密码（至少 6 位）"), 12, theme::ink2()));
    regPwd_ = new QLineEdit(page);
    regPwd_->setEchoMode(QLineEdit::Password);
    regPwd_->setFixedHeight(38);
    v->addWidget(regPwd_);

    v->addWidget(mkLabel(QStringLiteral("确认密码"), 12, theme::ink2()));
    regPwd2_ = new QLineEdit(page);
    regPwd2_->setEchoMode(QLineEdit::Password);
    regPwd2_->setFixedHeight(38);
    v->addWidget(regPwd2_);

    v->addWidget(mkLabel(QStringLiteral("兴趣（可多选；不选则按全部热门推荐）"), 12, theme::ink2()));
    auto* chipBox = new QWidget(page);
    auto* grid = new QGridLayout(chipBox);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(6);
    regChips_.clear();
    for (int bit = 0; bit < ds::kInterestCount; ++bit) {
        auto* chip = new ChipButton(qs(ds::interestName(bit)), chipBox);
        chip->setChecked(false);
        regChips_.push_back(chip);
        grid->addWidget(chip, bit / 4, bit % 4);
    }
    v->addWidget(chipBox);

    regError_ = mkLabel(QString(), 12, QColor(0xD9, 0x39, 0x39));
    regError_->setMinimumHeight(18);
    v->addWidget(regError_);

    auto* btns = new QHBoxLayout();
    btns->setSpacing(8);
    auto* regBtn = mkPrimary(QStringLiteral("注册并登录"), page);
    auto* backBtn = mkGhost(QStringLiteral("返回登录"), page);
    btns->addWidget(regBtn, 1);
    btns->addWidget(backBtn, 0);
    v->addLayout(btns);

    connect(regBtn, &QPushButton::clicked, this, &LoginDialog::attemptRegister);
    connect(backBtn, &QPushButton::clicked, this, [this] { switchPage(0); });
    connect(regPwd2_, &QLineEdit::returnPressed, this, &LoginDialog::attemptRegister);
    connect(regName_, &QLineEdit::returnPressed, this, [this] { regPwd_->setFocus(); });
    return page;
}

void LoginDialog::switchPage(int index) {
    if (!stack_) return;
    stack_->setCurrentIndex(index);
    if (loginError_) loginError_->clear();
    if (regError_) regError_->clear();
    fitPage();
    if (index == 0) {
        if (loginName_) loginName_->setFocus();
    } else if (regName_) {
        regName_->setFocus();
    }
}

void LoginDialog::fitPage() {
    if (!stack_) return;
    QWidget* page = stack_->currentWidget();
    if (!page) return;
    stack_->setFixedHeight(page->sizeHint().height());
    adjustSize();
}

void LoginDialog::attemptLogin() {
    if (!svc_) return;
    std::string err;
    const int idx = svc_->login(loginName_->text().trimmed().toStdString(),
                                loginPwd_->text().toStdString(), &err);
    if (idx < 0) {
        loginError_->setText(err.empty() ? QStringLiteral("登录失败") : qs(err));
        loginPwd_->clear();
        loginPwd_->setFocus();
        return;
    }
    loginError_->clear();
    selectedUser_ = idx;
    changed_ = true;
    registered_ = false;
    accept();
}

void LoginDialog::attemptRegister() {
    if (!svc_) return;
    if (regPwd_->text() != regPwd2_->text()) {
        regError_->setText(QStringLiteral("两次输入的密码不一致"));
        regPwd2_->clear();
        regPwd2_->setFocus();
        return;
    }
    int mask = 0;
    for (int bit = 0; bit < regChips_.size(); ++bit) {
        if (regChips_[bit]->isChecked()) mask |= (1 << bit);
    }
    std::string err;
    const int idx = svc_->registerUser(regName_->text().trimmed().toStdString(),
                                       regPwd_->text().toStdString(), mask, &err);
    if (idx < 0) {
        regError_->setText(err.empty() ? QStringLiteral("注册失败") : qs(err));
        return;
    }
    regError_->clear();
    selectedUser_ = idx;
    changed_ = true;
    registered_ = true;
    accept();
}

}  // namespace ui
