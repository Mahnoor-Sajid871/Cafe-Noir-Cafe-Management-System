#pragma once
// Dark "hero" panel with a painted latte cup and coffee beans on the right.
// Child labels / buttons are added to its layout by the caller (text stays on the left).
#include <QWidget>

namespace gui {

class BannerWidget : public QWidget {
    Q_OBJECT
public:
    explicit BannerWidget(QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;
};

} // namespace gui
