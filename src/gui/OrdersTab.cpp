#include "OrdersTab.h"
#include "GuiCommon.h"
#include "InvoiceDialog.h"
#include "datastructures/CafeService.h"
#include "datastructures/StringUtil.h"

#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QDateTime>
#include <QFont>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

namespace gui {

namespace {
enum Column { ColNo = 0, ColId, ColCustomer, ColCoffee, ColQty, ColBarista, ColAmount, ColPayment, ColInvoice, ColDate, ColStatus, ColActions };
enum Location { AtFront = 0, AtEnd = 1, AtPosition = 2 };

void styleStatusItem(QTableWidgetItem* st, cn::OrderStatus status) {
    QFont bold = st->font();
    bold.setBold(true);
    st->setFont(bold);
    switch (status) {
        case cn::OrderStatus::Pending:
            st->setBackground(QBrush(QColor("#f3c77f")));
            st->setForeground(QBrush(QColor("#5a3b0a")));
            break;
        case cn::OrderStatus::Preparing:
            st->setBackground(QBrush(QColor("#ead7b9")));
            st->setForeground(QBrush(QColor("#5b3a29")));
            break;
        case cn::OrderStatus::Ready:
            st->setBackground(QBrush(QColor("#2b7a78")));
            st->setForeground(QBrush(QColor("#ffffff")));
            break;
        case cn::OrderStatus::Served:
            st->setBackground(QBrush(QColor("#4f9a4a")));
            st->setForeground(QBrush(QColor("#ffffff")));
            break;
        case cn::OrderStatus::Cancelled:
            st->setBackground(QBrush(QColor("#e7b4af")));
            st->setForeground(QBrush(QColor("#7d1d16")));
            break;
    }
}
} // namespace

OrdersTab::OrdersTab(cn::OrderList& orders, cn::MenuList& menu,
                     cn::BaristaList& baristas, cn::InventoryList& inventory,
                     const double& taxRate, QWidget* parent)
    : QWidget(parent), orders_(orders), menu_(menu), baristas_(baristas),
      inventory_(inventory), taxRate_(taxRate) {
    auto* root = new QVBoxLayout(this);

    // ---- form
    auto* formBox = new QGroupBox("Order Details", this);
    auto* grid = new QGridLayout(formBox);

    idEdit_ = new QLineEdit;
    idEdit_->setPlaceholderText("e.g. 101");
    customerEdit_ = new QLineEdit;
    customerEdit_->setPlaceholderText("Customer name");
    coffeeBox_ = new QComboBox;
    qtySpin_ = new QSpinBox;
    qtySpin_->setRange(1, 999);
    qtySpin_->setValue(1);
    totalLabel_ = new QLabel("Total: Rs 0");
    totalLabel_->setStyleSheet("font-weight: bold; color: #5b3a29;");

    statusBox_ = new QComboBox;
    statusBox_->addItems({"Pending", "Preparing", "Ready", "Served", "Cancelled"});
    locationBox_ = new QComboBox;
    locationBox_->addItems({"Front", "End", "Position"});
    locationBox_->setCurrentIndex(AtEnd);
    positionLabel_ = new QLabel("Position:");
    positionSpin_ = new QSpinBox;
    positionSpin_->setRange(1, 99999);
    positionLabel_->setVisible(false);
    positionSpin_->setVisible(false);

    grid->addWidget(new QLabel("Order ID:"),  0, 0); grid->addWidget(idEdit_,       0, 1);
    grid->addWidget(new QLabel("Customer:"),  0, 2); grid->addWidget(customerEdit_, 0, 3);
    grid->addWidget(new QLabel("Item:"),      0, 4); grid->addWidget(coffeeBox_,    0, 5);
    grid->addWidget(new QLabel("Quantity:"),  1, 0); grid->addWidget(qtySpin_,      1, 1);
    grid->addWidget(new QLabel("Status:"),    1, 2); grid->addWidget(statusBox_,    1, 3);
    grid->addWidget(totalLabel_,              1, 4, 1, 2);
    grid->addWidget(new QLabel("Insert at:"), 2, 0); grid->addWidget(locationBox_,  2, 1);
    grid->addWidget(positionLabel_,           2, 2); grid->addWidget(positionSpin_, 2, 3);
    grid->setColumnStretch(3, 1);
    grid->setColumnStretch(5, 1);
    root->addWidget(formBox);

    // ---- compact toolbar: primary Place Order + Actions dropdown + search/filter
    auto* toolbar = new QHBoxLayout;
    toolbar->setSpacing(8);

    auto* placeBtn = new QPushButton("Place Order");
    connect(placeBtn, &QPushButton::clicked, this, &OrdersTab::onPlace);

    auto* actionsBtn = new QPushButton("Actions");
    actionsBtn->setObjectName("actionsBtn");
    actionsBtn->setCursor(Qt::PointingHandCursor);
    auto* actionsMenu = new QMenu(actionsBtn);

    auto* insertMenu = actionsMenu->addMenu("Insert");
    insertMenu->addAction("Insert at Front", this, [this]() {
        locationBox_->setCurrentIndex(AtFront);
        onPlace();
    });
    insertMenu->addAction("Insert at End", this, [this]() {
        locationBox_->setCurrentIndex(AtEnd);
        onPlace();
    });
    insertMenu->addAction("Insert at Position...", this, [this]() {
        bool okPos = false;
        const int pos = QInputDialog::getInt(
            this, "Insert Order at Position",
            QString("Position (1 to %1):").arg(orders_.count() + 1),
            1, 1, orders_.count() + 1, 1, &okPos);
        if (!okPos) return;
        locationBox_->setCurrentIndex(AtPosition);
        positionSpin_->setValue(pos);
        onPlace();
    });

    auto* deleteMenu = actionsMenu->addMenu("Delete");
    deleteMenu->addAction("Delete from Front",    this, &OrdersTab::onDeleteFront);
    deleteMenu->addAction("Delete from End",      this, &OrdersTab::onDeleteEnd);
    deleteMenu->addAction("Delete at Position...",this, &OrdersTab::onDeleteAtPosition);
    deleteMenu->addAction("Delete Selected Record", this, &OrdersTab::onDeleteById);

    actionsMenu->addSeparator();
    actionsMenu->addAction("Update Selected Record", this, &OrdersTab::onUpdate);
    actionsMenu->addAction("Serve Next Order",       this, &OrdersTab::onServeNext);
    actionsMenu->addAction("Cancel Selected Order",  this, &OrdersTab::onCancelOrder);
    actionsMenu->addAction("View / Print Invoice",   this, &OrdersTab::onViewInvoice);
    actionsMenu->addSeparator();
    actionsMenu->addAction("Search Record",          this, &OrdersTab::onSearch);
    actionsMenu->addAction("Display / View All",     this, &OrdersTab::onShowAll);
    actionsBtn->setMenu(actionsMenu);

    auto* clearBtn = new QPushButton("Clear");
    clearBtn->setObjectName("secondaryBtn");
    connect(clearBtn, &QPushButton::clicked, this, &OrdersTab::onClear);

    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText("Search Order ID...");
    searchEdit_->setMaximumWidth(140);
    auto* searchBtn = new QPushButton("Search");
    searchBtn->setObjectName("secondaryBtn");
    statusFilterBox_ = new QComboBox;
    statusFilterBox_->addItems({"All Statuses", "Pending", "Preparing", "Ready", "Served", "Cancelled"});
    auto* allBtn = new QPushButton("View All");
    allBtn->setObjectName("secondaryBtn");
    connect(searchBtn,        &QPushButton::clicked, this, &OrdersTab::onSearch);
    connect(allBtn,           &QPushButton::clicked, this, &OrdersTab::onShowAll);
    connect(searchEdit_,      &QLineEdit::returnPressed, this, &OrdersTab::onSearch);
    connect(statusFilterBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { fillTable(); });

    toolbar->addWidget(placeBtn);
    toolbar->addWidget(actionsBtn);
    toolbar->addWidget(clearBtn);
    toolbar->addStretch(1);
    toolbar->addWidget(searchEdit_);
    toolbar->addWidget(searchBtn);
    toolbar->addWidget(statusFilterBox_);
    toolbar->addWidget(allBtn);
    root->addLayout(toolbar);

    // ---- table
    table_ = makeTable({"No.", "Order ID", "Customer", "Item", "Qty", "Barista",
                        "Grand Total", "Payment", "Invoice", "Date", "Status", "Actions"}, this);
    table_->horizontalHeader()->setSectionResizeMode(ColNo,      QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColId,      QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColQty,     QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColAmount,  QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColPayment, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColInvoice, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColDate,    QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColStatus,  QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColActions, QHeaderView::Fixed);
    table_->setColumnWidth(ColNo,      44);
    table_->setColumnWidth(ColId,      72);
    table_->setColumnWidth(ColQty,     46);
    table_->setColumnWidth(ColAmount,  92);
    table_->setColumnWidth(ColPayment, 104);
    table_->setColumnWidth(ColInvoice, 92);
    table_->setColumnWidth(ColDate,    102);
    table_->setColumnWidth(ColStatus,  92);
    table_->setColumnWidth(ColActions, 62);
    root->addWidget(table_, 1);

    suggestNextId();

    connect(table_,       &QTableWidget::itemSelectionChanged, this, &OrdersTab::onRowSelected);
    connect(locationBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &OrdersTab::onLocationChanged);
    connect(coffeeBox_,   QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { updateEstimatedTotal(); });
    connect(qtySpin_,     QOverload<int>::of(&QSpinBox::valueChanged),
            this, [this](int) { updateEstimatedTotal(); });

    updateEstimatedTotal();
}

// ---------------------------------------------------------------- display
void OrdersTab::refresh() {
    fillCoffeeBox();
    fillTable();
    if (idEdit_->text().trimmed().isEmpty()) suggestNextId();
    updateEstimatedTotal();
}

void OrdersTab::resetForm() {
    onClear();
}

void OrdersTab::suggestNextId() {
    idEdit_->setText(QString::number(orders_.nextAvailableId()));
}

void OrdersTab::updateEstimatedTotal() {
    const cn::MenuNode* item = menu_.search(toStd(coffeeBox_->currentText()));
    const double sub = item ? (item->price * qtySpin_->value()) : 0.0;
    const double tax = cn::OrderList::roundMoney(sub * (taxRate_ / 100.0));
    const double grand = cn::OrderList::roundMoney(sub + tax);
    totalLabel_->setText(QString("Total (incl. %1% tax): Rs %2")
                             .arg(QString::number(taxRate_, 'f', 1),
                                  QString::number(grand, 'f', 2)));
}

void OrdersTab::fillTable() {
    const int curRow = table_->currentRow();
    const QString selectedId = (curRow >= 0 && table_->item(curRow, ColId) != nullptr)
        ? table_->item(curRow, ColId)->text() : QString();

    QSignalBlocker block(table_);
    table_->clearContents();
    table_->setRowCount(0);

    const bool filterStatus = (statusFilterBox_->currentIndex() > 0);
    cn::OrderStatus wanted = cn::OrderStatus::Pending;
    if (filterStatus) {
        wanted = cn::statusFromString(toStd(statusFilterBox_->currentText()));
    }

    int position = 0;
    int reselectRow = -1;
    orders_.traverse([&](const cn::OrderNode& n) {
        ++position;
        if (filterStatus && n.status != wanted) return;
        const int r = table_->rowCount();
        table_->insertRow(r);
        putRow(r, position, n);
        if (!selectedId.isEmpty() && QString::number(n.orderId) == selectedId) {
            reselectRow = r;
        }
    });
    if (reselectRow >= 0) table_->selectRow(reselectRow);
}

void OrdersTab::putRow(int row, int position, const cn::OrderNode& n) {
    setCell(table_, row, ColNo,       QString::number(position));
    setCell(table_, row, ColId,       QString::number(n.orderId));
    setCell(table_, row, ColCustomer, toQ(n.customer));
    setCell(table_, row, ColCoffee,   toQ(n.coffee));
    setCell(table_, row, ColQty,      QString::number(n.quantity));
    setCell(table_, row, ColBarista,  toQ(n.barista));
    setCell(table_, row, ColAmount,   QString::number(n.amount, 'f', 2));

    const QString payStr = (n.paymentStatus == cn::PaymentStatus::Paid)
        ? QString("Paid (%1)").arg(toQ(cn::paymentMethodToString(n.paymentMethod)))
        : QString("Unpaid");
    QTableWidgetItem* payCell = setCell(table_, row, ColPayment, payStr);
    QFont pFont = payCell->font();
    pFont.setBold(true);
    payCell->setFont(pFont);
    payCell->setForeground(QBrush(n.paymentStatus == cn::PaymentStatus::Paid
                                      ? QColor("#2e6b34") : QColor("#b71c1c")));

    setCell(table_, row, ColInvoice,  toQ(n.invoiceNumber));
    setCell(table_, row, ColDate,
            QDateTime::fromSecsSinceEpoch(static_cast<qint64>(n.placedAt)).toString("dd MMM yyyy"));
    QTableWidgetItem* st = setCell(table_, row, ColStatus, toQ(cn::statusToString(n.status)));
    styleStatusItem(st, n.status);

    const int orderId = n.orderId;
    auto* rowMenu = new QMenu(table_);
    rowMenu->addAction("View Invoice", this, [this, orderId]() {
        idEdit_->setText(QString::number(orderId));
        onViewInvoice();
    });
    if (n.status != cn::OrderStatus::Served && n.status != cn::OrderStatus::Cancelled) {
        rowMenu->addAction("Mark as Served", this, [this, orderId]() {
            try {
                cn::CafeService::changeOrderStatus(orders_, menu_, inventory_, orderId, cn::OrderStatus::Served);
                ok(QString("Order %1 marked as Served.").arg(orderId));
                emit dataChanged();
            } catch (const cn::DSError& e) { fail(toQ(e.what())); }
        });
    }
    if (n.status != cn::OrderStatus::Cancelled) {
        rowMenu->addAction("Cancel Order", this, [this, orderId]() {
            idEdit_->setText(QString::number(orderId));
            onCancelOrder();
        });
    }
    rowMenu->addSeparator();
    rowMenu->addAction("Delete Order", this, [this, orderId]() {
        idEdit_->setText(QString::number(orderId));
        onDeleteById();
    });
    table_->setCellWidget(row, ColActions, makeRowActionButton(rowMenu, table_));
}

void OrdersTab::showRow(const cn::OrderNode& n, int position) {
    QSignalBlocker block(table_);
    table_->clearContents();
    table_->setRowCount(1);
    putRow(0, position, n);
}

void OrdersTab::fillCoffeeBox() {
    const QString keep = coffeeBox_->currentText();
    QSignalBlocker block(coffeeBox_);
    coffeeBox_->clear();
    menu_.traverseForward([&](const cn::MenuNode& n) { coffeeBox_->addItem(toQ(n.name)); });
    const int idx = coffeeBox_->findText(keep);
    if (idx >= 0) coffeeBox_->setCurrentIndex(idx);
}

// --------------------------------------------------------------- helpers
bool OrdersTab::readId(const QString& text, int& out) {
    const QString t = text.trimmed();
    if (t.isEmpty()) { fail("Order ID cannot be empty."); return false; }
    bool numeric = false;
    const int v = t.toInt(&numeric);
    if (!numeric) { fail("Order ID must be a whole number."); return false; }
    if (v <= 0)   { fail("Order ID must be greater than zero."); return false; }
    out = v;
    return true;
}

void OrdersTab::fail(const QString& m) {
    emit statusMessage(m, true);
    QMessageBox::warning(this, "Orders Validation", m);
}

// ---------------------------------------------------------------- actions
void OrdersTab::onPlace() {
    int id = 0;
    if (!readId(idEdit_->text(), id)) { idEdit_->setFocus(); return; }
    const QString custQ = customerEdit_->text().trimmed();
    if (custQ.isEmpty()) {
        fail("Please enter customer name.");
        customerEdit_->setFocus();
        return;
    }
    const std::string customer = toStd(custQ);
    const std::string coffee   = toStd(coffeeBox_->currentText());
    const int qty              = qtySpin_->value();
    if (qty <= 0) {
        fail("Please enter a valid quantity.");
        qtySpin_->setFocus();
        return;
    }
    const int location         = locationBox_->currentIndex();
    const int position         = positionSpin_->value();

    try {
        const cn::OrderStatus status = cn::statusFromString(toStd(statusBox_->currentText()));
        const cn::InsertLocation loc = static_cast<cn::InsertLocation>(location);
        cn::CafeService::placeOrder(orders_, menu_, baristas_, inventory_,
                                    id, customer, coffee, qty, status, loc, position,
                                    taxRate_, cn::PaymentMethod::Cash, cn::PaymentStatus::Unpaid, 0.0);
        const cn::OrderNode* placed = orders_.search(id);
        ok(QString("Order %1 (%2 x%3) placed for %4, assigned to %5.")
               .arg(id).arg(toQ(coffee)).arg(qty)
               .arg(custQ, placed ? toQ(placed->barista) : QString()));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void OrdersTab::onUpdate() {
    int id = 0;
    if (!readId(idEdit_->text(), id)) { idEdit_->setFocus(); return; }
    const cn::OrderNode* existing = orders_.search(id);
    if (existing == nullptr) {
        fail(QString("Order ID %1 was not found.").arg(id));
        return;
    }
    const QString custQ = customerEdit_->text().trimmed();
    if (custQ.isEmpty()) {
        fail("Please enter customer name.");
        customerEdit_->setFocus();
        return;
    }
    const std::string customer = toStd(custQ);
    const std::string coffee   = toStd(coffeeBox_->currentText());
    const int qty              = qtySpin_->value();
    if (qty <= 0) {
        fail("Please enter a valid quantity.");
        qtySpin_->setFocus();
        return;
    }
    try {
        const cn::OrderStatus st = cn::statusFromString(toStd(statusBox_->currentText()));
        if (existing->status == cn::OrderStatus::Cancelled && st != cn::OrderStatus::Cancelled) {
            fail("Cancelled orders cannot be served or reopened.");
            return;
        }
        cn::CafeService::updateOrder(orders_, menu_, inventory_, id, customer, coffee, qty, st);
        ok(QString("Order %1 updated (%2).").arg(id).arg(toQ(cn::statusToString(st))));
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void OrdersTab::onCancelOrder() {
    int id = 0;
    if (!readId(idEdit_->text(), id)) return;
    if (orders_.isEmpty()) { fail("The order list is empty."); return; }
    const cn::OrderNode* node = orders_.search(id);
    if (node == nullptr) { fail(QString("Order ID %1 was not found.").arg(id)); return; }
    if (node->status == cn::OrderStatus::Cancelled) {
        fail(QString("Order %1 is already Cancelled.").arg(id));
        return;
    }
    const auto answer = QMessageBox::question(
        this, "Cancel order",
        QString("Cancel Order ID %1 (%2 x%3)? Any deducted ingredients will be restored.")
            .arg(id).arg(toQ(node->coffee)).arg(node->quantity));
    if (answer != QMessageBox::Yes) return;
    try {
        const bool hadStock = node->stockDeducted;
        cn::CafeService::changeOrderStatus(orders_, menu_, inventory_, id, cn::OrderStatus::Cancelled);
        ok(hadStock ? QString("Order %1 cancelled and deducted ingredients restored.").arg(id)
                    : QString("Order %1 cancelled.").arg(id));
        statusBox_->setCurrentText("Cancelled");
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void OrdersTab::onViewInvoice() {
    int id = 0;
    if (!readId(idEdit_->text(), id)) return;
    if (orders_.isEmpty()) { fail("The order list is empty."); return; }
    const cn::OrderNode* node = orders_.search(id);
    if (node == nullptr) { fail(QString("Order ID %1 was not found.").arg(id)); return; }
    if (cn::util::trim(node->customer).empty()) {
        QMessageBox::warning(this, "Invoice Validation", "Customer name is required to generate invoice.");
        customerEdit_->setFocus();
        return;
    }
    InvoiceDialog dlg(*node, this);
    dlg.exec();
}

void OrdersTab::onDeleteById() {
    int id = 0;
    if (!readId(idEdit_->text(), id)) return;
    if (orders_.isEmpty()) { fail("The order list is empty."); return; }
    if (orders_.search(id) == nullptr) {
        fail(QString("Order ID %1 was not found.").arg(id));
        return;
    }
    const auto answer = QMessageBox::question(
        this, "Delete order", QString("Delete Order ID %1?").arg(id));
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::OrderRecord r = cn::CafeService::deleteOrderById(orders_, inventory_, id);
        ok(QString("Order %1 (%2) deleted%3.")
               .arg(r.orderId).arg(toQ(r.customer),
               r.stockDeducted ? " and deducted ingredients restored" : ""));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void OrdersTab::onDeleteFront() {
    if (orders_.isEmpty()) { fail("The order list is empty."); return; }
    const auto answer = QMessageBox::question(
        this, "Delete first order", "Delete the first order in the list?");
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::OrderRecord r = cn::CafeService::deleteOrderFront(orders_, inventory_);
        ok(QString("First order (ID %1, %2) deleted.").arg(r.orderId).arg(toQ(r.customer)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void OrdersTab::onDeleteEnd() {
    if (orders_.isEmpty()) { fail("The order list is empty."); return; }
    const auto answer = QMessageBox::question(
        this, "Delete last order", "Delete the last order in the list?");
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::OrderRecord r = cn::CafeService::deleteOrderEnd(orders_, inventory_);
        ok(QString("Last order (ID %1, %2) deleted.").arg(r.orderId).arg(toQ(r.customer)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void OrdersTab::onDeleteAtPosition() {
    if (orders_.isEmpty()) { fail("The order list is empty."); return; }
    bool okPos = false;
    const int pos = QInputDialog::getInt(
        this, "Delete Order at Position",
        QString("Position (1 to %1):").arg(orders_.count()),
        1, 1, orders_.count(), 1, &okPos);
    if (!okPos) return;
    const auto answer = QMessageBox::question(
        this, "Delete order at position", QString("Delete order at position %1?").arg(pos));
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::OrderRecord r = cn::CafeService::deleteOrderAt(orders_, inventory_, pos);
        ok(QString("Order at position %1 (ID %2, %3) deleted.").arg(pos).arg(r.orderId).arg(toQ(r.customer)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void OrdersTab::onServeNext() {
    try {
        const cn::OrderRecord r = orders_.serveNext();
        ok(QString("Served order %1: %2 x%3 for %4 (barista %5).")
               .arg(r.orderId).arg(toQ(r.coffee)).arg(r.quantity)
               .arg(toQ(r.customer), toQ(r.barista)));
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(orders_.isEmpty() ? QString("There are no orders to serve.") : toQ(e.what()));
    }
}

void OrdersTab::onSearch() {
    int id = 0;
    if (!readId(searchEdit_->text(), id)) return;
    if (orders_.isEmpty()) { fail("The order list is empty."); return; }
    const cn::OrderNode* node = orders_.search(id);
    if (node == nullptr) {
        fail(QString("Order ID %1 was not found.").arg(id));
        return;
    }
    const int pos = orders_.positionOf(id);
    showRow(*node, pos);
    ok(QString("Order %1 found at position %2. Click \"Show All\" to see every order.")
           .arg(id).arg(pos));
}

void OrdersTab::onShowAll() {
    searchEdit_->clear();
    statusFilterBox_->setCurrentIndex(0);
    fillTable();
    ok(QString("Showing all %1 order(s).").arg(orders_.count()));
}

void OrdersTab::onClear() {
    customerEdit_->clear();
    fillCoffeeBox();
    coffeeBox_->setEnabled(true);
    qtySpin_->setEnabled(true);
    qtySpin_->setValue(1);
    statusBox_->setCurrentIndex(0);
    positionSpin_->setValue(1);
    table_->clearSelection();
    suggestNextId();
    updateEstimatedTotal();
}

void OrdersTab::onRowSelected() {
    const int r = table_->currentRow();
    if (r < 0 || table_->item(r, ColId) == nullptr) return;
    const int id = table_->item(r, ColId)->text().toInt();
    const cn::OrderNode* node = orders_.search(id);
    idEdit_->setText(table_->item(r, ColId)->text());
    customerEdit_->setText(table_->item(r, ColCustomer)->text());
    const QString coffee = table_->item(r, ColCoffee)->text();
    int idx = coffeeBox_->findText(coffee);
    if (idx < 0) {
        coffeeBox_->addItem(coffee);
        idx = coffeeBox_->count() - 1;
    }
    coffeeBox_->setCurrentIndex(idx);
    const bool isMulti = (node != nullptr && node->items.lineCount() > 1);
    coffeeBox_->setEnabled(!isMulti);
    qtySpin_->setEnabled(!isMulti);
    qtySpin_->setValue(table_->item(r, ColQty)->text().toInt());
    statusBox_->setCurrentIndex(statusBox_->findText(table_->item(r, ColStatus)->text()));
    updateEstimatedTotal();
}

void OrdersTab::onLocationChanged(int index) {
    const bool showPos = (index == AtPosition);
    positionLabel_->setVisible(showPos);
    positionSpin_->setVisible(showPos);
}

} // namespace gui
