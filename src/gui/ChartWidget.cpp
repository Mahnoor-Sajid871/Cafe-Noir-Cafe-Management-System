#include "ChartWidget.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <algorithm>
#include <cmath>

namespace gui {

namespace {
const QColor kGrid("#efe6db");
const QColor kMuted("#8a7667");
const QColor kText("#2d1f17");
const QColor kCaramel("#c98a4b");
const QColor kBrown("#5b3a29");
const QColor kLine("#b8743a");

// 1, 2, 2.5, 5 or 10 times a power of ten that is >= v
double niceStep(double v) {
    if (v <= 0) return 1;
    const double mag = std::pow(10.0, std::floor(std::log10(v)));
    const double f = v / mag;
    const double n = f <= 1 ? 1 : f <= 2 ? 2 : f <= 2.5 ? 2.5 : f <= 5 ? 5 : 10;
    return n * mag;
}

// with many points only every n-th label is drawn (the newest point is always labelled)
bool showLabel(int i, int count) {
    if (count <= 12) return true;
    const int step = (count + 5) / 6;
    return (count - 1 - i) % step == 0;
}

QPoint eventPos(const QMouseEvent* e) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return e->position().toPoint();
#else
    return e->pos();
#endif
}
} // namespace

ChartWidget::ChartWidget(Kind kind, QWidget* parent)
    : QWidget(parent), kind_(kind), count_(0), hover_(-1) {
    for (int i = 0; i < kMaxPoints; ++i) values_[i] = 0;
    setMouseTracking(true);
}

void ChartWidget::clearData() {
    count_ = 0;
    hover_ = -1;
    update();
}

void ChartWidget::addPoint(const QString& label, double value, const QColor& color) {
    if (count_ >= kMaxPoints) return;
    labels_[count_] = label;
    values_[count_] = value;
    colors_[count_] = color;
    ++count_;
    update();
}

double ChartWidget::total() const {
    double t = 0;
    for (int i = 0; i < count_; ++i) t += values_[i];
    return t;
}

QString ChartWidget::format(double v) const {
    QString body;
    if (v >= 1000000)      body = QString::number(v / 1000000.0, 'f', 1) + "M";
    else if (v >= 1000)    body = QString::number(v / 1000.0, 'f', v >= 10000 ? 0 : 1) + "k";
    else if (v == std::floor(v)) body = QString::number(v, 'f', 0);
    else                   body = QString::number(v, 'f', 1);
    body.replace(".0k", "k").replace(".0M", "M");
    return prefix_ + body;
}

QRectF ChartWidget::plotRect() const {
    return QRectF(54, 18, width() - 54 - 14, height() - 18 - 30);
}

void ChartWidget::paintEmpty(QPainter& p, const QString& text) {
    p.setPen(kMuted);
    p.drawText(rect(), Qt::AlignCenter, text);
}

void ChartWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    if (count_ == 0 || total() <= 0) {
        paintEmpty(p, kind_ == Donut ? "No orders yet" : "No sales in this period");
        return;
    }
    switch (kind_) {
        case Bars:  paintBars(p);  break;
        case Line:  paintLine(p);  break;
        case Donut: paintDonut(p); break;
    }
}

// ---------------------------------------------------------------- bar chart
void ChartWidget::paintBars(QPainter& p) {
    const QRectF plot = plotRect();
    double top = 0;
    for (int i = 0; i < count_; ++i) top = std::max(top, values_[i]);
    const double step = niceStep(top / 4.0);
    const int ticks = std::max(1, int(std::ceil(top / step)));
    const double axisMax = step * ticks;

    QFont small = p.font();
    small.setPixelSize(11);
    p.setFont(small);
    for (int i = 0; i <= ticks; ++i) {
        const double y = plot.bottom() - plot.height() * i / ticks;
        p.setPen(QPen(kGrid, 1));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p.setPen(kMuted);
        p.drawText(QRectF(0, y - 9, plot.left() - 8, 18), Qt::AlignRight | Qt::AlignVCenter, format(step * i));
    }

    const double slot = plot.width() / count_;
    const double barW = std::min(46.0, slot * 0.55);
    for (int i = 0; i < count_; ++i) {
        const double x = plot.left() + slot * i + (slot - barW) / 2;
        const double h = values_[i] / axisMax * plot.height();
        const QRectF bar(x, plot.bottom() - h, barW, h);
        const bool hot = (i == hover_);

        QLinearGradient g(bar.topLeft(), bar.bottomLeft());
        g.setColorAt(0, hot ? QColor("#e6a869") : kCaramel);
        g.setColorAt(1, hot ? QColor("#8a5a36") : kBrown);
        p.save();
        p.setClipRect(QRectF(0, 0, width(), plot.bottom()));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(QRectF(bar.left(), bar.top(), bar.width(), bar.height() + 8), 6, 6);
        p.restore();

        if (hot || count_ <= 7) {
            p.setPen(kText);
            QFont bold = small;
            bold.setBold(true);
            p.setFont(bold);
            p.drawText(QRectF(x - 20, bar.top() - 20, barW + 40, 16), Qt::AlignCenter, format(values_[i]));
            p.setFont(small);
        }
        if (showLabel(i, count_)) {
            p.setPen(hot ? kText : kMuted);
            p.drawText(QRectF(x - 20, plot.bottom() + 6, barW + 40, 18), Qt::AlignCenter, labels_[i]);
        }
    }
}

// --------------------------------------------------------------- line chart
void ChartWidget::paintLine(QPainter& p) {
    const QRectF plot = plotRect();
    double top = 0;
    for (int i = 0; i < count_; ++i) top = std::max(top, values_[i]);
    const double step = niceStep(top / 4.0);
    const int ticks = std::max(1, int(std::ceil(top / step)));
    const double axisMax = step * ticks;

    QFont small = p.font();
    small.setPixelSize(11);
    p.setFont(small);
    for (int i = 0; i <= ticks; ++i) {
        const double y = plot.bottom() - plot.height() * i / ticks;
        p.setPen(QPen(kGrid, 1));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        p.setPen(kMuted);
        p.drawText(QRectF(0, y - 9, plot.left() - 8, 18), Qt::AlignRight | Qt::AlignVCenter, format(step * i));
    }

    const double slot = plot.width() / count_;
    QPointF pts[kMaxPoints];
    for (int i = 0; i < count_; ++i)
        pts[i] = QPointF(plot.left() + slot * (i + 0.5),
                         plot.bottom() - values_[i] / axisMax * plot.height());

    QPainterPath line;
    line.moveTo(pts[0]);
    for (int i = 1; i < count_; ++i) {
        const double mx = (pts[i - 1].x() + pts[i].x()) / 2;
        line.cubicTo(QPointF(mx, pts[i - 1].y()), QPointF(mx, pts[i].y()), pts[i]);
    }
    QPainterPath area = line;
    area.lineTo(pts[count_ - 1].x(), plot.bottom());
    area.lineTo(pts[0].x(), plot.bottom());
    area.closeSubpath();
    QLinearGradient fill(0, plot.top(), 0, plot.bottom());
    fill.setColorAt(0, QColor(201, 138, 75, 110));
    fill.setColorAt(1, QColor(201, 138, 75, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawPath(area);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(kLine, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(line);

    for (int i = 0; i < count_; ++i) {
        const bool hot = (i == hover_);
        if (count_ <= 12 || hot) {
            p.setPen(QPen(QColor("#ffffff"), 1.5));
            p.setBrush(hot ? kBrown : kLine);
            p.drawEllipse(pts[i], hot ? 6.0 : 3.8, hot ? 6.0 : 3.8);
        }
        if (hot) {
            QFont bold = small;
            bold.setBold(true);
            p.setFont(bold);
            p.setPen(kText);
            p.drawText(QRectF(pts[i].x() - 30, pts[i].y() - 26, 60, 16), Qt::AlignCenter, format(values_[i]));
            p.setFont(small);
        }
        if (showLabel(i, count_)) {
            p.setPen(hot ? kText : kMuted);
            p.drawText(QRectF(pts[i].x() - 24, plot.bottom() + 6, 48, 18), Qt::AlignCenter, labels_[i]);
        }
    }
}

// -------------------------------------------------------------- donut chart
void ChartWidget::paintDonut(QPainter& p) {
    const double sum = total();
    const bool legendRight = width() >= 330;
    const QRectF area = legendRight ? QRectF(10, 10, width() * 0.52 - 10, height() - 20)
                                    : QRectF(10, 10, width() - 20, height() * 0.62);
    const double d = std::max(60.0, std::min(area.width(), area.height()));
    const double thick = d * 0.17;
    const QRectF ring(area.center().x() - d / 2 + thick / 2, area.center().y() - d / 2 + thick / 2,
                      d - thick, d - thick);

    double start = 90.0;
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < count_; ++i) {
        if (values_[i] <= 0) continue;
        const double span = values_[i] / sum * 360.0;
        const double gap = (span > 12) ? 2.0 : 0.0;
        p.setPen(QPen(colors_[i], thick, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(ring, int(start * 16), int(-(span - gap) * 16));
        start -= span;
    }

    QFont big = p.font();
    big.setPixelSize(int(d * 0.2));
    big.setBold(true);
    p.setFont(big);
    p.setPen(kText);
    p.drawText(QRectF(ring.left(), ring.center().y() - d * 0.17, ring.width(), d * 0.22),
               Qt::AlignCenter, QString::number(int(sum)));
    QFont cap = p.font();
    cap.setBold(false);
    cap.setPixelSize(std::max(10, int(d * 0.075)));
    p.setFont(cap);
    p.setPen(kMuted);
    p.drawText(QRectF(ring.left(), ring.center().y() + d * 0.04, ring.width(), d * 0.12),
               Qt::AlignCenter, caption_);

    // legend
    QFont f = p.font();
    f.setPixelSize(13);
    p.setFont(f);
    const double lx = legendRight ? width() * 0.56 : 20;
    const double ly = legendRight ? (height() - count_ * 30) / 2.0 : height() * 0.70;
    const double rowH = legendRight ? 30 : 20;
    for (int i = 0; i < count_; ++i) {
        const double y = ly + i * rowH;
        p.setPen(Qt::NoPen);
        p.setBrush(colors_[i]);
        p.drawEllipse(QPointF(lx + 6, y + 10), 5.5, 5.5);
        p.setPen(kText);
        p.drawText(QRectF(lx + 20, y, 110, 20), Qt::AlignVCenter | Qt::AlignLeft, labels_[i]);
        p.setPen(kMuted);
        const int pct = int(std::lround(values_[i] / sum * 100.0));
        p.drawText(QRectF(lx + 100, y, 90, 20), Qt::AlignVCenter | Qt::AlignRight,
                   QString("%1  (%2%)").arg(int(values_[i])).arg(pct));
    }
}

// ------------------------------------------------------------- hover / tips
void ChartWidget::mouseMoveEvent(QMouseEvent* event) {
    if (kind_ == Donut || count_ == 0) return;
    const QRectF plot = plotRect();
    const QPoint pos = eventPos(event);
    int idx = -1;
    if (pos.x() >= plot.left() && pos.x() <= plot.right() && pos.y() >= plot.top() - 10 && pos.y() <= height()) {
        idx = int((pos.x() - plot.left()) / (plot.width() / count_));
        if (idx < 0 || idx >= count_) idx = -1;
    }
    if (idx != hover_) {
        hover_ = idx;
        update();
    }
    if (idx >= 0)
        QToolTip::showText(mapToGlobal(pos), labels_[idx] + ": " + format(values_[idx]), this);
    else
        QToolTip::hideText();
}

void ChartWidget::leaveEvent(QEvent*) {
    hover_ = -1;
    update();
}

} // namespace gui
