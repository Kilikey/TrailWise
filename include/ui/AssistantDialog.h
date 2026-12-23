// 行迹小助手对话框：一句话 → 解析 → 一条可执行的路线方案
#pragma once

#include <QDialog>
#include <QString>
#include <functional>

#include "service/AiAssistant.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QCheckBox;

namespace ds {
class AppService;
}

namespace ui {

class AssistantDialog : public QDialog {
public:
    AssistantDialog(const ds::AppService& svc, int currentScene, int defaultDepart,
                    std::function<void(const ds::AssistantPlan&)> onApply, QWidget* parent = nullptr);

    void setQuery(const QString& text);
    void runQuery();

private:
    void buildUi();

    const ds::AppService& svc_;
    int currentScene_ = -1;
    int defaultDepart_ = 32;
    std::function<void(const ds::AssistantPlan&)> onApply_;
    ds::AssistantPlan plan_;
    QString aiSource_;
    QString aiExplanation_;

    QLineEdit* input_ = nullptr;
    QLabel* result_ = nullptr;
    QCheckBox* onlineBox_ = nullptr;
    QPushButton* alternateBtn_ = nullptr;
    QPushButton* applyBtn_ = nullptr;
    QPushButton* planBtn_ = nullptr;
    bool onlineBusy_ = false;
    bool cancelRequested_ = false;
};

}  // namespace ui
