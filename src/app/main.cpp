#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QLabel>
#include <QPalette>
#include <QStringList>
#include <QStyleFactory>
#include <QTimer>

#include "ui/MainWindow.h"

namespace {

// 数据目录：优先 exe 同级 data/，其次源码根目录（开发时从 build/ 运行）
QString findDataDir() {
    const QString base = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        base + "/data",
        base + "/../data",
        base + "/../../data",
    };
    for (const QString& c : candidates) {
        if (QDir(c).exists() && QFileInfo::exists(c + "/scenes.csv")) return QDir(c).absolutePath();
    }
    return base + "/data";
}

}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) app.setStyle(fusion);
    QPalette pal = app.palette();
    pal.setColor(QPalette::Window, QColor(QStringLiteral("#FAFAF9")));
    pal.setColor(QPalette::WindowText, QColor(QStringLiteral("#242424")));
    pal.setColor(QPalette::Base, QColor(QStringLiteral("#FFFFFF")));
    pal.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#F7F6F3")));
    pal.setColor(QPalette::Text, QColor(QStringLiteral("#242424")));
    pal.setColor(QPalette::Button, QColor(QStringLiteral("#F3F3F1")));
    pal.setColor(QPalette::ButtonText, QColor(QStringLiteral("#242424")));
    pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#3478F6")));
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#FFFFFF")));
    pal.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#242424")));
    app.setPalette(pal);
    QFont font(QStringLiteral("Microsoft YaHei UI"), 10);
    app.setFont(font);
    app.setApplicationName(QStringLiteral("行迹"));
    app.setApplicationDisplayName(QStringLiteral("行迹 · 个性化旅游系统"));

    ui::MainWindow window;
    window.show();
    QApplication::processEvents();
    auto* loading = new QLabel(
        QStringLiteral("正在加载 210 个场景，请稍候…\n首次启动约需 10–20 秒"), window.centralWidget());
    loading->setAlignment(Qt::AlignCenter);
    loading->setStyleSheet(
        "QLabel{background:#FAFAF9;color:#242424;font-size:21px;font-weight:bold;}");
    loading->setGeometry(window.centralWidget()->rect());
    loading->raise();
    loading->show();
    QApplication::processEvents();
    const bool dataOk = window.loadData(findDataDir());
    loading->hide();
    loading->deleteLater();
    // 普通双击启动（无参数）直接打开离线「跨场景导航」大地图：
    // 高德静态底图 + 全部预取道路 + 210 个场景点；不再显示“入口 + MST 直线”的旧大地图。
    const QStringList startupArgs = app.arguments();
    if (dataOk && (startupArgs.size() <= 1 || startupArgs.contains(QStringLiteral("--auto-world")))) {
        QTimer::singleShot(180, &window, [&window] { window.openWorldMapForDemo(1, 36); });
    }

    // 调试/文档用：--shot <png> [--demo] [--scene N]
    const QStringList args = app.arguments();
    // 调试：只检查数据能否装载，退出码 0/2；打包冒烟测试用（不依赖界面不可见状态）
    if (args.contains("--check-load")) return dataOk ? 0 : 2;
    const int sceneIdx = args.indexOf("--scene");
    if (sceneIdx >= 0 && sceneIdx + 1 < args.size()) {
        bool ok = false;
        const int n = args.at(sceneIdx + 1).toInt(&ok);
        if (ok && n >= 1) window.switchScene(n - 1);
    }
    const int shotIdx = args.indexOf("--shot");
    if (shotIdx >= 0 && shotIdx + 1 < args.size()) {
        const QString path = args.at(shotIdx + 1);
        const bool demo = args.contains("--demo");
        const int modeIdx = args.indexOf("--mode");
        const int mode = (modeIdx >= 0 && modeIdx + 1 < args.size()) ? args.at(modeIdx + 1).toInt() : -1;
        const int searchIdx = args.indexOf("--search");
        const QString search = (searchIdx >= 0 && searchIdx + 1 < args.size()) ? args.at(searchIdx + 1) : QString();
        const bool layers = args.contains("--layers");
        const bool sceneMenu = args.contains("--scene-menu");
        const bool nearby = args.contains("--nearby");
        const bool recommend = args.contains("--recommend");
        const int sortIdx = args.indexOf("--sort");
        const int sortKey = (sortIdx >= 0 && sortIdx + 1 < args.size()) ? args.at(sortIdx + 1).toInt() : -1;
        const int nearbyPoiIdx = args.indexOf("--nearby-poi");
        const int nearbyPoi = (nearbyPoiIdx >= 0 && nearbyPoiIdx + 1 < args.size())
                                  ? args.at(nearbyPoiIdx + 1).toInt() : -1;
        const int nearbyCatIdx = args.indexOf("--nearby-cat");
        const int nearbyCat = (nearbyCatIdx >= 0 && nearbyCatIdx + 1 < args.size())
                                  ? args.at(nearbyCatIdx + 1).toInt() : 0;
        const int sceneQueryIdx = args.indexOf("--scene-query");
        const QString sceneQuery = (sceneQueryIdx >= 0 && sceneQueryIdx + 1 < args.size())
                                       ? args.at(sceneQueryIdx + 1) : QString();
        const int demoUserIdx = args.indexOf("--demo-user");
        const int demoUser = (demoUserIdx >= 0 && demoUserIdx + 1 < args.size())
                                 ? args.at(demoUserIdx + 1).toInt() : 0;
        const int routePoiIdx = args.indexOf("--route-poi");
        const int routePoi = (routePoiIdx >= 0 && routePoiIdx + 1 < args.size())
                                 ? args.at(routePoiIdx + 1).toInt() : -1;
        const int departIdx = args.indexOf("--depart");
        const int depart = (departIdx >= 0 && departIdx + 1 < args.size())
                               ? args.at(departIdx + 1).toInt() : -1;
        const int tourPoisIdx = args.indexOf("--tour-pois");
        const QString tourPoisText = (tourPoisIdx >= 0 && tourPoisIdx + 1 < args.size())
                                         ? args.at(tourPoisIdx + 1) : QString();
        const bool tour = args.contains("--tour") || !tourPoisText.isEmpty();
        QVector<int> tourPois;
        for (const QString& s : tourPoisText.split(',', Qt::SkipEmptyParts)) {
            bool ok = false;
            const int v = s.trimmed().toInt(&ok);
            if (ok && v >= 0) tourPois.push_back(v);
        }
        const int diaryModeIdx = args.indexOf("--diary-mode");
        const int diaryMode = (diaryModeIdx >= 0 && diaryModeIdx + 1 < args.size())
                                  ? args.at(diaryModeIdx + 1).toInt() : 0;
        const int diaryQueryIdx = args.indexOf("--diary-query");
        const QString diaryQuery = (diaryQueryIdx >= 0 && diaryQueryIdx + 1 < args.size())
                                       ? args.at(diaryQueryIdx + 1) : QString();
        const int diaryIdIdx = args.indexOf("--diary-id");
        const int diaryId = (diaryIdIdx >= 0 && diaryIdIdx + 1 < args.size())
                                ? args.at(diaryIdIdx + 1).toInt() : -1;
        const bool diaryAigc = args.contains("--diary-aigc");
        const bool diaryNew = args.contains("--diary-new");
        const bool diary = diaryAigc || diaryNew || args.contains("--diary") || !diaryQuery.isEmpty() ||
                           args.contains("--diary-mode") || args.contains("--diary-id");
        const bool diaryShot = diary || diaryAigc;
        const int assistantIdx = args.indexOf("--assistant");
        const QString assistantQuery =
            (assistantIdx >= 0 && assistantIdx + 1 < args.size() && !args.at(assistantIdx + 1).startsWith("--"))
                ? args.at(assistantIdx + 1) : QString();
        const bool assistant = args.contains("--assistant") || !assistantQuery.isEmpty();
        const bool assistantApply = args.contains("--assistant-apply");
        const bool autoWorld = args.contains("--auto-world");
        const bool world = args.contains("--world") || autoWorld;
        const int worldFromIdx = args.indexOf("--world-from");
        const int worldFrom = (worldFromIdx >= 0 && worldFromIdx + 1 < args.size())
                                  ? args.at(worldFromIdx + 1).toInt() : 1;
        const int worldToIdx = args.indexOf("--world-to");
        const int worldTo = (worldToIdx >= 0 && worldToIdx + 1 < args.size())
                                ? args.at(worldToIdx + 1).toInt() : 36;
        const int shotDelayIdx = args.indexOf("--shot-delay");
        const int shotDelay = (shotDelayIdx >= 0 && shotDelayIdx + 1 < args.size())
                                  ? args.at(shotDelayIdx + 1).toInt() : 500;
        QTimer::singleShot(900, &window, [&window, path, demo, mode, search, layers, sceneMenu, sceneQuery,
                                         sortKey, nearby, nearbyPoi, nearbyCat, recommend, demoUser,
                                         routePoi, depart, tour, tourPois, diary, diaryAigc, diaryMode,
                                         diaryQuery, diaryId, diaryShot, diaryNew, shotDelay, assistant,
                                         assistantQuery, assistantApply, world, autoWorld, worldFrom, worldTo]() {
            if (demoUser > 0) window.loginUserForDemo(demoUser);
            if (demo) window.runDemo();
            if (routePoi >= 0) window.routeToForDemo(routePoi);
            if (tour) window.openTourForDemo(tourPois);
            if (mode >= 0) window.setModeForDemo(mode);
            if (depart >= 0) window.setDepartForDemo(depart);
            if (!search.isEmpty()) window.setSearchText(search);
            if (sortKey >= 0) window.setSearchSortForDemo(sortKey);
            if (layers) window.openLayersForDemo();
            if (sceneMenu) window.openSceneMenuForDemo();
            if (!sceneQuery.isEmpty()) window.setSceneSearchForDemo(sceneQuery);
            if (nearby) window.openNearbyForDemo(nearbyPoi, nearbyCat);
            if (recommend) window.openRecommendForDemo();
            if (diaryAigc) {
                window.openAigcForDemo(diaryId);
            } else if (diaryNew) {
                window.openDiaryNewForDemo();
            } else if (diary) {
                window.openDiaryForDemo(diaryMode, diaryQuery, diaryId);
            }
            if (assistant && !assistantApply) window.openAssistantForDemo(assistantQuery);
            if (assistantApply && !assistantQuery.isEmpty()) {
                window.applyAssistantQueryForDemo(assistantQuery);
            }
            if (world && !autoWorld) window.openWorldMapForDemo(worldFrom, worldTo);
            QTimer::singleShot(shotDelay > 0 ? shotDelay : 500, &window,
                               [&window, path, diaryShot, assistant, world]() {
                QWidget* target = &window;
                if (diaryShot || assistant || world) {
                    QWidget* aw = QApplication::activeWindow();
                    if (aw && aw != &window && qobject_cast<QDialog*>(aw)) {
                        target = aw;
                    } else {
                        const auto tops = QApplication::topLevelWidgets();
                        for (QWidget* w : tops) {
                            if (w != &window && w->isVisible() && qobject_cast<QDialog*>(w)) target = w;
                        }
                    }
                }
                target->grab().save(path);
                QCoreApplication::quit();
            });
        });
    }

    // 调试：直接打开登录 / 注册对话框（配合外部截图或人工点验；不要与 --shot 同时用）
    if (args.contains("--login") && shotIdx < 0) {
        const bool registerMode = args.contains("--register");
        QTimer::singleShot(900, &window, [&window, registerMode]() {
            window.openLoginForDemo(registerMode);
        });
    }

    return app.exec();
}
