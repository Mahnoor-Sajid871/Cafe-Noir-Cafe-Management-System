#include "BaristaTab.h"
#include "GuiCommon.h"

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
#include <QStringList>
#include <QTableWidget>
#include <QTime>
#include <QTimeEdit>
#include <QVBoxLayout>

namespace gui {

namespace {
enum Column { ColNo = 0, ColName, ColShift, ColShiftStatus, ColDuty, ColActions };
enum Location { AtFront = 0, AtEnd = 1, AtPosition = 2 };
} // namespace

BaristaTab::BaristaTab(cn::BaristaList& baristas, cn::OrderList& orders, QWidget* parent)
    : QWidget(parent), baristas_(baristas), orders_(orders) {
    auto* root = new QVBoxLayout(this);

    auto* formBox = new QGroupBox("Barista & Shift Details", this);
    auto* grid = new QGridLayout(formBox);

    nameEdit_ = new QLineEdit;
    nameEdit_->setPlaceholderText("Barista name");
    shiftStartEdit_ = new QTimeEdit(QTime(8, 0));
    shiftStartEdit_->setDisplayFormat("HH:mm");
    shiftEndEdit_ = new QTimeEdit(QTime(22, 0));
    shiftEndEdit_->setDisplayFormat("HH:mm");
    locationBox_ = new QComboBox;
    locationBox_->addItems({"Front", "End", "Position"});
    locationBox_->setCurrentIndex(AtEnd);
    positionLabel_ = new QLabel("Position:");
    positionSpin_ = new QSpinBox;
    positionSpin_->setRange(1, 99999);
    positionLabel_->setVisible(false);
    positionSpin_->setVisible(false);

    dutyLabel_ = new QLabel("Next on duty: -");
    dutyLabel_->setObjectName("dutyLabel");
    dutyLabel_->setStyleSheet("font-weight: 600; color: #5b3a29;");
    dutyLabel_->setWordWrap(true);

    grid->addWidget(new QLabel("Name:"),        0, 0); grid->addWidget(nameEdit_,       0, 1);
    grid->addWidget(new QLabel("Shift Start:"), 0, 2); grid->addWidget(shiftStartEdit_, 0, 3);
    grid->addWidget(new QLabel("Shift End:"),   0, 4); grid->addWidget(shiftEndEdit_,   0, 5);
    grid->addWidget(new QLabel("Insert at:"),   1, 0); grid->addWidget(locationBox_,    1, 1);
    grid->addWidget(positionLabel_,             1, 2); grid->addWidget(positionSpin_,   1, 3);
    grid->addWidget(dutyLabel_,                 2, 0, 1, 6);
    grid->setColumnStretch(1, 1);
    root->addWidget(formBox);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);

    auto* addBtn = new QPushButton("Add Barista");
    connect(addBtn, &QPushButton::clicked, this, &BaristaTab::onAdd);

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
        const int maxPos = baristas_.count() + 1;
        const int pos = QInputDialog::getInt(
            this, "Insert Barista at Position",
            QString("Position (1 to %1):").arg(maxPos),
            1, 1, maxPos, 1, &okPos);
        if (!okPos) return;
        locationBox_->setCurrentIndex(AtPosition);
        positionSpin_->setValue(pos);
        onAdd();
    });

    auto* deleteMenu = actionsMenu->addMenu("Delete");
    connect(deleteMenu->addAction("Delete from Front"),    &QAction::triggered, this, &BaristaTab::onDeleteFront);
    connect(deleteMenu->addAction("Delete from End"),      &QAction::triggered, this, &BaristaTab::onDeleteEnd);
    connect(deleteMenu->addAction("Delete at Position..."),&QAction::triggered, this, &BaristaTab::onDeleteAtPosition);
    connect(deleteMenu->addAction("Delete Selected Record"),&QAction::triggered, this, &BaristaTab::onDeleteByName);

    actionsMenu->addSeparator();
    connect(actionsMenu->addAction("Update Selected / Shift"), &QAction::triggered, this, &BaristaTab::onUpdate);
    connect(actionsMenu->addAction("Advance Duty Rotation"),   &QAction::triggered, this, &BaristaTab::onNext);
    connect(actionsMenu->addAction("Search Record"),           &QAction::triggered, this, &BaristaTab::onSearch);
    connect(actionsMenu->addAction("Display / View All"),      &QAction::triggered, this, &BaristaTab::onShowAll);
    actionsBtn->setMenu(actionsMenu);

    auto* clearBtn = new QPushButton("Clear");
    clearBtn->setObjectName("secondaryBtn");
    connect(clearBtn, &QPushButton::clicked, this, &BaristaTab::onClear);

    buttons->addWidget(addBtn);
    buttons->addWidget(actionsBtn);
    buttons->addWidget(clearBtn);
    buttons->addStretch(1);
    root->addLayout(buttons);

    auto* searchRow = new QHBoxLayout;
    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText("Barista name");
    searchEdit_->setMaximumWidth(200);
    auto* searchBtn = new QPushButton("Search");
    auto* allBtn = new QPushButton("Show All");
    connect(searchBtn, &QPushButton::clicked, this, &BaristaTab::onSearch);
    connect(allBtn,    &QPushButton::clicked, this, &BaristaTab::onShowAll);
    connect(searchEdit_, &QLineEdit::returnPressed, this, &BaristaTab::onSearch);
    searchRow->addWidget(new QLabel("Search by name:"));
    searchRow->addWidget(searchEdit_);
    searchRow->addWidget(searchBtn);
    searchRow->addWidget(allBtn);
    searchRow->addStretch(1);
    root->addLayout(searchRow);

    table_ = makeTable({"No.", "Barista", "Shift", "Shift Status", "Rotation Duty", ""}, this);
    table_->horizontalHeader()->setSectionResizeMode(ColNo,          QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColShift,       QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColShiftStatus, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColDuty,        QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColActions,     QHeaderView::Fixed);
    table_->setColumnWidth(ColNo,          56);
    table_->setColumnWidth(ColShift,       140);
    table_->setColumnWidth(ColShiftStatus, 120);
    table_->setColumnWidth(ColDuty,        210);
    table_->setColumnWidth(ColActions,     44);
    root->addWidget(table_, 1);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &BaristaTab::onRowSelected);
    connect(locationBox_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BaristaTab::onLocationChanged);
}

void BaristaTab::refresh() {
    fillTable();
    updateDutyLabel();
}

void BaristaTab::updateDutyLabel() {
    const cn::BaristaNode* duty = baristas_.duty();
    const QTime now = QTime::currentTime();
    QStringList onShift;
    baristas_.traverse([&](const cn::BaristaNode& n, bool) {
        if (cn::BaristaList::isTimeInShift(n.shiftStart, n.shiftEnd, now.hour(), now.minute())) {
            onShift << toQ(n.name);
        }
    });
    const QString nextTxt = duty ? toQ(duty->name) : QString("-");
    const QString shiftTxt = onShift.isEmpty() ? QString("None currently in shift") : onShift.join(", ");
    dutyLabel_->setText(
        QString("Next in rotation: %1   •   On shift now (%2): %3")
            .arg(nextTxt, now.toString("HH:mm"), shiftTxt));
}

void BaristaTab::putRow(int row, int position, const cn::BaristaNode& n, bool onDuty) {
    const QTime now = QTime::currentTime();
    const bool activeShift = cn::BaristaList::isTimeInShift(
        n.shiftStart, n.shiftEnd, now.hour(), now.minute());

    auto* a = setCell(table_, row, ColNo, QString::number(position));
    auto* b = setCell(table_, row, ColName, toQ(n.name));
    auto* s = setCell(table_, row, ColShift,
                      QString("%1 - %2").arg(toQ(n.shiftStart), toQ(n.shiftEnd)));
    s->setData(Qt::UserRole,     toQ(n.shiftStart));
    s->setData(Qt::UserRole + 1, toQ(n.shiftEnd));

    auto* ss = setCell(table_, row, ColShiftStatus, activeShift ? "On Shift" : "Off Shift");
    QFont ssBold = ss->font();
    ssBold.setBold(true);
    ss->setFont(ssBold);
    ss->setBackground(QBrush(activeShift ? QColor("#4f9a4a") : QColor("#e8ddd1")));
    ss->setForeground(QBrush(activeShift ? QColor("#ffffff") : QColor("#5b3a29")));

    auto* c = setCell(table_, row, ColDuty, onDuty ? "ON DUTY (next order)" : "");
    if (onDuty) {
        QFont bold = b->font();
        bold.setBold(true);
        for (QTableWidgetItem* it : {a, b, s, c}) {
            it->setBackground(QBrush(QColor("#e6c9a0")));
            it->setForeground(QBrush(QColor("#3e2723")));
            it->setFont(bold);
        }
    }

    const QString baristaName = toQ(n.name);
    auto* rowMenu = new QMenu(table_);
    connect(rowMenu->addAction("Load to Form"), &QAction::triggered, this, [this, baristaName]() {
        for (int r = 0; r < table_->rowCount(); ++r) {
            if (table_->item(r, ColName) && table_->item(r, ColName)->text() == baristaName) {
                table_->selectRow(r);
                onRowSelected();
                nameEdit_->setFocus();
                break;
            }
        }
    });
    connect(rowMenu->addAction("Set On Duty"), &QAction::triggered, this, [this, baristaName]() {
        try {
            baristas_.setDuty(toStd(baristaName));
            ok(QString("'%1' is now next on duty.").arg(baristaName));
            emit dataChanged();
        } catch (const cn::DSError& e) {
            fail(toQ(e.what()));
        }
    });
    connect(rowMenu->addAction("Delete Barista"), &QAction::triggered, this, [this, baristaName]() {
        nameEdit_->setText(baristaName);
        onDeleteByName();
    });
    table_->setCellWidget(row, ColActions, makeRowActionButton(rowMenu, table_));
}

void BaristaTab::fillTable() {
    QSignalBlocker block(table_);
    table_->clearContents();
    table_->setRowCount(baristas_.count());
    int row = 0;
    baristas_.traverse([&](const cn::BaristaNode& n, bool onDuty) {
        putRow(row, row + 1, n, onDuty);
        ++row;
    });
}

void BaristaTab::fail(const QString& m) {
    emit statusMessage(m, true);
    QMessageBox::warning(this, "Barista Validation", m);
}

bool BaristaTab::readName(std::string& out) {
    const QString t = nameEdit_->text().trimmed();
    if (t.isEmpty()) {
        fail("Please enter barista name.");
        nameEdit_->setFocus();
        return false;
    }
    for (const QChar& ch : t) {
        if (!ch.isLetter() && !ch.isSpace()) {
            fail("Barista name may contain letters and spaces only.");
            nameEdit_->setFocus();
            return false;
        }
    }
    out = toStd(t);
    return true;
}

void BaristaTab::onAdd() {
    std::string name;
    if (!readName(name)) return;
    if (baristas_.search(name) != nullptr) {
        fail(QString("Barista '%1' already exists.").arg(toQ(name)));
        nameEdit_->setFocus();
        return;
    }
    const std::string start = toStd(shiftStartEdit_->time().toString("HH:mm"));
    const std::string end   = toStd(shiftEndEdit_->time().toString("HH:mm"));
    if (start == end) {
        fail("Shift start and end times cannot be identical.");
        return;
    }
    const int location = locationBox_->currentIndex();
    try {
        if (location == AtFront)     baristas_.insertFront(name, start, end);
        else if (location == AtEnd)  baristas_.insertEnd(name, start, end);
        else                         baristas_.insertAt(positionSpin_->value(), name, start, end);
        ok(QString("Barista '%1' (%2 - %3) added to the rotation.")
               .arg(toQ(name), toQ(start), toQ(end)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BaristaTab::onUpdate() {
    const int r = table_->currentRow();
    if (r < 0 || table_->item(r, ColName) == nullptr) {
        fail("Select a barista in the table first, edit name or shift times, and press Update / Shift.");
        return;
    }
    std::string newName;
    if (!readName(newName)) return;
    const std::string oldName = toStd(table_->item(r, ColName)->text());
    const std::string start   = toStd(shiftStartEdit_->time().toString("HH:mm"));
    const std::string end     = toStd(shiftEndEdit_->time().toString("HH:mm"));
    try {
        baristas_.update(oldName, newName, start, end);
        const int renamed = orders_.renameBarista(oldName, newName);
        QString msg = QString("Barista '%1' updated (shift %2 - %3).")
                          .arg(toQ(newName), toQ(start), toQ(end));
        if (renamed > 0) msg += QString(" %1 existing order(s) updated.").arg(renamed);
        ok(msg);
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BaristaTab::onDeleteByName() {
    if (baristas_.isEmpty()) { fail("The barista rotation is empty."); return; }
    std::string name;
    if (!readName(name)) return;
    if (baristas_.search(name) == nullptr) {
        fail(QString("Barista '%1' was not found.").arg(toQ(name)));
        return;
    }
    const auto answer = QMessageBox::question(
        this, "Delete barista", QString("Remove barista '%1' from the rotation?").arg(toQ(name)));
    if (answer != QMessageBox::Yes) return;
    try {
        const bool wasOnDuty = baristas_.duty() != nullptr &&
                               baristas_.search(name) == baristas_.duty();
        const std::string removed = baristas_.deleteByName(name);
        QString msg = QString("Barista '%1' removed.").arg(toQ(removed));
        if (wasOnDuty && baristas_.duty() != nullptr)
            msg += QString(" The turn passed to %1.").arg(toQ(baristas_.duty()->name));
        ok(msg);
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BaristaTab::onDeleteFront() {
    if (baristas_.isEmpty()) { fail("The barista rotation is empty."); return; }
    const auto answer = QMessageBox::question(
        this, "Delete first barista", "Remove the first barista in the rotation?");
    if (answer != QMessageBox::Yes) return;
    try {
        ok(QString("First barista '%1' removed.").arg(toQ(baristas_.deleteFront())));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BaristaTab::onDeleteEnd() {
    if (baristas_.isEmpty()) { fail("The barista rotation is empty."); return; }
    const auto answer = QMessageBox::question(
        this, "Delete last barista", "Remove the last barista in the rotation?");
    if (answer != QMessageBox::Yes) return;
    try {
        ok(QString("Last barista '%1' removed.").arg(toQ(baristas_.deleteEnd())));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BaristaTab::onDeleteAtPosition() {
    if (baristas_.isEmpty()) { fail("The barista rotation is empty."); return; }
    bool okPos = false;
    const int pos = QInputDialog::getInt(
        this, "Delete Barista at Position",
        QString("Position (1 to %1):").arg(baristas_.count()),
        1, 1, baristas_.count(), 1, &okPos);
    if (!okPos) return;
    const auto answer = QMessageBox::question(
        this, "Delete barista", QString("Remove barista at position #%1 from the rotation?").arg(pos));
    if (answer != QMessageBox::Yes) return;
    try {
        const std::string removed = baristas_.deleteAt(pos);
        ok(QString("Barista '%1' at position %2 removed.").arg(toQ(removed)).arg(pos));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BaristaTab::onLocationChanged(int index) {
    const bool showPos = (index == AtPosition);
    positionLabel_->setVisible(showPos);
    positionSpin_->setVisible(showPos);
}

void BaristaTab::onNext() {
    try {
        baristas_.advance();
        ok(QString("Next on duty: %1.").arg(toQ(baristas_.duty()->name)));
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void BaristaTab::onSearch() {
    const QString name = searchEdit_->text().trimmed();
    if (name.isEmpty()) { fail("Enter a barista name to search for."); return; }
    if (baristas_.isEmpty()) { fail("The barista rotation is empty."); return; }
    const cn::BaristaNode* node = baristas_.search(toStd(name));
    if (node == nullptr) { fail(QString("Barista '%1' was not found.").arg(name)); return; }
    const int pos = baristas_.positionOf(toStd(name));
    {
        QSignalBlocker block(table_);
        table_->clearContents();
        table_->setRowCount(1);
        putRow(0, pos, *node, node == baristas_.duty());
    }
    ok(QString("Barista '%1' found at position %2. Click \"Show All\" to see the whole rotation.")
           .arg(toQ(node->name)).arg(pos));
}

void BaristaTab::onShowAll() {
    searchEdit_->clear();
    fillTable();
    ok(QString("Showing all %1 barista(s).").arg(baristas_.count()));
}

void BaristaTab::onClear() {
    nameEdit_->clear();
    shiftStartEdit_->setTime(QTime(8, 0));
    shiftEndEdit_->setTime(QTime(22, 0));
    table_->clearSelection();
}

void BaristaTab::onRowSelected() {
    const int r = table_->currentRow();
    if (r < 0 || table_->item(r, ColName) == nullptr) return;
    nameEdit_->setText(table_->item(r, ColName)->text());
    const QString s = table_->item(r, ColShift)->data(Qt::UserRole).toString();
    const QString e = table_->item(r, ColShift)->data(Qt::UserRole + 1).toString();
    const QTime ts = QTime::fromString(s, "HH:mm");
    const QTime te = QTime::fromString(e, "HH:mm");
    if (ts.isValid()) shiftStartEdit_->setTime(ts);
    if (te.isValid()) shiftEndEdit_->setTime(te);
}

} // namespace gui
