#include "BillingTab.h"
#include "GuiCommon.h"
#include "InvoiceDialog.h"
#include "datastructures/CafeService.h"
#include "datastructures/StringUtil.h"

#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace gui {

namespace {

QString money(double v) {
    return "Rs " + QString::number(v, 'f', 2);
}

QString stockSummaryForMenu(const cn::MenuList& menu, const cn::InventoryList& inv,
                            const std::string& itemName) {
    if (menu.recipeCount(itemName) == 0) return "No recipe";
    bool missing = false;
    bool low     = false;
    menu.traverseRecipe(itemName, [&](const cn::RecipeItemNode& r) {
        const cn::IngredientNode* ing = inv.search(r.ingredient);
        if (ing == nullptr || ing->quantity + 1e-9 < r.amountPerUnit) missing = true;
        else if (ing->quantity <= ing->minStock + 1e-9) low = true;
    });
    if (missing) return "Out / Low";
    if (low)     return "Low";
    return "Ready";
}

} // namespace

BillingTab::BillingTab(cn::OrderList& orders, cn::MenuList& menu,
                       cn::BaristaList& baristas, cn::InventoryList& inventory,
                       cn::CategoryList& categories, double& taxRate, QWidget* parent)
    : QWidget(parent),
      orders_(orders), menu_(menu), baristas_(baristas),
      inventory_(inventory), categories_(categories), taxRate_(taxRate) {
    auto* root = new QHBoxLayout(this);
    root->setSpacing(12);

    // ===================================================== LEFT: Catalog + Cart
    auto* leftCol = new QVBoxLayout;
    leftCol->setSpacing(8);

    auto* catBox = new QGroupBox("Menu Catalog", this);
    auto* catLay = new QVBoxLayout(catBox);

    auto* filterRow = new QHBoxLayout;
    filterRow->setSpacing(6);
    catFilterBox_ = new QComboBox;
    catFilterBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    catFilterBox_->setMinimumWidth(90);
    catalogSearchEdit_ = new QLineEdit;
    catalogSearchEdit_->setPlaceholderText("Filter item...");
    catalogSearchEdit_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    catalogSearchEdit_->setMinimumWidth(60);
    addQtySpin_ = new QSpinBox;
    addQtySpin_->setRange(1, 99);
    addQtySpin_->setValue(1);
    auto* addCartBtn = new QPushButton("Add to Cart");
    filterRow->addWidget(catFilterBox_);
    filterRow->addWidget(catalogSearchEdit_, 1);
    filterRow->addWidget(new QLabel("Qty:"));
    filterRow->addWidget(addQtySpin_);
    filterRow->addWidget(addCartBtn);
    catLay->addLayout(filterRow);

    catalogTable_ = makeTable({"Item", "Category", "Price (Rs)", "Stock"}, this);
    catalogTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    catalogTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    catalogTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    catalogTable_->setColumnWidth(1, 100);
    catalogTable_->setColumnWidth(2, 95);
    catalogTable_->setColumnWidth(3, 85);
    catLay->addWidget(catalogTable_, 1);
    leftCol->addWidget(catBox, 5);

    auto* cartBox = new QGroupBox("Order Cart", this);
    auto* cartLay = new QVBoxLayout(cartBox);

    cartTable_ = makeTable({"Item", "Qty", "Unit Price", "Subtotal"}, this);
    cartTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    cartTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    cartTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    cartTable_->setColumnWidth(1, 60);
    cartTable_->setColumnWidth(2, 95);
    cartTable_->setColumnWidth(3, 100);
    cartLay->addWidget(cartTable_, 1);

    auto* cartBtns = new QHBoxLayout;
    cartBtns->setSpacing(6);
    auto* incBtn   = new QPushButton("+1");
    auto* decBtn   = new QPushButton("-1");
    auto* remBtn   = new QPushButton("Remove Item");
    remBtn->setObjectName("dangerBtn");
    auto* clrBtn   = new QPushButton("Clear Cart");
    cartInfoLabel_ = new QLabel("Items: 0");
    cartInfoLabel_->setStyleSheet("font-weight: 600; color: #5b3a29;");
    cartBtns->addWidget(incBtn);
    cartBtns->addWidget(decBtn);
    cartBtns->addWidget(remBtn);
    cartBtns->addWidget(clrBtn);
    cartBtns->addStretch(1);
    cartLay->addWidget(cartInfoLabel_);
    cartLay->addLayout(cartBtns);
    leftCol->addWidget(cartBox, 4);

    // ===================================================== RIGHT: Order, Bill, Payment (scrollable)
    auto* rightScroll = new QScrollArea(this);
    rightScroll->setWidgetResizable(true);
    rightScroll->setFrameShape(QFrame::NoFrame);
    rightScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    rightScroll->setMinimumWidth(460);
    auto* rightPanel = new QWidget;
    auto* rightCol = new QVBoxLayout(rightPanel);
    rightCol->setContentsMargins(0, 0, 8, 0);
    rightCol->setSpacing(10);

    // Order info
    auto* ordBox = new QGroupBox("Order Details", rightPanel);
    auto* ordGrid = new QGridLayout(ordBox);
    ordGrid->setContentsMargins(12, 14, 12, 12);
    ordGrid->setVerticalSpacing(8);
    ordGrid->setHorizontalSpacing(8);
    idEdit_ = new QLineEdit;
    idEdit_->setPlaceholderText("e.g. 101");
    idEdit_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    idEdit_->setMinimumWidth(50);
    customerEdit_ = new QLineEdit;
    customerEdit_->setPlaceholderText("Customer name");
    customerEdit_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    customerEdit_->setMinimumWidth(70);
    statusBox_ = new QComboBox;
    statusBox_->addItems({"Pending", "Preparing", "Ready", "Served"});
    statusBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    statusBox_->setMinimumWidth(75);
    locationBox_ = new QComboBox;
    locationBox_->addItems({"End", "Front"});
    locationBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    locationBox_->setMinimumWidth(65);

    ordGrid->addWidget(new QLabel("Order ID:"),  0, 0); ordGrid->addWidget(idEdit_,       0, 1);
    ordGrid->addWidget(new QLabel("Customer:"),  0, 2); ordGrid->addWidget(customerEdit_, 0, 3);
    ordGrid->addWidget(new QLabel("Status:"),    1, 0); ordGrid->addWidget(statusBox_,    1, 1);
    ordGrid->addWidget(new QLabel("Insert at:"), 1, 2); ordGrid->addWidget(locationBox_,  1, 3);
    ordGrid->setColumnStretch(1, 1);
    ordGrid->setColumnStretch(3, 1);
    rightCol->addWidget(ordBox);

    // Bill Summary (NO discount fields or buttons)
    auto* billBox = new QGroupBox("Bill Summary", rightPanel);
    auto* billGrid = new QGridLayout(billBox);
    billGrid->setContentsMargins(12, 14, 12, 12);
    billGrid->setVerticalSpacing(8);
    billGrid->setHorizontalSpacing(14);
    subtotalLabel_ = new QLabel("Rs 0.00");
    subtotalLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    subtotalLabel_->setMinimumHeight(22);

    taxSpin_ = new QDoubleSpinBox;
    taxSpin_->setRange(0.0, 100.0);
    taxSpin_->setDecimals(2);
    taxSpin_->setSingleStep(0.5);
    taxSpin_->setSuffix(" %");
    taxSpin_->setValue(taxRate_);
    taxSpin_->setMinimumHeight(28);
    taxSpin_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    taxAmountLabel_ = new QLabel("Rs 0.00");
    taxAmountLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    taxAmountLabel_->setMinimumHeight(22);

    grandTotalLabel_ = new QLabel("Rs 0.00");
    grandTotalLabel_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    grandTotalLabel_->setMinimumHeight(28);
    grandTotalLabel_->setStyleSheet("font-family: Georgia, serif; font-size: 18px; font-weight: bold; color: #5b3a29;");

    auto* lblSub = new QLabel("Subtotal:");    lblSub->setMinimumWidth(105);
    auto* lblTax = new QLabel("Tax (%):");     lblTax->setMinimumWidth(105);
    auto* lblTaxAmt = new QLabel("Tax Amount:"); lblTaxAmt->setMinimumWidth(105);
    auto* lblGrand = new QLabel("Grand Total:"); lblGrand->setMinimumWidth(105);

    billGrid->addWidget(lblSub,    0, 0); billGrid->addWidget(subtotalLabel_,   0, 1);
    billGrid->addWidget(lblTax,    1, 0); billGrid->addWidget(taxSpin_,         1, 1);
    billGrid->addWidget(lblTaxAmt, 2, 0); billGrid->addWidget(taxAmountLabel_,  2, 1);
    billGrid->addWidget(lblGrand,  3, 0); billGrid->addWidget(grandTotalLabel_, 3, 1);
    billGrid->setColumnStretch(1, 1);
    rightCol->addWidget(billBox);

    // Payment
    auto* payBox = new QGroupBox("Payment", rightPanel);
    auto* payGrid = new QGridLayout(payBox);
    payGrid->setContentsMargins(12, 14, 12, 12);
    payGrid->setVerticalSpacing(8);
    payGrid->setHorizontalSpacing(10);
    payMethodBox_ = new QComboBox;
    payMethodBox_->addItems({"Cash", "Card"});
    payMethodBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    payStatusBox_ = new QComboBox;
    payStatusBox_->addItems({"Paid", "Unpaid"});
    payStatusBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    amountPaidEdit_ = new QLineEdit("0.00");
    amountPaidEdit_->setPlaceholderText("Amount received");
    amountPaidEdit_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    amountPaidEdit_->setMinimumWidth(70);
    auto* exactBtn = new QPushButton("Exact");
    changeLabel_ = new QLabel("Rs 0.00");
    changeLabel_->setMinimumHeight(22);
    changeLabel_->setStyleSheet("font-weight: bold; color: #2e6b34;");

    auto* paidRow = new QHBoxLayout;
    paidRow->setSpacing(6);
    paidRow->addWidget(amountPaidEdit_, 1);
    paidRow->addWidget(exactBtn);

    payGrid->addWidget(new QLabel("Method:"),      0, 0); payGrid->addWidget(payMethodBox_, 0, 1);
    payGrid->addWidget(new QLabel("Status:"),      0, 2); payGrid->addWidget(payStatusBox_, 0, 3);
    payGrid->addWidget(new QLabel("Amount Paid:"), 1, 0); payGrid->addLayout(paidRow,       1, 1, 1, 3);
    payGrid->addWidget(new QLabel("Change:"),      2, 0); payGrid->addWidget(changeLabel_,  2, 1, 1, 3);
    payGrid->setColumnStretch(1, 1);
    payGrid->setColumnStretch(3, 1);
    rightCol->addWidget(payBox);

    auto* placeBtn = new QPushButton("Place Order & Generate Invoice");
    placeBtn->setMinimumHeight(40);
    rightCol->addWidget(placeBtn);

    // Existing Order Settlement & Invoice Lookup
    auto* settleBox = new QGroupBox("Existing Orders & Invoices", rightPanel);
    auto* settleLay = new QVBoxLayout(settleBox);
    settleLay->setContentsMargins(12, 14, 12, 12);
    settleLay->setSpacing(8);
    existingOrderBox_ = new QComboBox;
    existingOrderBox_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    auto* settleBtns = new QHBoxLayout;
    settleBtns->setSpacing(8);
    auto* settlePayBtn = new QPushButton("Settle Payment");
    auto* viewInvBtn   = new QPushButton("View / Print Invoice");
    settleBtns->addWidget(settlePayBtn);
    settleBtns->addWidget(viewInvBtn);
    settleLay->addWidget(existingOrderBox_);
    settleLay->addLayout(settleBtns);
    rightCol->addWidget(settleBox);
    rightCol->addStretch(1);

    rightScroll->setWidget(rightPanel);
    root->addLayout(leftCol, 5);
    root->addWidget(rightScroll, 5);

    // ---- wiring
    connect(catFilterBox_,      QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { fillCatalogTable(); });
    connect(catalogSearchEdit_, &QLineEdit::textChanged,
            this, [this](const QString&) { fillCatalogTable(); });
    connect(addCartBtn,         &QPushButton::clicked, this, &BillingTab::onAddSelectedToCart);
    connect(catalogTable_,      &QTableWidget::cellDoubleClicked,
            this, [this](int, int) { onAddSelectedToCart(); });
    connect(incBtn,             &QPushButton::clicked, this, &BillingTab::onIncreaseQty);
    connect(decBtn,             &QPushButton::clicked, this, &BillingTab::onDecreaseQty);
    connect(remBtn,             &QPushButton::clicked, this, &BillingTab::onRemoveCartItem);
    connect(clrBtn,             &QPushButton::clicked, this, &BillingTab::onClearCart);
    connect(placeBtn,           &QPushButton::clicked, this, &BillingTab::onPlaceAndBill);
    connect(exactBtn,           &QPushButton::clicked, this, &BillingTab::onExactAmount);
    connect(settlePayBtn,       &QPushButton::clicked, this, &BillingTab::onSettleExisting);
    connect(viewInvBtn,         &QPushButton::clicked, this, &BillingTab::onViewInvoice);
    connect(taxSpin_,           QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &BillingTab::onTaxChanged);
    connect(payMethodBox_,      QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { onPaymentChanged(); });
    connect(payStatusBox_,      QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { onPaymentChanged(); });
    connect(amountPaidEdit_,    &QLineEdit::textChanged,
            this, [this](const QString&) { updateBillSummary(); });

    suggestNextId();
    refresh();
}

void BillingTab::refresh() {
    {
        QSignalBlocker block(taxSpin_);
        taxSpin_->setValue(taxRate_);
    }
    fillCategoryFilter();
    fillCatalogTable();
    fillCartTable();
    fillExistingOrdersBox();
    if (idEdit_->text().trimmed().isEmpty()) suggestNextId();
    updateBillSummary();
}

void BillingTab::resetForm() {
    cart_.clear();
    customerEdit_->clear();
    addQtySpin_->setValue(1);
    payMethodBox_->setCurrentIndex(0);
    payStatusBox_->setCurrentIndex(0);
    amountPaidEdit_->setText("0.00");
    suggestNextId();
    refresh();
}

void BillingTab::suggestNextId() {
    idEdit_->setText(QString::number(orders_.nextAvailableId()));
}

void BillingTab::fillCategoryFilter() {
    const QString keep = catFilterBox_->currentText();
    QSignalBlocker block(catFilterBox_);
    catFilterBox_->clear();
    catFilterBox_->addItem("All Categories");
    categories_.traverse([&](const cn::CategoryNode& c) {
        catFilterBox_->addItem(toQ(c.name));
    });
    const int idx = catFilterBox_->findText(keep);
    if (idx >= 0) catFilterBox_->setCurrentIndex(idx);
}

void BillingTab::fillCatalogTable() {
    QSignalBlocker block(catalogTable_);
    catalogTable_->clearContents();
    catalogTable_->setRowCount(0);

    const bool filterCat = (catFilterBox_->currentIndex() > 0);
    const std::string wantedCat = toStd(catFilterBox_->currentText());
    const QString query = catalogSearchEdit_->text().trimmed();

    menu_.traverseForward([&](const cn::MenuNode& m) {
        if (filterCat && !cn::util::equalsIgnoreCase(m.category, wantedCat)) return;
        if (!query.isEmpty() && !toQ(m.name).contains(query, Qt::CaseInsensitive)) return;
        const int r = catalogTable_->rowCount();
        catalogTable_->insertRow(r);
        setCell(catalogTable_, r, 0, toQ(m.name));
        setCell(catalogTable_, r, 1, toQ(m.category));
        setCell(catalogTable_, r, 2, QString::number(m.price, 'f', 2));
        setCell(catalogTable_, r, 3, stockSummaryForMenu(menu_, inventory_, m.name));
    });
}

void BillingTab::fillCartTable() {
    const int prevRow = cartTable_->currentRow();
    const QString prevName = (prevRow >= 0 && cartTable_->item(prevRow, 0) != nullptr)
        ? cartTable_->item(prevRow, 0)->text() : QString();

    QSignalBlocker block(cartTable_);
    cartTable_->clearContents();
    cartTable_->setRowCount(cart_.lineCount());

    int row = 0;
    int reselect = -1;
    cart_.traverse([&](const cn::OrderItemNode& item) {
        setCell(cartTable_, row, 0, toQ(item.name));
        setCell(cartTable_, row, 1, QString::number(item.quantity));
        setCell(cartTable_, row, 2, QString::number(item.unitPrice, 'f', 2));
        setCell(cartTable_, row, 3, QString::number(item.subtotal(), 'f', 2));
        if (!prevName.isEmpty() && toQ(item.name) == prevName) reselect = row;
        ++row;
    });
    if (reselect >= 0) cartTable_->selectRow(reselect);

    cartInfoLabel_->setText(QString("Items: %1 (%2 cups/units)")
                                .arg(cart_.lineCount()).arg(cart_.totalQuantity()));
}

void BillingTab::fillExistingOrdersBox() {
    const int keepId = existingOrderBox_->currentData().toInt();
    QSignalBlocker block(existingOrderBox_);
    existingOrderBox_->clear();
    orders_.traverse([&](const cn::OrderNode& o) {
        const QString text = QString("#%1 • %2 • %3 • %4 (%5)")
            .arg(o.orderId)
            .arg(toQ(o.invoiceNumber), toQ(o.customer),
                 money(o.amount), toQ(cn::paymentStatusToString(o.paymentStatus)));
        existingOrderBox_->addItem(text, o.orderId);
    });
    const int idx = existingOrderBox_->findData(keepId);
    if (idx >= 0) existingOrderBox_->setCurrentIndex(idx);
    else if (existingOrderBox_->count() > 0) existingOrderBox_->setCurrentIndex(existingOrderBox_->count() - 1);
}

void BillingTab::updateBillSummary() {
    const double sub = cart_.subtotal();
    const double taxAmt = cn::OrderList::roundMoney(sub * (taxRate_ / 100.0));
    const double grand = cn::OrderList::roundMoney(sub + taxAmt);

    subtotalLabel_->setText(money(sub));
    taxAmountLabel_->setText(money(taxAmt));
    grandTotalLabel_->setText(money(grand));

    const bool isCard = (payMethodBox_->currentIndex() == 1);
    const bool isPaid = (payStatusBox_->currentIndex() == 0);

    if (!isPaid) {
        changeLabel_->setText("Rs 0.00 (Unpaid)");
        changeLabel_->setStyleSheet("font-weight: 600; color: #8a7667;");
        return;
    }

    double paid = 0.0;
    if (!readAmountPaid(paid)) {
        changeLabel_->setText("Enter valid amount");
        changeLabel_->setStyleSheet("font-weight: bold; color: #b71c1c;");
        return;
    }

    if (paid + 1e-6 < grand) {
        changeLabel_->setText(QString("Short by %1").arg(money(grand - paid)));
        changeLabel_->setStyleSheet("font-weight: bold; color: #b71c1c;");
    } else if (isCard) {
        changeLabel_->setText("Rs 0.00 (Card Exact)");
        changeLabel_->setStyleSheet("font-weight: bold; color: #2e6b34;");
    } else {
        const double chg = cn::OrderList::roundMoney(std::max(0.0, paid - grand));
        changeLabel_->setText(money(chg));
        changeLabel_->setStyleSheet("font-weight: bold; color: #2e6b34;");
    }
}

void BillingTab::fail(const QString& m) {
    emit statusMessage(m, true);
    QMessageBox::warning(this, "Billing & Payment Validation", m);
}

bool BillingTab::readAmountPaid(double& out) {
    const QString t = amountPaidEdit_->text().trimmed();
    if (t.isEmpty()) { out = 0.0; return false; }
    bool okNum = false;
    const double v = t.toDouble(&okNum);
    if (!okNum || !std::isfinite(v) || v < 0.0) return false;
    out = v;
    return true;
}

void BillingTab::onAddSelectedToCart() {
    const int r = catalogTable_->currentRow();
    if (r < 0 || catalogTable_->item(r, 0) == nullptr) {
        fail("Please select a valid menu item from the catalog.");
        return;
    }
    if (addQtySpin_->value() <= 0) {
        fail("Please enter a valid quantity.");
        addQtySpin_->setFocus();
        return;
    }
    const std::string name = toStd(catalogTable_->item(r, 0)->text());
    const cn::MenuNode* item = menu_.search(name);
    if (item == nullptr) {
        fail("Selected item is no longer on the menu.");
        return;
    }
    try {
        cart_.addItem(item->name, addQtySpin_->value(), item->price);
        fillCartTable();
        onPaymentChanged();
        ok(QString("Added %1 x%2 to cart.").arg(toQ(item->name)).arg(addQtySpin_->value()));
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BillingTab::onIncreaseQty() {
    const int r = cartTable_->currentRow();
    if (r < 0 || cartTable_->item(r, 0) == nullptr) { fail("Select a cart item first."); return; }
    try {
        cart_.increment(toStd(cartTable_->item(r, 0)->text()));
        fillCartTable();
        onPaymentChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BillingTab::onDecreaseQty() {
    const int r = cartTable_->currentRow();
    if (r < 0 || cartTable_->item(r, 0) == nullptr) { fail("Select a cart item first."); return; }
    try {
        cart_.decrement(toStd(cartTable_->item(r, 0)->text()));
        fillCartTable();
        onPaymentChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BillingTab::onRemoveCartItem() {
    const int r = cartTable_->currentRow();
    if (r < 0 || cartTable_->item(r, 0) == nullptr) { fail("Select a cart item to remove."); return; }
    try {
        cart_.removeItem(toStd(cartTable_->item(r, 0)->text()));
        fillCartTable();
        onPaymentChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BillingTab::onClearCart() {
    cart_.clear();
    fillCartTable();
    onPaymentChanged();
}

void BillingTab::onTaxChanged(double value) {
    taxRate_ = value;
    onPaymentChanged();
    emit dataChanged();
}

void BillingTab::onPaymentChanged() {
    const bool isCard = (payMethodBox_->currentIndex() == 1);
    const bool isPaid = (payStatusBox_->currentIndex() == 0);
    const double sub = cart_.subtotal();
    const double taxAmt = cn::OrderList::roundMoney(sub * (taxRate_ / 100.0));
    const double grand = cn::OrderList::roundMoney(sub + taxAmt);

    if (!isPaid) {
        amountPaidEdit_->setText("0.00");
        amountPaidEdit_->setEnabled(false);
    } else {
        amountPaidEdit_->setEnabled(true);
        if (isCard) {
            amountPaidEdit_->setText(QString::number(grand, 'f', 2));
        }
    }
    updateBillSummary();
}

void BillingTab::onExactAmount() {
    const double sub = cart_.subtotal();
    const double taxAmt = cn::OrderList::roundMoney(sub * (taxRate_ / 100.0));
    const double grand = cn::OrderList::roundMoney(sub + taxAmt);
    payStatusBox_->setCurrentIndex(0);
    amountPaidEdit_->setText(QString::number(grand, 'f', 2));
    updateBillSummary();
}

void BillingTab::onPlaceAndBill() {
    if (cart_.isEmpty()) {
        fail("Please add at least one item.");
        return;
    }
    const QString custQ = customerEdit_->text().trimmed();
    if (custQ.isEmpty()) {
        QMessageBox::warning(this, "Invoice & Order Validation", "Customer name is required to generate invoice.");
        emit statusMessage("Please enter customer name.", true);
        customerEdit_->setFocus();
        return;
    }
    bool idOk = false;
    const int id = idEdit_->text().trimmed().toInt(&idOk);
    if (!idOk || id <= 0) {
        fail("Order ID must be a positive whole number.");
        idEdit_->setFocus();
        return;
    }

    const cn::PaymentMethod pm = (payMethodBox_->currentIndex() == 1)
        ? cn::PaymentMethod::Card : cn::PaymentMethod::Cash;
    const cn::PaymentStatus ps = (payStatusBox_->currentIndex() == 0)
        ? cn::PaymentStatus::Paid : cn::PaymentStatus::Unpaid;

    const double sub   = cart_.subtotal();
    const double taxAmt = cn::OrderList::roundMoney(sub * (taxRate_ / 100.0));
    const double grand = cn::OrderList::roundMoney(sub + taxAmt);

    double paid = 0.0;
    if (ps == cn::PaymentStatus::Paid) {
        if (amountPaidEdit_->text().trimmed().isEmpty()) {
            fail("Please enter payment amount.");
            amountPaidEdit_->setFocus();
            return;
        }
        if (!readAmountPaid(paid) || paid <= 0.0) {
            fail("Please enter a valid payment amount.");
            amountPaidEdit_->setFocus();
            return;
        }
        if (paid + 1e-6 < grand) {
            fail("Insufficient payment amount.");
            amountPaidEdit_->setFocus();
            return;
        }
    }

    const cn::InsertLocation loc = (locationBox_->currentIndex() == 1)
        ? cn::InsertLocation::Front : cn::InsertLocation::End;

    try {
        const cn::OrderStatus status = cn::statusFromString(toStd(statusBox_->currentText()));
        cn::CafeService::placeCartOrder(orders_, menu_, baristas_, inventory_,
                                        id, toStd(custQ), cart_,
                                        status, loc, 1, taxRate_, pm, ps, paid);

        const cn::OrderNode* placed = orders_.search(id);
        cart_.clear();
        customerEdit_->clear();
        suggestNextId();
        amountPaidEdit_->setText("0.00");

        emit dataChanged();
        if (placed != nullptr) {
            ok(QString("Order #%1 (%2) placed — Grand Total %3 (%4).")
                   .arg(placed->orderId)
                   .arg(toQ(placed->invoiceNumber))
                   .arg(money(placed->amount))
                   .arg(toQ(cn::paymentStatusToString(placed->paymentStatus))));
            InvoiceDialog dlg(*placed, this);
            dlg.exec();
        }
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BillingTab::onSettleExisting() {
    if (existingOrderBox_->count() == 0) {
        fail("There are no orders to settle.");
        return;
    }
    const int id = existingOrderBox_->currentData().toInt();
    const cn::OrderNode* node = orders_.search(id);
    if (node == nullptr) { fail("Selected order was not found."); return; }
    if (node->status == cn::OrderStatus::Cancelled) {
        fail("Cannot process payment for a cancelled order.");
        return;
    }
    if (node->paymentStatus == cn::PaymentStatus::Paid) {
        fail(QString("Order #%1 is already marked Paid.").arg(id));
        return;
    }
    if (payStatusBox_->currentIndex() != 0) {
        fail("Select 'Paid' and enter a valid payment amount to settle this order.");
        return;
    }

    const cn::PaymentMethod pm = (payMethodBox_->currentIndex() == 1)
        ? cn::PaymentMethod::Card : cn::PaymentMethod::Cash;
    double paid = (pm == cn::PaymentMethod::Card) ? node->amount : 0.0;
    if (pm == cn::PaymentMethod::Cash) {
        if (amountPaidEdit_->text().trimmed().isEmpty()) {
            fail("Please enter payment amount.");
            amountPaidEdit_->setFocus();
            return;
        }
        if (!readAmountPaid(paid) || paid <= 0.0) {
            fail("Please enter a valid payment amount.");
            amountPaidEdit_->setFocus();
            return;
        }
        if (paid + 1e-6 < node->amount) {
            fail("Insufficient payment amount.");
            amountPaidEdit_->setFocus();
            return;
        }
    }

    try {
        cn::CafeService::settlePayment(orders_, id, pm, paid);
        emit dataChanged();
        const cn::OrderNode* settled = orders_.search(id);
        ok(QString("Order #%1 settled as Paid (%2). Change: %3.")
               .arg(id)
               .arg(toQ(cn::paymentMethodToString(pm)))
               .arg(money(settled ? settled->changeAmount : 0.0)));
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BillingTab::onViewInvoice() {
    if (existingOrderBox_->count() == 0) {
        fail("No orders available to generate an invoice.");
        return;
    }
    const int id = existingOrderBox_->currentData().toInt();
    const cn::OrderNode* node = orders_.search(id);
    if (node == nullptr) {
        fail("Selected order was not found.");
        return;
    }
    if (cn::util::trim(node->customer).empty()) {
        QMessageBox::warning(this, "Invoice Validation", "Customer name is required to generate invoice.");
        emit statusMessage("Customer name is required to generate invoice.", true);
        customerEdit_->setFocus();
        return;
    }
    if (node->items.isEmpty() && (cn::util::trim(node->coffee).empty() || node->quantity <= 0)) {
        fail("Cannot generate invoice: order has no valid items.");
        return;
    }
    InvoiceDialog dlg(*node, this);
    dlg.exec();
}

} // namespace gui
