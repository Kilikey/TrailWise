#include "ui/Icons.h"

#include <cmath>

#include <QPainterPath>
#include <QPolygonF>

namespace ui {
namespace {

QPointF P(const QRectF& r, qreal x, qreal y) {
    return QPointF(r.left() + x * r.width(), r.top() + y * r.height());
}

}  // namespace

void drawIcon(QPainter& p, Icon icon, const QRectF& r, const QColor& color, qreal stroke) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(color, stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    const qreal m = qMin(r.width(), r.height());

    switch (icon) {
        case Icon::Search: {
            const QPointF c = P(r, 0.43, 0.43);
            p.drawEllipse(c, m * 0.29, m * 0.29);
            p.drawLine(P(r, 0.65, 0.65), P(r, 0.86, 0.86));
            break;
        }
        case Icon::Layers: {
            QPolygonF top;
            top << P(r, 0.50, 0.15) << P(r, 0.88, 0.35) << P(r, 0.50, 0.54) << P(r, 0.12, 0.35);
            p.drawPolygon(top);
            QPolygonF low;
            low << P(r, 0.12, 0.62) << P(r, 0.50, 0.82) << P(r, 0.88, 0.62);
            p.drawPolyline(low);
            break;
        }
        case Icon::Locate: {
            const QPointF c = P(r, 0.5, 0.5);
            p.drawEllipse(c, m * 0.24, m * 0.24);
            p.drawLine(P(r, 0.5, 0.04), P(r, 0.5, 0.20));
            p.drawLine(P(r, 0.5, 0.80), P(r, 0.5, 0.96));
            p.drawLine(P(r, 0.04, 0.5), P(r, 0.20, 0.5));
            p.drawLine(P(r, 0.80, 0.5), P(r, 0.96, 0.5));
            p.setBrush(color);
            p.setPen(Qt::NoPen);
            p.drawEllipse(c, m * 0.07, m * 0.07);
            break;
        }
        case Icon::Plus: {
            p.drawLine(P(r, 0.5, 0.22), P(r, 0.5, 0.78));
            p.drawLine(P(r, 0.22, 0.5), P(r, 0.78, 0.5));
            break;
        }
        case Icon::Minus: {
            p.drawLine(P(r, 0.22, 0.5), P(r, 0.78, 0.5));
            break;
        }
        case Icon::Close: {
            p.drawLine(P(r, 0.24, 0.24), P(r, 0.76, 0.76));
            p.drawLine(P(r, 0.76, 0.24), P(r, 0.24, 0.76));
            break;
        }
        case Icon::Nav: {
            QPolygonF tri;
            tri << P(r, 0.50, 0.10) << P(r, 0.88, 0.88) << P(r, 0.50, 0.68) << P(r, 0.12, 0.88);
            p.drawPolygon(tri);
            break;
        }
        case Icon::Star: {
            QPolygonF star;
            for (int i = 0; i < 10; ++i) {
                const qreal ang = -M_PI / 2 + i * M_PI / 5;
                const qreal rad = (i % 2 == 0) ? 0.40 : 0.17;
                star << QPointF(r.center().x() + rad * m * std::cos(ang),
                                r.center().y() + rad * m * std::sin(ang));
            }
            p.drawPolygon(star);
            break;
        }
        case Icon::Check: {
            QPolygonF v;
            v << P(r, 0.20, 0.52) << P(r, 0.42, 0.74) << P(r, 0.82, 0.26);
            p.drawPolyline(v);
            break;
        }
        case Icon::Pin: {
            QPainterPath path;
            path.addEllipse(P(r, 0.5, 0.38), m * 0.26, m * 0.26);
            QPolygonF tail;
            tail << P(r, 0.28, 0.56) << P(r, 0.5, 0.94) << P(r, 0.72, 0.56);
            path.addPolygon(tail);
            p.drawPath(path);
            break;
        }
        case Icon::Route: {
            QPolygonF line;
            line << P(r, 0.18, 0.78) << P(r, 0.42, 0.40) << P(r, 0.62, 0.62) << P(r, 0.84, 0.24);
            p.drawPolyline(line);
            p.setBrush(color);
            p.setPen(Qt::NoPen);
            p.drawEllipse(P(r, 0.84, 0.24), m * 0.09, m * 0.09);
            break;
        }
    }
    p.restore();
}

}  // namespace ui
