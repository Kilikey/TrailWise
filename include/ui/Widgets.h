// 基础控件：圆角图标按钮、胶囊chip、搜索框、结果行、开关行、卡片
#pragma once

#include <QAbstractButton>
#include <QFrame>
#include <QPixmap>
#include <QString>

#include "ui/Icons.h"

class QLineEdit;

namespace ui {

void applyShadow(QWidget* w, int blur = 28, int dy = 8, int alpha = 34);

// 品牌标：蓝色圆角方块 + 白色定位针
QPixmap logoPixmap(int size);

// 白卡片：圆角 + 细描边 + 柔和投影
class Card : public QFrame {
    Q_OBJECT
public:
    explicit Card(QWidget* parent = nullptr);
};

class IconButton : public QAbstractButton {
    Q_OBJECT
public:
    explicit IconButton(Icon icon, QWidget* parent = nullptr);
    void setIconKind(Icon icon) { icon_ = icon; update(); }
    void setAccent(bool on) { accent_ = on; update(); }
    QSize sizeHint() const override { return QSize(44, 44); }

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    Icon icon_;
    bool accent_ = false;
    bool hover_ = false;
};

class ChipButton : public QAbstractButton {
    Q_OBJECT
public:
    explicit ChipButton(const QString& text, QWidget* parent = nullptr);
    void setLabelText(const QString& text);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    QString text_;
    bool hover_ = false;
};

class SearchBox : public QFrame {
    Q_OBJECT
public:
    explicit SearchBox(QWidget* parent = nullptr);
    QLineEdit* edit() const { return edit_; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QLineEdit* edit_ = nullptr;
};

// 列表行：用于搜索结果 / 周边设施 / 场景切换
class ResultRow : public QAbstractButton {
    Q_OBJECT
public:
    ResultRow(const QString& title, const QString& meta, const QColor& dot,
              QWidget* parent = nullptr);
    void setMeta(const QString& meta);
    void setTitle(const QString& title);
    void setDotColor(const QColor& c) { dot_ = c; update(); }
    QSize sizeHint() const override { return QSize(200, 54); }

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    QString title_;
    QString meta_;
    QColor dot_;
    bool hover_ = false;
};

// 开关行（图层设置）
class SwitchRow : public QAbstractButton {
    Q_OBJECT
public:
    SwitchRow(const QString& text, bool on, QWidget* parent = nullptr);
    QSize sizeHint() const override { return QSize(200, 40); }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QString text_;
};

}  // namespace ui
