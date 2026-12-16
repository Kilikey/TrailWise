// 旅游日记：F10 精确查找 / F11 全文检索 / F12 排序 / F13 压缩 / F14 推荐 + AIGC 动画入口
#pragma once

#include <QDialog>
#include <QString>

#include "core/Vector.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTextBrowser;

namespace ds {
class AppService;
}

namespace ui {

class DiaryDialog : public QDialog {
public:
    DiaryDialog(ds::AppService& svc, int currentUserIndex, int currentSceneId,
                QWidget* parent = nullptr);

    // 调试 / 截图入口
    void applySearch(int searchMode, const QString& query);  // 0 全文 / 1 标题精确
    void showRecommendForDemo();
    void showMyForDemo();
    void openDiaryForDemo(int diaryId);
    void openNewForDemo();
    int currentDiaryId() const { return currentDiaryId_; }

private:
    void buildUi();
    void reloadList();
    void fillList(const ds::Vector<int>& ids, const QString& hint, int selectId);
    void showDetail(int diaryId, bool countView);
    void clearDetail();
    void updateUserLabel();
    void onSearchChanged();
    void onSortChanged();
    void onRecommendClicked();
    void onMineClicked();
    void onNewDiary();
    void onEditDiary();
    void onDeleteDiary();
    void onRate();
    void onAigc();
    void onVerifyComp();
    void onCompressAll();
    void onCurrentItemChanged(int row);

    ds::AppService& svc_;
    int userIndex_ = -1;
    int defaultSceneId_ = 1;
    int currentDiaryId_ = -1;
    bool recommendMode_ = false;
    bool myOnly_ = false;
    bool updating_ = false;

    QLineEdit* search_ = nullptr;
    QComboBox* searchMode_ = nullptr;
    QComboBox* sort_ = nullptr;
    QPushButton* recommendBtn_ = nullptr;
    QPushButton* mineBtn_ = nullptr;
    QPushButton* newBtn_ = nullptr;
    QPushButton* compressBtn_ = nullptr;
    QLabel* userLabel_ = nullptr;
    QLabel* listHint_ = nullptr;
    QListWidget* list_ = nullptr;

    QLabel* title_ = nullptr;
    QLabel* meta_ = nullptr;
    QLabel* tags_ = nullptr;
    QLabel* media_ = nullptr;
    QTextBrowser* text_ = nullptr;
    QLabel* comp_ = nullptr;
    QComboBox* rateBox_ = nullptr;
    QPushButton* rateBtn_ = nullptr;
    QPushButton* aigcBtn_ = nullptr;
    QPushButton* editBtn_ = nullptr;
    QPushButton* deleteBtn_ = nullptr;
    QPushButton* verifyBtn_ = nullptr;
};

}  // namespace ui
