#include "BannerWidget.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

namespace gui {

namespace {

// one coffee bean at (x, y), 'w' wide, rotated by 'angle' degrees
void drawBean(QPainter& p, double x, double y, double w, double angle) {
    p.save();
    p.translate(x, y);
    p.rotate(angle);
    QLinearGradient g(0, -w * 0.35, 0, w * 0.35);
    g.setColorAt(0, QColor("#6b4228"));
    g.setColorAt(1, QColor("#2a170d"));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(QPointF(0, 0), w / 2, w * 0.35);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#170c06"), std::max(1.0, w * 0.06), Qt::SolidLine, Qt::RoundCap));
    QPainterPath crease;
    crease.moveTo(-w * 0.42, 0);
    crease.cubicTo(-w * 0.15, -w * 0.14, w * 0.15, w * 0.14, w * 0.42, 0);
    p.drawPath(crease);
    p.restore();
}

// a cup of latte seen from slightly above, centred at (cx, cy), 'u' = cup width
void drawLatteCup(QPainter& p, double cx, double cy, double u) {
    p.setPen(Qt::NoPen);

    // shadow + saucer
    p.setBrush(QColor(60, 35, 20, 70));
    p.drawEllipse(QPointF(cx + u * 0.03, cy + u * 0.50), u * 0.62, u * 0.13);
    QLinearGradient sg(cx - u * 0.6, 0, cx + u * 0.6, 0);
    sg.setColorAt(0, QColor("#cbbba6"));
    sg.setColorAt(0.5, QColor("#f4eadb"));
    sg.setColorAt(1, QColor("#b9a78f"));
    p.setBrush(sg);
    p.drawEllipse(QPointF(cx, cy + u * 0.46), u * 0.60, u * 0.14);
    p.setBrush(QColor("#e4d6c1"));
    p.drawEllipse(QPointF(cx, cy + u * 0.45), u * 0.40, u * 0.085);

    // handle
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#efe3d0"), u * 0.075, Qt::SolidLine, Qt::RoundCap));
    QPainterPath handle;
    handle.moveTo(cx + u * 0.43, cy + u * 0.02);
    handle.cubicTo(cx + u * 0.72, cy - u * 0.02, cx + u * 0.68, cy + u * 0.32, cx + u * 0.34, cy + u * 0.32);
    p.drawPath(handle);

    // body
    p.setPen(Qt::NoPen);
    QPainterPath body;
    body.moveTo(cx - u * 0.50, cy - u * 0.08);
    body.lineTo(cx + u * 0.50, cy - u * 0.08);
    body.cubicTo(cx + u * 0.50, cy + u * 0.34, cx + u * 0.30, cy + u * 0.50, cx, cy + u * 0.50);
    body.cubicTo(cx - u * 0.30, cy + u * 0.50, cx - u * 0.50, cy + u * 0.34, cx - u * 0.50, cy - u * 0.08);
    QLinearGradient bg(cx - u * 0.5, 0, cx + u * 0.5, 0);
    bg.setColorAt(0, QColor("#cdbda8"));
    bg.setColorAt(0.45, QColor("#fbf3e6"));
    bg.setColorAt(1, QColor("#bba890"));
    p.setBrush(bg);
    p.drawPath(body);

    // rim + coffee surface
    const QRectF rim(cx - u * 0.50, cy - u * 0.20, u * 1.0, u * 0.24);
    p.setBrush(QColor("#f6ecdc"));
    p.drawEllipse(rim);
    const QRectF surface = rim.adjusted(u * 0.04, u * 0.028, -u * 0.04, -u * 0.028);
    QRadialGradient rg(surface.center(), surface.width() / 2);
    rg.setColorAt(0, QColor("#a4713f"));
    rg.setColorAt(1, QColor("#52301c"));
    p.setBrush(rg);
    p.drawEllipse(surface);

    // latte-art heart
    QPainterPath heart;
    const double hx = surface.center().x(), hy = surface.center().y();
    const double hw = surface.width() * 0.30, hh = surface.height() * 0.40;
    heart.moveTo(hx, hy + hh);
    heart.cubicTo(hx - hw * 1.5, hy - hh * 0.1, hx - hw * 0.5, hy - hh * 1.5, hx, hy - hh * 0.35);
    heart.cubicTo(hx + hw * 0.5, hy - hh * 1.5, hx + hw * 1.5, hy - hh * 0.1, hx, hy + hh);
    p.setBrush(QColor(247, 232, 210, 235));
    p.drawPath(heart);
}

} // namespace

BannerWidget::BannerWidget(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_StyledBackground, false);
}

void BannerWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const double w = width(), h = height();

    QPainterPath clip;
    clip.addRoundedRect(QRectF(0.5, 0.5, w - 1, h - 1), 14, 14);
    p.setClipPath(clip);

    QLinearGradient bg(0, 0, w, 0);
    bg.setColorAt(0, QColor("#fbf3e8"));
    bg.setColorAt(0.55, QColor("#f3e1c8"));
    bg.setColorAt(1, QColor("#e6c79d"));
    p.fillRect(rect(), bg);

    // warm glow behind the cup
    const QPointF cupCentre(w - h * 0.95, h * 0.50);
    QRadialGradient glow(cupCentre, h * 1.2);
    glow.setColorAt(0, QColor(255, 255, 255, 150));
    glow.setColorAt(1, QColor(255, 255, 255, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(glow);
    p.drawRect(rect());

    // beans: fixed layout, positions relative to the right edge / height
    struct Bean { double dx, ry, size, angle; };
    static const Bean beans[] = {
        {0.30, 0.86, 0.20, 20}, {0.58, 0.95, 0.17, -35}, {0.95, 0.90, 0.22, 60},
        {1.40, 0.97, 0.18, 15}, {1.85, 0.84, 0.16, -50}, {0.12, 0.62, 0.15, 75},
        {2.20, 0.93, 0.19, 30}, {0.45, 0.08, 0.14, -20}, {1.55, 0.10, 0.12, 40}};
    for (const Bean& b : beans)
        drawBean(p, w - h * b.dx, h * b.ry, h * b.size, b.angle);

    drawLatteCup(p, cupCentre.x(), cupCentre.y() - h * 0.06, h * 0.70);

    // thin border
    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#e1cdb2"), 1));
    p.drawRoundedRect(QRectF(0.5, 0.5, w - 1, h - 1), 14, 14);
}

} // namespace gui
