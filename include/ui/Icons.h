#pragma once

#include <QColor>
#include <QPainter>
#include <QRectF>

namespace ui {

enum class Icon {
    Search,
    Layers,
    Locate,
    Plus,
    Minus,
    Close,
    Nav,
    Star,
    Check,
    Pin,
    Route,
};

// 用矢量笔画绘制图标，避免依赖位图资源，任何缩放下都保持清晰
void drawIcon(QPainter& p, Icon icon, const QRectF& rect, const QColor& color,
              qreal stroke = 1.8);

}  // namespace ui
