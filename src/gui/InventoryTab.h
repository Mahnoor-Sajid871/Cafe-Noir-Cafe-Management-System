#pragma once
#include <QWidget>
#include "datastructures/InventoryList.h"
#include "datastructures/MenuList.h"
#include "datastructures/OrderList.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;

namespace gui {

// Inventory (doubly linked list of ingredients). Tracks stock levels, units,
// minimum stock thresholds, manual restocking, and low/out-of-stock alerts.
class InventoryTab : public QWidget {
    Q_OBJECT
public:
    InventoryTab(cn::InventoryList& inventory, cn::MenuList& menu, cn::OrderList& orders,
                 QWidget* parent = nullptr);
    void refresh();

signals:
    void dataChanged();
    void statusMessage(const QString& text, bool isError);

private slots:
    void onAdd();
    void onUpdate();
    void onAddStock();
    void onDeleteByName();
    void onDeleteFront();
    void onDeleteEnd();
    void onDeleteAtPosition();
    void onSearch();
    void onShowAll();
    void onClear();
    void onRowSelected();
    void onLocationChanged(int index);

private:
    cn::InventoryList& inventory_;
    cn::MenuList&      menu_;
    cn::OrderList&     orders_;

    QLabel*       alertBanner_;
    QLineEdit*    nameEdit_;
    QLineEdit*    qtyEdit_;
    QComboBox*    unitBox_;
    QLineEdit*    minStockEdit_;
    QLineEdit*    addStockEdit_;
    QComboBox*    locationBox_;
    QLabel*       positionLabel_;
    QSpinBox*     positionSpin_;
    QLineEdit*    searchEdit_;
    QComboBox*    viewBox_;
    QComboBox*    filterBox_;
    QTableWidget* table_;

    void fillTable();
    void updateBanner();
    void putRow(int row, int position, const cn::IngredientNode& n);
    bool readDouble(const QLineEdit* edit, const QString& label, double& out);
    void ok(const QString& m)   { emit statusMessage(m, false); }
    void fail(const QString& m);
};

} // namespace gui
