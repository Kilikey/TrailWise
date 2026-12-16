// AIGC 旅游动画：可配置外部模型生成分镜字幕；未配置/失败时走本地 Qt 动画兜底
#pragma once

#include <QDialog>
#include <QString>

class QPushButton;

namespace ds {
class AppService;
}

namespace ui {

class AigcCanvas;

class AigcDialog : public QDialog {
public:
    AigcDialog(const ds::AppService& svc, int diaryId, QWidget* parent = nullptr);
    bool usedRemote() const { return usedRemote_; }
    QString provider() const { return provider_; }

private:
    const ds::AppService& svc_;
    int diaryId_ = -1;
    bool usedRemote_ = false;
    QString provider_;
    AigcCanvas* canvas_ = nullptr;
    QPushButton* pauseBtn_ = nullptr;
};

}  // namespace ui
