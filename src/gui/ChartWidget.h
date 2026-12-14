#pragma once
// Small painted charts for the dashboard (no QtCharts module needed).
// Holds only a handful of summary numbers (max 31 points) in fixed arrays,
// never order / menu records. Colours are for the dark dashboard theme.
#include <QColor>
#include <QString>
#include <QWidget>

namespace gui {

class ChartWidget : public QWidget {
    Q_OBJECT
public:
    enum Kind { Bars, Line, Donut };
    static const int kMaxPoints = 31;   // up to a month of daily points

    explicit ChartWidget(Kind kind, QWidget* parent = nullptr);

    void setPrefix(const QString& prefix) { prefix_ = prefix; update(); }   // e.g. "Rs "
    void setCenterCaption(const QString& text) { caption_ = text; update(); } // donut only
    void clearData();
    void addPoint(const QString& label, double value, const QColor& color = QColor());

    QSize sizeHint() const override { return QSize(420, 240); }
    QSize minimumSizeHint() const override { return QSize(260, 180); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    Kind    kind_;
    QString prefix_;
    QString caption_;
    QString labels_[kMaxPoints];
    double  values_[kMaxPoints];
    QColor  colors_[kMaxPoints];
    int     count_;
    int     hover_;

    QRectF  plotRect() const;
    double  total() const;
    QString format(double v) const;
    void    paintBars(QPainter& p);
    void    paintLine(QPainter& p);
    void    paintDonut(QPainter& p);
    void    paintEmpty(QPainter& p, const QString& text);
};

} // namespace gui
