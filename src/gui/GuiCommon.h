#pragma once
// Small helpers shared by all tabs. NOTE: nothing here stores records.
#include <QAbstractItemView>
#include <QColor>
#include <QFileInfo>
#include <QHeaderView>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPixmapCache>
#include <QString>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QToolButton>
#include <QMenu>
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <string>
#include "AppPaths.h"

namespace gui {

inline QString toQ(const std::string& s) { return QString::fromStdString(s); }
inline std::string toStd(const QString& s) { return s.toStdString(); }

// A read-only, single-row-selection table used only to DISPLAY list contents.
inline QTableWidget* makeTable(const QStringList& headers, QWidget* parent) {
    auto* t = new QTableWidget(0, headers.size(), parent);
    t->setHorizontalHeaderLabels(headers);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->verticalHeader()->setVisible(false);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->horizontalHeader()->setHighlightSections(false);
    t->verticalHeader()->setDefaultSectionSize(38);
    return t;
}

inline QTableWidgetItem* setCell(QTableWidget* t, int row, int col, const QString& text) {
    auto* item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignCenter);
    t->setItem(row, col, item);
    return item;
}

// Compact three-dot row action button (⋮) placed at the far right of table rows.
inline QToolButton* makeRowActionButton(QMenu* menu, QWidget* parent) {
    auto* btn = new QToolButton(parent);
    btn->setObjectName("rowActionBtn");
    btn->setText(QString::fromUtf8("\xE2\x8B\xAE"));
    btn->setToolTip("Row Actions");
    btn->setCursor(Qt::PointingHandCursor);
    btn->setPopupMode(QToolButton::InstantPopup);
    btn->setMenu(menu);
    return btn;
}

// ---------------------------------------------------------------- pictures
// All pictures are painted at 2x and tagged with devicePixelRatio 2, so they stay sharp.

// Crops 'src' to a square (like CSS object-fit: cover) with rounded corners.
inline QPixmap roundedCover(const QPixmap& src, int size, int radius) {
    const int px = size * 2;
    QPixmap out(px, px);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(0, 0, px, px, radius * 2, radius * 2);
    p.setClipPath(clip);
    const QPixmap scaled = src.scaled(px, px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    p.drawPixmap((px - scaled.width()) / 2, (px - scaled.height()) / 2, scaled);
    p.end();
    out.setDevicePixelRatio(2.0);
    return out;
}

// Picture used when a menu item has no photo: a coffee cup on a coloured tile.
inline QPixmap coffeePlaceholder(const QString& name, int size) {
    static const char* tones[][2] = {
        {"#d9a066", "#a8693a"}, {"#c9b08a", "#8d7050"}, {"#b98b6b", "#7a4f37"},
        {"#d8b98f", "#9c7248"}, {"#a9856a", "#5e3d2b"}, {"#cfa57a", "#8a5a36"}};
    const uint idx = uint(qHash(name.toLower())) % 6u;
    const int px = size * 2;
    const double s = px;
    QPixmap out(px, px);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);

    QLinearGradient bg(0, 0, 0, s);
    bg.setColorAt(0, QColor(tones[idx][0]));
    bg.setColorAt(1, QColor(tones[idx][1]));
    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(QRectF(0, 0, s, s), s * 0.2, s * 0.2);

    const QColor cream("#fff6ea"), creamDark("#ead7bf"), coffee("#4a2c1d");
    const QRectF cup(s * 0.26, s * 0.40, s * 0.40, s * 0.28);

    // saucer
    p.setBrush(creamDark);
    p.drawEllipse(QRectF(s * 0.17, cup.bottom() - s * 0.02, s * 0.58, s * 0.08));
    // handle
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(cream, s * 0.035));
    p.drawArc(QRectF(cup.right() - s * 0.07, cup.top() + s * 0.05, s * 0.17, s * 0.15), -90 * 16, 180 * 16);
    // cup body
    QPainterPath body;
    body.moveTo(cup.left(), cup.top());
    body.lineTo(cup.right(), cup.top());
    body.lineTo(cup.right() - s * 0.04, cup.bottom() - s * 0.06);
    body.quadTo(cup.right() - s * 0.05, cup.bottom(), cup.right() - s * 0.12, cup.bottom());
    body.lineTo(cup.left() + s * 0.12, cup.bottom());
    body.quadTo(cup.left() + s * 0.05, cup.bottom(), cup.left() + s * 0.04, cup.bottom() - s * 0.06);
    body.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(cream);
    p.drawPath(body);
    // coffee surface
    p.setBrush(coffee);
    p.drawEllipse(QRectF(cup.left(), cup.top() - s * 0.025, cup.width(), s * 0.07));
    // steam
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 246, 234, 190), s * 0.022, Qt::SolidLine, Qt::RoundCap));
    for (int i = 0; i < 3; ++i) {
        const double x = cup.left() + cup.width() * (0.25 + 0.25 * i);
        QPainterPath steam;
        steam.moveTo(x, cup.top() - s * 0.07);
        steam.cubicTo(x - s * 0.05, cup.top() - s * 0.13, x + s * 0.05, cup.top() - s * 0.18, x, cup.top() - s * 0.25);
        p.drawPath(steam);
    }
    p.end();
    out.setDevicePixelRatio(2.0);
    return out;
}

// Thumbnail of a menu item: its photo if the file can be read, otherwise the cup tile.
inline QPixmap menuThumb(const QString& name, const QString& path, int size) {
    const QString resolved = paths::resolveMenuImagePath(path);
    const QFileInfo fi(resolved);
    const bool hasFile = !resolved.isEmpty() && fi.exists();
    const QString key = QString("thumb|%1|%2|%3|%4")
        .arg(hasFile ? resolved : name.toLower())
        .arg(hasFile ? fi.lastModified().toMSecsSinceEpoch() : 0)
        .arg(size).arg(hasFile ? 1 : 0);
    QPixmap cached;
    if (QPixmapCache::find(key, &cached)) return cached;
    QPixmap result;
    if (hasFile) {
        const QPixmap src(resolved);
        if (!src.isNull()) result = roundedCover(src, size, size / 6);
    }
    if (result.isNull()) result = coffeePlaceholder(name, size);
    QPixmapCache::insert(key, result);
    return result;
}

// Round profile picture. With no photo it draws the letter 'A' on a coloured circle.
inline QPixmap circularAvatar(const QPixmap& photo, int size) {
    const int px = size * 2;
    QPixmap out(px, px);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    QPainterPath clip;
    clip.addEllipse(2, 2, px - 4, px - 4);
    p.setClipPath(clip);
    if (!photo.isNull()) {
        const QPixmap scaled = photo.scaled(px, px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.drawPixmap((px - scaled.width()) / 2, (px - scaled.height()) / 2, scaled);
    } else {
        QLinearGradient g(0, 0, px, px);
        g.setColorAt(0, QColor("#d9a066"));
        g.setColorAt(1, QColor("#7a4f37"));
        p.fillRect(0, 0, px, px, g);
        QFont f = p.font();
        f.setBold(true);
        f.setPixelSize(int(px * 0.46));
        p.setFont(f);
        p.setPen(QColor("#fff6ea"));
        p.drawText(QRect(0, 0, px, px), Qt::AlignCenter, "A");
    }
    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#c98a4b"), 4));
    p.drawEllipse(2, 2, px - 4, px - 4);
    p.end();
    out.setDevicePixelRatio(2.0);
    return out;
}

// ------------------------------------------------------------------ icons
// Simple line icons painted with QPainter (no image files needed).
enum class Icon { Home, Cup, Bag, Person, People, Dollar, Star, Bell, Logout, Menu, Box, Receipt, Chart };

inline QPixmap lineIcon(Icon kind, const QColor& color, int size) {
    const int px = size * 2;
    QPixmap out(px, px);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.scale(px / 24.0, px / 24.0);                       // draw on a 24 x 24 grid
    p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath path;
    switch (kind) {
    case Icon::Home:
        path.moveTo(3, 11);  path.lineTo(12, 3);  path.lineTo(21, 11);
        path.moveTo(5, 10);  path.lineTo(5, 21);  path.lineTo(19, 21);  path.lineTo(19, 10);
        path.moveTo(10, 21); path.lineTo(10, 15); path.lineTo(14, 15);  path.lineTo(14, 21);
        p.drawPath(path);
        break;
    case Icon::Cup:
        path.moveTo(4, 10);  path.lineTo(16, 10); path.lineTo(15, 17);
        path.quadTo(14.6, 20, 12, 20); path.lineTo(8, 20); path.quadTo(5.4, 20, 5, 17); path.closeSubpath();
        path.moveTo(16, 11.5); path.cubicTo(21, 11, 21, 17, 15.2, 16.5);
        path.moveTo(8, 7);   path.cubicTo(6.5, 5.5, 9.5, 4.5, 8, 2.5);
        path.moveTo(12, 7);  path.cubicTo(10.5, 5.5, 13.5, 4.5, 12, 2.5);
        p.drawPath(path);
        break;
    case Icon::Bag:
        path.moveTo(5, 8);   path.lineTo(19, 8);  path.lineTo(20.5, 21); path.lineTo(3.5, 21); path.closeSubpath();
        path.moveTo(9, 11);  path.cubicTo(9, 3, 15, 3, 15, 11);
        p.drawPath(path);
        break;
    case Icon::Person:
        p.drawEllipse(QPointF(12, 8), 4, 4);
        path.moveTo(4, 21);  path.cubicTo(4, 13, 20, 13, 20, 21);
        p.drawPath(path);
        break;
    case Icon::People:
        p.drawEllipse(QPointF(9, 8), 3.4, 3.4);
        p.drawEllipse(QPointF(17.5, 9), 2.6, 2.6);
        path.moveTo(2.5, 20); path.cubicTo(2.5, 12.5, 15.5, 12.5, 15.5, 20);
        path.moveTo(16, 14.2); path.cubicTo(20.5, 13.5, 22, 17, 22, 20);
        p.drawPath(path);
        break;
    case Icon::Dollar: {
        p.drawEllipse(QPointF(12, 12), 9.5, 9.5);
        QFont f = p.font();
        f.setBold(true);
        f.setPixelSize(13);
        p.setFont(f);
        p.drawText(QRectF(0, 0, 24, 24), Qt::AlignCenter, "$");
        break;
    }
    case Icon::Star: {
        QPainterPath star;
        for (int i = 0; i < 10; ++i) {
            const double r = (i % 2 == 0) ? 9.5 : 4.2;
            const double a = -M_PI / 2 + i * M_PI / 5;
            const QPointF pt(12 + r * std::cos(a), 12.5 + r * std::sin(a));
            if (i == 0) star.moveTo(pt); else star.lineTo(pt);
        }
        star.closeSubpath();
        p.setBrush(color);
        p.drawPath(star);
        break;
    }
    case Icon::Bell:
        path.moveTo(4, 18);  path.lineTo(20, 18);
        path.moveTo(6, 18);  path.cubicTo(6, 15.5, 7, 14.5, 7, 11);
        path.cubicTo(7, 6, 17, 6, 17, 11);
        path.cubicTo(17, 14.5, 18, 15.5, 18, 18);
        path.moveTo(10, 20.5); path.quadTo(12, 23, 14, 20.5);
        p.drawPath(path);
        break;
    case Icon::Logout:
        path.moveTo(10, 4);  path.lineTo(5, 4);   path.lineTo(5, 20);  path.lineTo(10, 20);
        path.moveTo(9, 12);  path.lineTo(20, 12);
        path.moveTo(16, 8);  path.lineTo(20, 12); path.lineTo(16, 16);
        p.drawPath(path);
        break;
    case Icon::Menu:
        path.moveTo(4, 7);   path.lineTo(20, 7);
        path.moveTo(4, 12);  path.lineTo(14, 12);
        path.moveTo(4, 17);  path.lineTo(20, 17);
        p.drawPath(path);
        break;
    case Icon::Box:
        path.moveTo(12, 3);  path.lineTo(20, 7.5); path.lineTo(20, 16.5); path.lineTo(12, 21);
        path.lineTo(4, 16.5); path.lineTo(4, 7.5); path.closeSubpath();
        path.moveTo(4, 7.5); path.lineTo(12, 12); path.lineTo(20, 7.5);
        path.moveTo(12, 12); path.lineTo(12, 21);
        p.drawPath(path);
        break;
    case Icon::Receipt:
        path.moveTo(6, 3);   path.lineTo(18, 3);  path.lineTo(18, 21);
        path.lineTo(15, 19); path.lineTo(12, 21); path.lineTo(9, 19); path.lineTo(6, 21);
        path.closeSubpath();
        path.moveTo(9, 8);   path.lineTo(15, 8);
        path.moveTo(9, 12);  path.lineTo(15, 12);
        path.moveTo(9, 16);  path.lineTo(13, 16);
        p.drawPath(path);
        break;
    case Icon::Chart:
        path.moveTo(3, 4);   path.lineTo(3, 20);  path.lineTo(21, 20);
        path.moveTo(6, 20);  path.lineTo(6, 13);  path.lineTo(9, 13);  path.lineTo(9, 20);
        path.moveTo(11, 20); path.lineTo(11, 8);  path.lineTo(14, 8);  path.lineTo(14, 20);
        path.moveTo(16, 20); path.lineTo(16, 5);  path.lineTo(19, 5);  path.lineTo(19, 20);
        p.drawPath(path);
        break;
    }
    p.end();
    out.setDevicePixelRatio(2.0);
    return out;
}

// Bell with a small red counter in the corner (count 0 = no counter).
inline QPixmap bellIcon(const QColor& color, int count, int size) {
    QPixmap base = lineIcon(Icon::Bell, color, size);
    if (count <= 0) return base;
    QPainter p(&base);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    const double d = size * 0.55;
    const QRectF dot(size - d, 0, d, d);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#e5483b"));
    p.drawEllipse(dot);
    QFont f = p.font();
    f.setBold(true);
    f.setPixelSize(int(d * 0.72));
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(dot, Qt::AlignCenter, count > 9 ? QString("9+") : QString::number(count));
    p.end();
    return base;
}

} // namespace gui
