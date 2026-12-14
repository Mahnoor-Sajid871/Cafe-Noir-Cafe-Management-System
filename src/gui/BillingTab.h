#pragma once
#include <QWidget>
#include "datastructures/BaristaList.h"
#include "datastructures/CategoryList.h"
#include "datastructures/InventoryList.h"
#include "datastructures/MenuList.h"
#include "datastructures/OrderList.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;

namespace gui {

// Barista-style POS & Billing screen backed by a manual cn::OrderItemList cart.
class BillingTab : public QWidget {
    Q_OBJECT
public:
    BillingTab(cn::OrderList& orders, cn::MenuList& menu,
               cn::BaristaList& baristas, cn::InventoryList& inventory,
               cn::CategoryList& categories, double& taxRate,
               QWidget* parent = nullptr);
    void refresh();
    void resetForm();

signals:
    void dataChanged();
    void statusMessage(const QString& text, bool isError);

private slots:
    void onAddSelectedToCart();
    void onIncreaseQty();
    void onDecreaseQty();
    void onRemoveCartItem();
    void onClearCart();
    void onPlaceAndBill();
    void onExactAmount();
    void onSettleExisting();
    void onViewInvoice();
    void onPaymentChanged();
    void onTaxChanged(double value);

private:
    cn::OrderList&     orders_;
    cn::MenuList&      menu_;
    cn::BaristaList&   baristas_;
    cn::InventoryList& inventory_;
    cn::CategoryList&  categories_;
    double&            taxRate_;

    cn::OrderItemList  cart_;   // manual singly linked list of cart items

    // Left: catalog + cart
    QComboBox*    catFilterBox_;
    QLineEdit*    catalogSearchEdit_;
    QSpinBox*     addQtySpin_;
    QTableWidget* catalogTable_;
    QTableWidget* cartTable_;
    QLabel*       cartInfoLabel_;

    // Right: order info + bill summary + payment + existing order lookup
    QLineEdit*      idEdit_;
    QLineEdit*      customerEdit_;
    QComboBox*      statusBox_;
    QComboBox*      locationBox_;
    QDoubleSpinBox* taxSpin_;
    QLabel*         subtotalLabel_;
    QLabel*         taxAmountLabel_;
    QLabel*         grandTotalLabel_;
    QComboBox*      payMethodBox_;
    QComboBox*      payStatusBox_;
    QLineEdit*      amountPaidEdit_;
    QLabel*         changeLabel_;
    QComboBox*      existingOrderBox_;

    void fillCategoryFilter();
    void fillCatalogTable();
    void fillCartTable();
    void fillExistingOrdersBox();
    void updateBillSummary();
    void suggestNextId();
    bool readAmountPaid(double& out);
    void ok(const QString& m)   { emit statusMessage(m, false); }
    void fail(const QString& m);
};

} // namespace gui
