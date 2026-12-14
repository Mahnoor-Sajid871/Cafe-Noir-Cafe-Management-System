#pragma once
#include <QWidget>
#include "datastructures/BaristaList.h"
#include "datastructures/InventoryList.h"
#include "datastructures/MenuList.h"
#include "datastructures/OrderList.h"

class QComboBox;
class QFrame;
class QLabel;
class QProgressBar;

namespace gui {

class ChartWidget;
class Sparkline;

// Read-only overview. Every number comes from walking the linked lists
// (traverse callbacks); only a few summary numbers are kept in fixed arrays for the charts.
class DashboardTab : public QWidget {
    Q_OBJECT
public:
    DashboardTab(const cn::OrderList& orders, const cn::MenuList& menu,
                 const cn::BaristaList& baristas, const cn::InventoryList& inventory,
                 QWidget* parent = nullptr);
    void refresh();

signals:
    void viewAllOrdersRequested();     // "View All" in Recent Orders  -> Orders page
    void exploreMenuRequested();       // "View All" / "Explore Menu"  -> Menu page

private:
    static const int kMonths = 6;

    const cn::OrderList&     orders_;
    const cn::MenuList&      menu_;
    const cn::BaristaList&   baristas_;
    const cn::InventoryList& inventory_;

    struct Kpi { QLabel* value; QLabel* change; Sparkline* spark; };
    Kpi kOrders_, kSales_, kCustomers_, kAvg_;

    // Operations status strip (Order pipeline counts, Low stock, Baristas on duty)
    QLabel* stPending_;
    QLabel* stPreparing_;
    QLabel* stReady_;
    QLabel* stServed_;
    QLabel* stCancelled_;
    QLabel* lowStockLabel_;
    QLabel* baristasOnDutyLabel_;

    QComboBox*   metricBox_;
    QComboBox*   rangeBox_;
    ChartWidget* salesChart_;

    struct RecentRow { QWidget* row; QLabel* thumb; QLabel* name; QLabel* sub; QLabel* pill; };
    RecentRow recent_[4];
    QLabel*   recentEmpty_;

    struct TopRow { QWidget* row; QLabel* thumb; QLabel* name; QProgressBar* bar; QLabel* pct; };
    TopRow  top_[3];
    QLabel* topEmpty_;

    // Payment breakdown analytics
    QLabel*       payCashLabel_;
    QLabel*       payCardLabel_;
    QLabel*       payRatioLabel_;
    QProgressBar* payCashBar_;
    QProgressBar* payCardBar_;
};

} // namespace gui
