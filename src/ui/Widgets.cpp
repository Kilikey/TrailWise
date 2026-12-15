#include "ui/Widgets.h"

#include <QEnterEvent>
#include <QFontMetrics>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>

#include "ui/Theme.h"

namespace ui {

void applyShadow(QWidget* w, int blur, int dy, int alpha) {
    auto* fx = new QGraphicsDropShadowEffect(w);
    fx->setBlurRadius(blur);
    fx->setOffset(0, dy);
    fx->setColor(QColor(0x1F, 0x2D, 0x3D, alpha));
    w->setGraphicsEffect(fx);
}

QPixmap logoPixmap(int size) {
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient g(0, 0, size, size);
    g.setColorAt(0.0, QColor(0x2B, 0x82, 0xFF));
    g.setColorAt(1.0, QColor(0x10, 0x63, 0xE0));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(QRectF(0, 0, size, size), size * 0.28, size * 0.28);

    drawIcon(p, Icon::Pin, QRectF(size * 0.24, size * 0.16, size * 0.52, size * 0.68),
             QColor(Qt::white), size * 0.075);
    return pm;
}

// ---------------------------------------------------------------- Card

Card::Card(QWidget* parent) : QFrame(parent) {
    setObjectName("Card");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(
        "#Card{background:rgba(255,255,255,0.97);border:1px solid #E5E8EF;border-radius:16px;}");
    applyShadow(this);
}

// ---------------------------------------------------------------- IconButton

IconButton::IconButton(Icon icon, QWidget* parent) : QAbstractButton(parent), icon_(icon) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setFixedSize(44, 44);
    applyShadow(this, 22, 5, 30);
}

void IconButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF full = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QColor bg = theme::card();
    if (accent_) {
        bg = isDown() ? theme::accentDeep() : theme::accent();
    } else if (isDown()) {
        bg = QColor(0xE9, 0xEF, 0xF8);
    } else if (hover_) {
        bg = QColor(0xF4, 0xF7, 0xFC);
    }

    p.setPen(QPen(accent_ ? theme::accent() : theme::line(), 1));
    p.setBrush(bg);
    p.drawEllipse(full);

    const qreal inset = full.width() * 0.29;
    const QRectF ir = full.adjusted(inset, inset, -inset, -inset);
    drawIcon(p, icon_, ir, accent_ ? QColor(Qt::white) : QColor(0x2B, 0x33, 0x42), 1.9);
}

void IconButton::enterEvent(QEnterEvent*) {
    hover_ = true;
    update();
}

void IconButton::leaveEvent(QEvent*) {
    hover_ = false;
    update();
}

// ---------------------------------------------------------------- ChipButton

ChipButton::ChipButton(const QString& text, QWidget* parent) : QAbstractButton(parent), text_(text) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setFixedHeight(32);
    setFixedWidth(sizeHint().width());
}

QSize ChipButton::sizeHint() const {
    const QFontMetrics fm(font());
    return QSize(fm.horizontalAdvance(text_) + 30, 32);
}

void ChipButton::setLabelText(const QString& text) {
    text_ = text;
    setFixedWidth(sizeHint().width());
    update();
}

void ChipButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool on = isChecked();
    QColor bg = theme::card();
    if (on) bg = theme::accent();
    else if (hover_) bg = theme::accentSoft();

    p.setPen(QPen(on ? theme::accent() : theme::line(), 1));
    p.setBrush(bg);
    p.drawRoundedRect(r, r.height() / 2.0, r.height() / 2.0);

    p.setPen(on ? QColor(Qt::white) : theme::ink2());
    QFont f = font();
    f.setPixelSize(13);
    f.setWeight(on ? QFont::DemiBold : QFont::Normal);
    p.setFont(f);
    p.drawText(rect(), Qt::AlignCenter, text_);
}

void ChipButton::enterEvent(QEnterEvent*) {
    hover_ = true;
    update();
}

void ChipButton::leaveEvent(QEvent*) {
    hover_ = false;
    update();
}

// ---------------------------------------------------------------- SearchBox

SearchBox::SearchBox(QWidget* parent) : QFrame(parent) {
    setObjectName("SearchBox");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(
        "#SearchBox{background:rgba(255,255,255,0.98);border:1px solid #E5E8EF;border-radius:23px;}");
    setFixedHeight(46);
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(46, 0, 14, 0);
    lay->setSpacing(0);

    edit_ = new QLineEdit(this);
    edit_->setFrame(false);
    edit_->setStyleSheet(
        "QLineEdit{border:none;background:transparent;color:#1D2129;font-size:14px;}"
        "QLineEdit{selection-background-color:#CFE3FF;selection-color:#1D2129;}");
    edit_->setPlaceholderText("搜索景点、教学楼、食堂、洗手间…");
    edit_->setClearButtonEnabled(true);
    QPalette pal = edit_->palette();
    pal.setColor(QPalette::PlaceholderText, theme::muted());
    edit_->setPalette(pal);
    lay->addWidget(edit_);

    applyShadow(this, 26, 6, 30);
}

void SearchBox::paintEvent(QPaintEvent* e) {
    QFrame::paintEvent(e);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    drawIcon(p, Icon::Search, QRectF(15, 11, 24, 24), theme::muted(), 1.9);
}

// ---------------------------------------------------------------- ResultRow

ResultRow::ResultRow(const QString& title, const QString& meta, const QColor& dot, QWidget* parent)
    : QAbstractButton(parent), title_(title), meta_(meta), dot_(dot) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setFixedHeight(54);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void ResultRow::setMeta(const QString& meta) {
    meta_ = meta;
    update();
}

void ResultRow::setTitle(const QString& title) {
    title_ = title;
    update();
}

void ResultRow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (hover_) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xF3, 0xF7, 0xFD));
        p.drawRoundedRect(QRectF(rect()).adjusted(4, 3, -4, -3), 10, 10);
    }

    if (dot_.alpha() > 0) {
        p.setPen(QPen(QColor(255, 255, 255), 1.5));
        p.setBrush(dot_);
        p.drawEllipse(QPointF(22, height() / 2.0), 5.0, 5.0);
    }

    const int textX = 38;
    const int maxW = width() - textX - 16;

    QFont f = font();
    f.setPixelSize(13.5);
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.setPen(theme::ink());
    const QFontMetrics fm1(f);
    p.drawText(QRect(textX, 9, maxW, 20), Qt::AlignLeft | Qt::AlignVCenter,
               fm1.elidedText(title_, Qt::ElideRight, maxW));

    QFont f2 = font();
    f2.setPixelSize(11.5);
    p.setFont(f2);
    p.setPen(theme::muted());
    const QFontMetrics fm2(f2);
    p.drawText(QRect(textX, 28, maxW, 18), Qt::AlignLeft | Qt::AlignVCenter,
               fm2.elidedText(meta_, Qt::ElideRight, maxW));
}

void ResultRow::enterEvent(QEnterEvent*) {
    hover_ = true;
    update();
}

void ResultRow::leaveEvent(QEvent*) {
    hover_ = false;
    update();
}

// ---------------------------------------------------------------- SwitchRow

SwitchRow::SwitchRow(const QString& text, bool on, QWidget* parent)
    : QAbstractButton(parent), text_(text) {
    setCheckable(true);
    setChecked(on);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setFixedHeight(40);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void SwitchRow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QFont f = font();
    f.setPixelSize(13);
    p.setFont(f);
    p.setPen(theme::ink());
    p.drawText(QRect(0, 0, width() - 52, height()), Qt::AlignLeft | Qt::AlignVCenter, text_);

    const QRectF track(width() - 44, (height() - 20) / 2.0, 38, 20);
    p.setPen(Qt::NoPen);
    p.setBrush(isChecked() ? theme::accent() : QColor(0xD8, 0xDE, 0xE8));
    p.drawRoundedRect(track, 10, 10);

    const qreal kx = isChecked() ? track.right() - 10 : track.left() + 10;
    p.setBrush(QColor(Qt::white));
    p.drawEllipse(QPointF(kx, track.center().y()), 7.5, 7.5);
}

}  // namespace ui
