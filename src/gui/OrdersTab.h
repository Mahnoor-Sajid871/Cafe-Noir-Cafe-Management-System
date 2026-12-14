#pragma once
#include <QWidget>
#include "datastructures/BaristaList.h"
#include "datastructures/InventoryList.h"
#include "datastructures/MenuList.h"
#include "datastructures/OrderList.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;

namespace gui {

// Orders (singly linked list) integrated with Menu recipes, Inventory deduction,
// Barista circular rotation, and 5-stage OrderStatus lifecycle.
class OrdersTab : public QWidget {
    Q_OBJECT
public:
    OrdersTab(cn::OrderList& orders, cn::MenuList& menu,
              cn::BaristaList& baristas, cn::InventoryList& inventory,
              const double& taxRate, QWidget* parent = nullptr);
    void refresh();                                   // reload table + coffee drop-down
    void resetForm();                                 // clear inputs and suggest next Order ID

signals:
    void dataChanged();
    void statusMessage(const QString& text, bool isError);

private slots:
    void onPlace();
    void onUpdate();
    void onCancelOrder();
    void onViewInvoice();
    void onDeleteById();
    void onDeleteFront();
    void onDeleteEnd();
    void onDeleteAtPosition();
    void onServeNext();
    void onSearch();
    void onShowAll();
    void onClear();
    void onRowSelected();
    void onLocationChanged(int index);
    void updateEstimatedTotal();

private:
    cn::OrderList&     orders_;
    cn::MenuList&      menu_;
    cn::BaristaList&   baristas_;
    cn::InventoryList& inventory_;
    const double&      taxRate_;

    QLineEdit*    idEdit_;
    QLineEdit*    customerEdit_;
    QComboBox*    coffeeBox_;
    QSpinBox*     qtySpin_;
    QLabel*       totalLabel_;
    QComboBox*    statusBox_;
    QComboBox*    locationBox_;
    QLabel*       positionLabel_;
    QSpinBox*     positionSpin_;
    QLineEdit*    searchEdit_;
    QComboBox*    statusFilterBox_;
    QTableWidget* table_;

    void fillTable();
    void fillCoffeeBox();
    void suggestNextId();
    void putRow(int row, int position, const cn::OrderNode& n);
    void showRow(const cn::OrderNode& n, int position);
    bool readId(const QString& text, int& out);
    void ok(const QString& m)   { emit statusMessage(m, false); }
    void fail(const QString& m);
};

} // namespace gui
