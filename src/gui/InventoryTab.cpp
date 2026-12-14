#include "InventoryTab.h"
#include "GuiCommon.h"
#include "datastructures/StringUtil.h"

#include <QBrush>
#include <QColor>
#include <QComboBox>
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
#include <ctime>

namespace gui {

namespace {
enum Column { ColNo = 0, ColName, ColQty, ColUnit, ColMin, ColStatus, ColActions };
enum Location { AtFront = 0, AtEnd = 1, AtPosition = 2 };
enum StockFilter { FilterAll = 0, FilterLow = 1, FilterOut = 2 };
const double kEps = 1e-9;

QString formatNum(double v) {
    return QString::number(v, 'f', (v == std::floor(v)) ? 0 : 2);
}
} // namespace

InventoryTab::InventoryTab(cn::InventoryList& inventory, cn::MenuList& menu,
                           cn::OrderList& orders, QWidget* parent)
    : QWidget(parent), inventory_(inventory), menu_(menu), orders_(orders) {
    auto* root = new QVBoxLayout(this);

    // ---- alert summary banner
    alertBanner_ = new QLabel;
    alertBanner_->setWordWrap(true);
    alertBanner_->setStyleSheet(
        "QLabel { background: #ffffff; border: 1px solid #e8ddd1; border-radius: 8px; "
        "padding: 8px 12px; font-weight: 600; color: #5b3a29; }");
    root->addWidget(alertBanner_);

    // ---- form
    auto* formBox = new QGroupBox("Ingredient Details", this);
    auto* grid = new QGridLayout(formBox);

    nameEdit_ = new QLineEdit;
    nameEdit_->setPlaceholderText("e.g. Coffee Beans");
    qtyEdit_ = new QLineEdit;
    qtyEdit_->setPlaceholderText("e.g. 1000");
    unitBox_ = new QComboBox;
    unitBox_->addItems({"g", "ml", "pieces"});
    minStockEdit_ = new QLineEdit;
    minStockEdit_->setPlaceholderText("e.g. 200");
    addStockEdit_ = new QLineEdit;
    addStockEdit_->setPlaceholderText("e.g. 500");
    addStockEdit_->setMaximumWidth(120);

    locationBox_ = new QComboBox;
    locationBox_->addItems({"Front", "End", "Position"});
    locationBox_->setCurrentIndex(AtEnd);
    positionLabel_ = new QLabel("Position:");
    positionSpin_ = new QSpinBox;
    positionSpin_->setRange(1, 99999);
    positionLabel_->setVisible(false);
    positionSpin_->setVisible(false);

    grid->addWidget(new QLabel("Ingredient:"),     0, 0); grid->addWidget(nameEdit_,     0, 1);
    grid->addWidget(new QLabel("Quantity:"),       0, 2); grid->addWidget(qtyEdit_,      0, 3);
    grid->addWidget(new QLabel("Unit:"),           0, 4); grid->addWidget(unitBox_,      0, 5);
    grid->addWidget(new QLabel("Min Stock:"),      1, 0); grid->addWidget(minStockEdit_, 1, 1);
    grid->addWidget(new QLabel("Insert at:"),      1, 2); grid->addWidget(locationBox_,  1, 3);
    grid->addWidget(positionLabel_,                1, 4); grid->addWidget(positionSpin_, 1, 5);

    auto* restockRow = new QHBoxLayout;
    auto* addStockBtn = new QPushButton("Add Stock (+)");
    restockRow->addWidget(addStockEdit_);
    restockRow->addWidget(addStockBtn);
    restockRow->addStretch(1);
    grid->addWidget(new QLabel("Manual Restock:"), 2, 0);
    grid->addLayout(restockRow, 2, 1, 1, 5);

    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    root->addWidget(formBox);

    // ---- buttons
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);

    auto* addBtn = new QPushButton("Add Ingredient");
    connect(addBtn, &QPushButton::clicked, this, &InventoryTab::onAdd);

    auto* actionsBtn = new QPushButton("Actions");
    actionsBtn->setObjectName("actionsBtn");
    auto* actionsMenu = new QMenu(actionsBtn);

    auto* insertMenu = actionsMenu->addMenu("Insert");
    connect(insertMenu->addAction("Insert at Front"), &QAction::triggered, this, [this]() {
        locationBox_->setCurrentIndex(AtFront);
        onAdd();
    });
    connect(insertMenu->addAction("Insert at End"), &QAction::triggered, this, [this]() {
        locationBox_->setCurrentIndex(AtEnd);
        onAdd();
    });
    connect(insertMenu->addAction("Insert at Position..."), &QAction::triggered, this, [this]() {
        bool okPos = false;
        const int maxPos = inventory_.count() + 1;
        const int pos = QInputDialog::getInt(
            this, "Insert Ingredient at Position",
            QString("Position (1 to %1):").arg(maxPos),
            1, 1, maxPos, 1, &okPos);
        if (!okPos) return;
        locationBox_->setCurrentIndex(AtPosition);
        positionSpin_->setValue(pos);
        onAdd();
    });

    auto* deleteMenu = actionsMenu->addMenu("Delete");
    connect(deleteMenu->addAction("Delete from Front"),    &QAction::triggered, this, &InventoryTab::onDeleteFront);
    connect(deleteMenu->addAction("Delete from End"),      &QAction::triggered, this, &InventoryTab::onDeleteEnd);
    connect(deleteMenu->addAction("Delete at Position..."),&QAction::triggered, this, &InventoryTab::onDeleteAtPosition);
    connect(deleteMenu->addAction("Delete Selected Record"),&QAction::triggered, this, &InventoryTab::onDeleteByName);

    actionsMenu->addSeparator();
    connect(actionsMenu->addAction("Update Selected Record"), &QAction::triggered, this, &InventoryTab::onUpdate);
    connect(actionsMenu->addAction("Search Record"),          &QAction::triggered, this, &InventoryTab::onSearch);
    connect(actionsMenu->addAction("Display / View All"),     &QAction::triggered, this, &InventoryTab::onShowAll);
    actionsBtn->setMenu(actionsMenu);

    auto* clearBtn = new QPushButton("Clear");
    clearBtn->setObjectName("secondaryBtn");
    connect(clearBtn, &QPushButton::clicked, this, &InventoryTab::onClear);

    buttons->addWidget(addBtn);
    buttons->addWidget(actionsBtn);
    buttons->addWidget(clearBtn);
    buttons->addStretch(1);
    root->addLayout(buttons);

    // ---- search + filter
    auto* searchRow = new QHBoxLayout;
    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText("Ingredient name");
    searchEdit_->setMaximumWidth(200);
    auto* searchBtn = new QPushButton("Search");
    viewBox_ = new QComboBox;
    viewBox_->addItems({"Forward", "Backward"});
    filterBox_ = new QComboBox;
    filterBox_->addItems({"All Ingredients", "Low Stock Only", "Out of Stock Only"});
    auto* showBtn = new QPushButton("Show All");
    connect(searchBtn,   &QPushButton::clicked, this, &InventoryTab::onSearch);
    connect(showBtn,     &QPushButton::clicked, this, &InventoryTab::onShowAll);
    connect(searchEdit_, &QLineEdit::returnPressed, this, &InventoryTab::onSearch);
    connect(viewBox_,    QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { fillTable(); });
    connect(filterBox_,  QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { fillTable(); });

    searchRow->addWidget(new QLabel("Search:"));
    searchRow->addWidget(searchEdit_);
    searchRow->addWidget(searchBtn);
    searchRow->addSpacing(12);
    searchRow->addWidget(new QLabel("View:"));
    searchRow->addWidget(viewBox_);
    searchRow->addWidget(new QLabel("Filter:"));
    searchRow->addWidget(filterBox_);
    searchRow->addWidget(showBtn);
    searchRow->addStretch(1);
    root->addLayout(searchRow);

    // ---- table
    table_ = makeTable({"No.", "Ingredient", "Quantity", "Unit", "Min Stock", "Status", ""}, this);
    table_->horizontalHeader()->setSectionResizeMode(ColNo,      QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColQty,     QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColUnit,    QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColMin,     QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColStatus,  QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColActions, QHeaderView::Fixed);
    table_->setColumnWidth(ColNo,      58);
    table_->setColumnWidth(ColQty,     110);
    table_->setColumnWidth(ColUnit,    80);
    table_->setColumnWidth(ColMin,     110);
    table_->setColumnWidth(ColStatus,  130);
    table_->setColumnWidth(ColActions, 44);
    root->addWidget(table_, 1);

    connect(addStockBtn,  &QPushButton::clicked, this, &InventoryTab::onAddStock);
    connect(table_,       &QTableWidget::itemSelectionChanged, this, &InventoryTab::onRowSelected);
    connect(locationBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &InventoryTab::onLocationChanged);

    refresh();
}

void InventoryTab::refresh() {
    updateBanner();
    fillTable();
}

void InventoryTab::updateBanner() {
    const int total = inventory_.count();
    const int low   = inventory_.lowStockCount();
    const int out   = inventory_.outOfStockCount();

    QString summary = QString("Total Ingredients: %1   •   Low Stock: %2   •   Out of Stock: %3")
                          .arg(total).arg(low).arg(out);

    if (out > 0) {
        alertBanner_->setText("WARNING — Out of stock! " + summary);
        alertBanner_->setStyleSheet(
            "QLabel { background: #fdecea; border: 1px solid #f5c6cb; border-radius: 8px; "
            "padding: 8px 12px; font-weight: bold; color: #b71c1c; }");
    } else if (low > 0) {
        alertBanner_->setText("LOW STOCK ALERT — " + summary);
        alertBanner_->setStyleSheet(
            "QLabel { background: #fff8e1; border: 1px solid #f3c77f; border-radius: 8px; "
            "padding: 8px 12px; font-weight: bold; color: #7a4f0a; }");
    } else {
        alertBanner_->setText("Inventory Healthy — " + summary);
        alertBanner_->setStyleSheet(
            "QLabel { background: #ffffff; border: 1px solid #e8ddd1; border-radius: 8px; "
            "padding: 8px 12px; font-weight: 600; color: #2e6b34; }");
    }
}

void InventoryTab::putRow(int row, int position, const cn::IngredientNode& n) {
    setCell(table_, row, ColNo,   QString::number(position));
    setCell(table_, row, ColName, toQ(n.name));
    setCell(table_, row, ColQty,  formatNum(n.quantity));
    setCell(table_, row, ColUnit, toQ(n.unit));
    setCell(table_, row, ColMin,  formatNum(n.minStock));

    QString label = "IN STOCK";
    QColor bg("#4f9a4a");
    QColor fg("#ffffff");
    if (n.quantity <= kEps) {
        label = "OUT OF STOCK";
        bg = QColor("#c0392b");
        fg = QColor("#ffffff");
    } else if (n.quantity <= n.minStock + kEps) {
        label = "LOW STOCK";
        bg = QColor("#f3c77f");
        fg = QColor("#5a3b0a");
    }
    QTableWidgetItem* st = setCell(table_, row, ColStatus, label);
    QFont bold = st->font();
    bold.setBold(true);
    st->setFont(bold);
    st->setBackground(QBrush(bg));
    st->setForeground(QBrush(fg));

    const QString ingName = toQ(n.name);
    auto* rowMenu = new QMenu(table_);
    connect(rowMenu->addAction("Load to Form"), &QAction::triggered, this, [this, ingName]() {
        for (int r = 0; r < table_->rowCount(); ++r) {
            if (table_->item(r, ColName) && table_->item(r, ColName)->text() == ingName) {
                table_->selectRow(r);
                onRowSelected();
                nameEdit_->setFocus();
                break;
            }
        }
    });
    connect(rowMenu->addAction("Delete Ingredient"), &QAction::triggered, this, [this, ingName]() {
        nameEdit_->setText(ingName);
        onDeleteByName();
    });
    table_->setCellWidget(row, ColActions, makeRowActionButton(rowMenu, table_));
}

void InventoryTab::fillTable() {
    QSignalBlocker block(table_);
    table_->clearContents();
    table_->setRowCount(0);

    const int filter = filterBox_->currentIndex();
    const bool forward = (viewBox_->currentIndex() == 0);
    const int total = inventory_.count();
    int listIdx = 0;

    auto draw = [&](const cn::IngredientNode& n) {
        const int pos = forward ? (listIdx + 1) : (total - listIdx);
        ++listIdx;
        if (filter == FilterLow && !(n.quantity > kEps && n.quantity <= n.minStock + kEps)) return;
        if (filter == FilterOut && !(n.quantity <= kEps)) return;

        const int r = table_->rowCount();
        table_->insertRow(r);
        putRow(r, pos, n);
    };

    if (forward) inventory_.traverseForward(draw);
    else         inventory_.traverseBackward(draw);
}

void InventoryTab::fail(const QString& m) {
    emit statusMessage(m, true);
    QMessageBox::warning(this, "Inventory Validation", m);
}

bool InventoryTab::readDouble(const QLineEdit* edit, const QString& label, double& out) {
    const QString t = edit->text().trimmed();
    if (t.isEmpty()) { fail(label + " cannot be empty."); return false; }
    bool numeric = false;
    const double v = t.toDouble(&numeric);
    if (!numeric || !std::isfinite(v)) { fail(label + " must be a valid number."); return false; }
    out = v;
    return true;
}

void InventoryTab::onAdd() {
    const QString trimmedName = nameEdit_->text().trimmed();
    if (trimmedName.isEmpty()) {
        fail("Please enter ingredient name.");
        nameEdit_->setFocus();
        return;
    }
    const QString unitQ = unitBox_->currentText().trimmed();
    if (unitQ.isEmpty()) {
        fail("Please select ingredient unit.");
        unitBox_->setFocus();
        return;
    }
    double qty = 0.0, minStk = 0.0;
    if (!readDouble(qtyEdit_, "Stock quantity", qty) || qty <= 0.0) {
        if (qty <= 0.0 && !qtyEdit_->text().trimmed().isEmpty()) {
            fail("Please enter a valid stock quantity.");
        }
        qtyEdit_->setFocus();
        return;
    }
    if (!readDouble(minStockEdit_, "Minimum stock level", minStk)) {
        minStockEdit_->setFocus();
        return;
    }
    if (minStk < 0.0) {
        fail("Minimum stock level cannot be negative.");
        minStockEdit_->setFocus();
        return;
    }

    const std::string name = toStd(trimmedName);
    if (inventory_.search(name) != nullptr) {
        fail(QString("Ingredient '%1' already exists.").arg(trimmedName));
        nameEdit_->setFocus();
        return;
    }
    const std::string unit = toStd(unitQ);
    const int location = locationBox_->currentIndex();
    try {
        if (location == AtFront)      inventory_.insertFront(name, qty, unit, minStk);
        else if (location == AtEnd)   inventory_.insertEnd(name, qty, unit, minStk);
        else                          inventory_.insertAt(positionSpin_->value(), name, qty, unit, minStk);
        ok(QString("Ingredient '%1' added (%2 %3).").arg(trimmedName, formatNum(qty), toQ(unit)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void InventoryTab::onUpdate() {
    const int r = table_->currentRow();
    if (r < 0 || table_->item(r, ColName) == nullptr) {
        fail("Select an ingredient in the table first, edit its details, and press Update.");
        return;
    }
    const QString trimmedName = nameEdit_->text().trimmed();
    if (trimmedName.isEmpty()) { fail("Please enter ingredient name."); nameEdit_->setFocus(); return; }
    const QString unitQ = unitBox_->currentText().trimmed();
    if (unitQ.isEmpty()) { fail("Please select ingredient unit."); unitBox_->setFocus(); return; }
    double qty = 0.0, minStk = 0.0;
    if (!readDouble(qtyEdit_, "Stock quantity", qty)) { qtyEdit_->setFocus(); return; }
    if (qty < 0.0) { fail("Stock quantity cannot be negative."); qtyEdit_->setFocus(); return; }
    if (!readDouble(minStockEdit_, "Minimum stock level", minStk)) { minStockEdit_->setFocus(); return; }
    if (minStk < 0.0) { fail("Minimum stock level cannot be negative."); minStockEdit_->setFocus(); return; }

    const std::string oldName = toStd(table_->item(r, ColName)->text());
    const std::string newName = toStd(trimmedName);
    const std::string unit    = toStd(unitQ);
    try {
        inventory_.update(oldName, newName, qty, unit, minStk);
        if (!cn::util::equalsIgnoreCase(oldName, newName)) {
            menu_.renameIngredientInRecipes(oldName, newName);
            orders_.renameIngredientInDeducted(oldName, newName);
        }
        ok(QString("Ingredient '%1' updated.").arg(nameEdit_->text().trimmed()));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void InventoryTab::onAddStock() {
    const QString name = nameEdit_->text().trimmed();
    if (inventory_.isEmpty()) { fail("Inventory is empty."); return; }
    if (name.isEmpty()) { fail("Please enter ingredient name."); nameEdit_->setFocus(); return; }
    double delta = 0.0;
    if (!readDouble(addStockEdit_, "Restock amount", delta)) { addStockEdit_->setFocus(); return; }
    if (delta <= 0.0) { fail("Restock amount must be greater than zero."); addStockEdit_->setFocus(); return; }
    try {
        inventory_.addStock(toStd(name), delta, static_cast<long long>(std::time(nullptr)));
        const cn::IngredientNode* node = inventory_.search(toStd(name));
        ok(QString("Added %1 %2 to '%3' (new stock: %4 %2).")
               .arg(formatNum(delta), toQ(node->unit), toQ(node->name), formatNum(node->quantity)));
        addStockEdit_->clear();
        qtyEdit_->setText(formatNum(node->quantity));
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void InventoryTab::onDeleteByName() {
    const QString name = nameEdit_->text().trimmed();
    if (inventory_.isEmpty()) { fail("Inventory is empty."); return; }
    if (name.isEmpty()) { fail("Type or select the ingredient name you want to delete."); return; }
    if (inventory_.search(toStd(name)) == nullptr) {
        fail(QString("Ingredient '%1' was not found.").arg(name));
        return;
    }
    const auto answer = QMessageBox::question(
        this, "Delete ingredient",
        QString("Delete '%1' from inventory? Any menu recipes using it will also remove it.").arg(name));
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::IngredientRecord rec = inventory_.deleteByName(toStd(name));
        menu_.removeIngredientFromRecipes(rec.name);
        ok(QString("Ingredient '%1' deleted.").arg(toQ(rec.name)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void InventoryTab::onDeleteFront() {
    if (inventory_.isEmpty()) { fail("Inventory is empty."); return; }
    const auto answer = QMessageBox::question(
        this, "Delete first ingredient", "Delete the first ingredient in inventory?");
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::IngredientRecord rec = inventory_.deleteFront();
        menu_.removeIngredientFromRecipes(rec.name);
        ok(QString("First ingredient '%1' deleted.").arg(toQ(rec.name)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void InventoryTab::onDeleteEnd() {
    if (inventory_.isEmpty()) { fail("Inventory is empty."); return; }
    const auto answer = QMessageBox::question(
        this, "Delete last ingredient", "Delete the last ingredient in inventory?");
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::IngredientRecord rec = inventory_.deleteEnd();
        menu_.removeIngredientFromRecipes(rec.name);
        ok(QString("Last ingredient '%1' deleted.").arg(toQ(rec.name)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void InventoryTab::onDeleteAtPosition() {
    if (inventory_.isEmpty()) { fail("Inventory is empty."); return; }
    bool okPos = false;
    const int pos = QInputDialog::getInt(
        this, "Delete Ingredient at Position",
        QString("Position (1 to %1):").arg(inventory_.count()),
        1, 1, inventory_.count(), 1, &okPos);
    if (!okPos) return;
    const auto answer = QMessageBox::question(
        this, "Delete ingredient",
        QString("Delete ingredient at position #%1? Any menu recipes using it will also remove it.").arg(pos));
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::IngredientRecord rec = inventory_.deleteAt(pos);
        menu_.removeIngredientFromRecipes(rec.name);
        ok(QString("Ingredient '%1' at position %2 deleted.").arg(toQ(rec.name)).arg(pos));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void InventoryTab::onSearch() {
    const QString name = searchEdit_->text().trimmed();
    if (name.isEmpty()) { fail("Enter an ingredient name to search for."); return; }
    if (inventory_.isEmpty()) { fail("Inventory is empty."); return; }
    const cn::IngredientNode* node = inventory_.search(toStd(name));
    if (node == nullptr) { fail(QString("Ingredient '%1' was not found.").arg(name)); return; }
    const int pos = inventory_.positionOf(toStd(name));
    {
        QSignalBlocker block(table_);
        table_->clearContents();
        table_->setRowCount(1);
        putRow(0, pos, *node);
    }
    ok(QString("'%1' found at position %2. Click \"Show All\" to see every ingredient.")
           .arg(toQ(node->name)).arg(pos));
}

void InventoryTab::onShowAll() {
    searchEdit_->clear();
    filterBox_->setCurrentIndex(FilterAll);
    fillTable();
    ok(QString("Showing all %1 ingredient(s).").arg(inventory_.count()));
}

void InventoryTab::onClear() {
    nameEdit_->clear();
    qtyEdit_->clear();
    unitBox_->setCurrentIndex(0);
    minStockEdit_->clear();
    addStockEdit_->clear();
    positionSpin_->setValue(1);
    table_->clearSelection();
}

void InventoryTab::onRowSelected() {
    const int r = table_->currentRow();
    if (r < 0 || table_->item(r, ColName) == nullptr) return;
    nameEdit_->setText(table_->item(r, ColName)->text());
    qtyEdit_->setText(table_->item(r, ColQty)->text());
    unitBox_->setCurrentText(table_->item(r, ColUnit)->text());
    minStockEdit_->setText(table_->item(r, ColMin)->text());
}

void InventoryTab::onLocationChanged(int index) {
    const bool showPos = (index == AtPosition);
    positionLabel_->setVisible(showPos);
    positionSpin_->setVisible(showPos);
}

} // namespace gui
