// 登录 / 注册对话框（F15）：用户名 + 口令；注册可选兴趣
#pragma once

#include <QAbstractButton>
#include <QDialog>
#include <QVector>

class QLabel;
class QLineEdit;
class QStackedWidget;
class QWidget;

namespace ds {
class AppService;
}

namespace ui {

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(ds::AppService* svc, int currentUser, bool startRegister = false,
                         QWidget* parent = nullptr);

    // 对话框关闭后的结果：
    //   changed()==false：保持原会话；changed()==true 时 selectedUser() 为 -1（退出）或用户下标
    int selectedUser() const { return selectedUser_; }
    bool changed() const { return changed_; }
    bool registered() const { return registered_; }

private:
    QWidget* buildLoginPage();
    QWidget* buildRegisterPage();
    void attemptLogin();
    void attemptRegister();
    void switchPage(int index);
    void fitPage();

    ds::AppService* svc_ = nullptr;
    int currentUser_ = -1;
    int selectedUser_ = -2;
    bool changed_ = false;
    bool registered_ = false;

    QStackedWidget* stack_ = nullptr;
    QLineEdit* loginName_ = nullptr;
    QLineEdit* loginPwd_ = nullptr;
    QLabel* loginError_ = nullptr;
    QLineEdit* regName_ = nullptr;
    QLineEdit* regPwd_ = nullptr;
    QLineEdit* regPwd2_ = nullptr;
    QLabel* regError_ = nullptr;
    QVector<QAbstractButton*> regChips_;
};

}  // namespace ui
