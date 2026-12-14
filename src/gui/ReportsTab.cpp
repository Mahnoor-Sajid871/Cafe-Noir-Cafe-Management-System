#include "ReportsTab.h"
#include "AppPaths.h"
#include "GuiCommon.h"

#include <QApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QSizePolicy>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextDocument>
#include <QVBoxLayout>

#include <algorithm>
#include <ctime>
#include <fstream>

namespace gui {

namespace {

QString formatRs(double amt) {
    static const QLocale en(QLocale::English, QLocale::UnitedStates);
    return QString("Rs %1").arg(en.toString(amt, 'f', 2));
}

QFrame* createKpiCard(const QString& title, QLabel*& titleLbl, QLabel*& valLbl, QLabel*& subLbl) {
    auto* card = new QFrame;
    card->setObjectName("kpi");
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* lay = new QVBoxLayout(card);
    lay->setContentsMargins(14, 10, 14, 10);
    lay->setSpacing(3);

    titleLbl = new QLabel(title);
    titleLbl->setObjectName("kpiTitle");
    titleLbl->setWordWrap(true);

    valLbl = new QLabel("-");
    valLbl->setObjectName("kpiValue");
    valLbl->setWordWrap(true);

    subLbl = new QLabel("-");
    subLbl->setObjectName("rowSub");
    subLbl->setWordWrap(true);

    lay->addWidget(titleLbl);
    lay->addWidget(valLbl);
    lay->addWidget(subLbl);
    lay->addStretch(1);
    return card;
}

} // namespace

ReportsTab::ReportsTab(const cn::OrderList& orders, const cn::MenuList& menu,
                       const cn::BaristaList& baristas, const cn::InventoryList& inventory,
                       const cn::CategoryList& categories, QWidget* parent)
    : QWidget(parent), orders_(orders), menu_(menu), baristas_(baristas),
      inventory_(inventory), categories_(categories) {

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(12);

    // ================= 1. Controls Bar =================
    auto* controlCard = new QFrame;
    controlCard->setObjectName("card");
    auto* ctrlLay = new QVBoxLayout(controlCard);
    ctrlLay->setContentsMargins(14, 10, 14, 10);
    ctrlLay->setSpacing(8);

    auto* topRow = new QHBoxLayout;
    topRow->setSpacing(10);

    // Report Type selector
    auto* repLbl = new QLabel("Report:");
    repLbl->setObjectName("rowName");
    reportCombo_ = new QComboBox;
    reportCombo_->setObjectName("smallCombo");
    reportCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    reportCombo_->addItem("1. Sales Summary & Orders", 0);
    reportCombo_->addItem("2. Product Sales & Popularity Analytics", 1);
    reportCombo_->addItem("3. Revenue, Tax & Profit Analysis", 2);
    reportCombo_->addItem("4. Inventory Consumption & Restock Report", 3);
    reportCombo_->addItem("5. Barista Performance & Shifts Report", 4);

    // Date Range selector
    auto* dateLbl = new QLabel("Date Range:");
    dateLbl->setObjectName("rowName");
    dateFilterCombo_ = new QComboBox;
    dateFilterCombo_->setObjectName("smallCombo");
    dateFilterCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    dateFilterCombo_->addItems({"All Time", "Today", "Last 7 Days", "This Month", "This Year", "Custom Range"});

    // Custom Date Range Pickers (hidden unless Custom Range is chosen)
    customDatePanel_ = new QWidget;
    auto* cLay = new QHBoxLayout(customDatePanel_);
    cLay->setContentsMargins(0, 0, 0, 0);
    cLay->setSpacing(6);
    cLay->addWidget(new QLabel("From:"));
    fromDateEdit_ = new QDateEdit(QDate::currentDate().addDays(-7));
    fromDateEdit_->setCalendarPopup(true);
    fromDateEdit_->setDisplayFormat("yyyy-MM-dd");
    fromDateEdit_->setObjectName("smallCombo");
    cLay->addWidget(fromDateEdit_);
    cLay->addWidget(new QLabel("To:"));
    toDateEdit_ = new QDateEdit(QDate::currentDate());
    toDateEdit_->setCalendarPopup(true);
    toDateEdit_->setDisplayFormat("yyyy-MM-dd");
    toDateEdit_->setObjectName("smallCombo");
    cLay->addWidget(toDateEdit_);
    customDatePanel_->setVisible(false);

    topRow->addWidget(repLbl);
    topRow->addWidget(reportCombo_);
    topRow->addSpacing(8);
    topRow->addWidget(dateLbl);
    topRow->addWidget(dateFilterCombo_);
    topRow->addWidget(customDatePanel_);
    topRow->addStretch(1);

    auto* bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(10);

    // Product Sorting Combo (visible for Product Sales)
    sortPanel_ = new QWidget;
    auto* sLay = new QHBoxLayout(sortPanel_);
    sLay->setContentsMargins(0, 0, 0, 0);
    sLay->setSpacing(6);
    sLay->addWidget(new QLabel("Sort By:"));
    sortCombo_ = new QComboBox;
    sortCombo_->setObjectName("smallCombo");
    sortCombo_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    sortCombo_->addItems({"Quantity Sold (Desc)", "Revenue (Desc)"});
    sLay->addWidget(sortCombo_);
    sortPanel_->setVisible(false);

    // Export Action Buttons
    btnCsv_ = new QPushButton(QString::fromUtf8("Export CSV \xE2\x86\x93"));
    btnCsv_->setObjectName("pillBtn");
    btnCsv_->setCursor(Qt::PointingHandCursor);

    btnPdf_ = new QPushButton(QString::fromUtf8("Save PDF \xE2\x86\x93"));
    btnPdf_->setObjectName("pillBtn");
    btnPdf_->setCursor(Qt::PointingHandCursor);

    btnPrint_ = new QPushButton(QString::fromUtf8("Print \xE2\x8E\xA8"));
    btnPrint_->setObjectName("pillBtn");
    btnPrint_->setCursor(Qt::PointingHandCursor);

    bottomRow->addWidget(sortPanel_);
    bottomRow->addStretch(1);
    bottomRow->addWidget(btnCsv_);
    bottomRow->addWidget(btnPdf_);
    bottomRow->addWidget(btnPrint_);

    ctrlLay->addLayout(topRow);
    ctrlLay->addLayout(bottomRow);
    root->addWidget(controlCard);

    // ================= 2. 4 KPI Cards =================
    auto* kpiRow = new QHBoxLayout;
    kpiRow->setSpacing(12);
    kpiRow->addWidget(createKpiCard("TOTAL REVENUE", kpi1Title_, kpi1Value_, kpi1Sub_), 1);
    kpiRow->addWidget(createKpiCard("TOTAL ORDERS", kpi2Title_, kpi2Value_, kpi2Sub_), 1);
    kpiRow->addWidget(createKpiCard("ESTIMATED GROSS PROFIT", kpi3Title_, kpi3Value_, kpi3Sub_), 1);
    kpiRow->addWidget(createKpiCard("PAYMENT BREAKDOWN", kpi4Title_, kpi4Value_, kpi4Sub_), 1);
    root->addLayout(kpiRow);

    // ================= 3. Table Header & View =================
    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tblLay = new QVBoxLayout(tableCard);
    tblLay->setContentsMargins(14, 12, 14, 12);
    tblLay->setSpacing(8);

    auto* tblHead = new QHBoxLayout;
    tableTitle_ = new QLabel("Sales Summary & Orders Report");
    tableTitle_->setObjectName("cardHeading");
    tableSubtitle_ = new QLabel("All Time");
    tableSubtitle_->setObjectName("rowSub");
    tblHead->addWidget(tableTitle_);
    tblHead->addSpacing(10);
    tblHead->addWidget(tableSubtitle_);
    tblHead->addStretch(1);
    tblLay->addLayout(tblHead);

    table_ = makeTable({}, this);
    table_->setAlternatingRowColors(true);
    table_->setWordWrap(false);
    table_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    table_->horizontalHeader()->setMinimumSectionSize(90);
    table_->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    tblLay->addWidget(table_, 2);

    // Secondary Restocking History panel (visible only on Report 4)
    restockPanel_ = new QWidget;
    auto* restockLay = new QVBoxLayout(restockPanel_);
    restockLay->setContentsMargins(0, 8, 0, 0);
    restockLay->setSpacing(6);

    auto* restockHeading = new QLabel("Restocking History (Selected Period)");
    restockHeading->setObjectName("cardHeading");
    restockLay->addWidget(restockHeading);

    restockTable_ = makeTable({"Ingredient", "Amount Added", "Unit", "Restock Date & Time"}, this);
    restockTable_->setAlternatingRowColors(true);
    restockTable_->setWordWrap(false);
    restockTable_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    restockTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    restockTable_->horizontalHeader()->setMinimumSectionSize(100);
    restockTable_->setMaximumHeight(200);
    restockLay->addWidget(restockTable_);
    restockPanel_->setVisible(false);

    tblLay->addWidget(restockPanel_, 1);
    root->addWidget(tableCard, 1);

    // Connections
    connect(reportCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ReportsTab::onReportTypeChanged);
    connect(dateFilterCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ReportsTab::onDateFilterChanged);
    connect(fromDateEdit_, &QDateEdit::dateChanged, this, &ReportsTab::onCustomDateChanged);
    connect(toDateEdit_,   &QDateEdit::dateChanged, this, &ReportsTab::onCustomDateChanged);
    connect(sortCombo_,   QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { refresh(); });

    connect(btnCsv_,   &QPushButton::clicked, this, &ReportsTab::onExportCsvClicked);
    connect(btnPdf_,   &QPushButton::clicked, this, &ReportsTab::onExportPdfClicked);
    connect(btnPrint_, &QPushButton::clicked, this, &ReportsTab::onPrintClicked);

    refresh();
}

void ReportsTab::adjustTableColumns(QTableWidget* tbl) {
    if (!tbl || tbl->columnCount() == 0) return;

    tbl->horizontalHeader()->setStretchLastSection(false);
    tbl->resizeColumnsToContents();

    const int cols = tbl->columnCount();
    int totalWidth = 0;
    for (int c = 0; c < cols; ++c) {
        int w = tbl->columnWidth(c) + 26;
        if (w < 105) w = 105;
        tbl->setColumnWidth(c, w);
        totalWidth += w;
    }

    const int avail = tbl->viewport()->width();
    if (avail > totalWidth && cols > 0) {
        tbl->horizontalHeader()->setStretchLastSection(true);
    }
}

int ReportsTab::selectedReportIndex() const {
    return reportCombo_->currentIndex();
}

void ReportsTab::setSelectedReportIndex(int idx) {
    if (idx >= 0 && idx < reportCombo_->count()) {
        reportCombo_->setCurrentIndex(idx);
    }
}

void ReportsTab::setDateRange(cn::DateRangeType rangeType, const QDate& from, const QDate& to) {
    switch (rangeType) {
    case cn::DateRangeType::AllTime:   dateFilterCombo_->setCurrentIndex(0); break;
    case cn::DateRangeType::Today:     dateFilterCombo_->setCurrentIndex(1); break;
    case cn::DateRangeType::Last7Days: dateFilterCombo_->setCurrentIndex(2); break;
    case cn::DateRangeType::ThisMonth: dateFilterCombo_->setCurrentIndex(3); break;
    case cn::DateRangeType::ThisYear:  dateFilterCombo_->setCurrentIndex(4); break;
    case cn::DateRangeType::Custom:
        dateFilterCombo_->setCurrentIndex(5);
        if (from.isValid()) fromDateEdit_->setDate(from);
        if (to.isValid())   toDateEdit_->setDate(to);
        break;
    }
}

void ReportsTab::onReportTypeChanged(int index) {
    sortPanel_->setVisible(index == 1);
    restockPanel_->setVisible(index == 3);
    refresh();
}

void ReportsTab::onDateFilterChanged(int index) {
    customDatePanel_->setVisible(index == 5);
    refresh();
}

void ReportsTab::onCustomDateChanged() {
    if (dateFilterCombo_->currentIndex() == 5) {
        if (fromDateEdit_->date() > toDateEdit_->date()) {
            QMessageBox::warning(this, "Invalid Date Range",
                                 "Start date cannot be later than end date.");
            return;
        }
        refresh();
    }
}

cn::DateFilter ReportsTab::currentFilter() const {
    const int idx = dateFilterCombo_->currentIndex();
    if (idx == 0) return cn::DateFilter::makeAllTime();
    if (idx == 1) return cn::DateFilter::makeToday();
    if (idx == 2) return cn::DateFilter::makeLast7Days();
    if (idx == 3) return cn::DateFilter::makeThisMonth();
    if (idx == 4) return cn::DateFilter::makeThisYear();

    const QDateTime startDt(fromDateEdit_->date(), QTime(0, 0, 0));
    const QDateTime endDt(toDateEdit_->date(), QTime(23, 59, 59));
    return cn::DateFilter::makeCustom(startDt.toSecsSinceEpoch(), endDt.toSecsSinceEpoch());
}

void ReportsTab::refresh() {
    const cn::DateFilter filter = currentFilter();
    tableSubtitle_->setText(QString::fromStdString([&]() -> std::string {
        if (filter.type == cn::DateRangeType::AllTime)   return "All Time";
        if (filter.type == cn::DateRangeType::Today)     return "Today";
        if (filter.type == cn::DateRangeType::Last7Days) return "Last 7 Days";
        if (filter.type == cn::DateRangeType::ThisMonth) return "This Month";
        if (filter.type == cn::DateRangeType::ThisYear)  return "This Year";
        return fromDateEdit_->date().toString("yyyy-MM-dd").toStdString() + " to " +
               toDateEdit_->date().toString("yyyy-MM-dd").toStdString();
    }()));

    const int idx = reportCombo_->currentIndex();
    restockPanel_->setVisible(idx == 3);
    sortPanel_->setVisible(idx == 1);

    switch (idx) {
    case 0:
        tableTitle_->setText("Sales Summary & Orders Report");
        updateSalesSummaryReport(filter);
        break;
    case 1:
        tableTitle_->setText("Product Sales & Popularity Analytics");
        updateProductSalesReport(filter);
        break;
    case 2:
        tableTitle_->setText("Revenue, Tax & Profit Analysis");
        updateRevenueProfitReport(filter);
        break;
    case 3:
        tableTitle_->setText("Inventory Consumption & Restock Report");
        updateInventoryUsageReport(filter);
        break;
    case 4:
        tableTitle_->setText("Barista Performance & Shifts Report");
        updateBaristaPerformanceReport(filter);
        break;
    default:
        break;
    }
}

// ================= 1. Sales Summary Report =================
void ReportsTab::updateSalesSummaryReport(const cn::DateFilter& filter) {
    const cn::SalesSummary s = cn::Analytics::computeSalesSummary(orders_, menu_, inventory_, filter);

    kpi1Title_->setText("COLLECTED REVENUE");
    kpi1Value_->setText(formatRs(s.totalPaidRevenue));
    kpi1Sub_->setText(QString("Net Sales: %1 | Tax: %2")
                          .arg(formatRs(s.totalPaidSubtotal), formatRs(s.totalPaidTax)));

    kpi2Title_->setText("TOTAL ORDERS");
    kpi2Value_->setText(QString::number(s.totalOrders));
    kpi2Sub_->setText(QString("Served: %1 | Active: %2 | Cancelled: %3")
                          .arg(s.completedOrders).arg(s.inProgressOrders).arg(s.cancelledOrders));

    kpi3Title_->setText("ESTIMATED GROSS PROFIT");
    if (s.hasAnyCostData) {
        kpi3Value_->setText(formatRs(s.estimatedGrossProfit));
        const double margin = (s.totalPaidSubtotal > 0.0) ? (s.estimatedGrossProfit / s.totalPaidSubtotal * 100.0) : 0.0;
        kpi3Sub_->setText(QString("Margin: %1% (%2)")
                              .arg(QString::number(margin, 'f', 1))
                              .arg(s.hasFullCostData ? "Full Data" : "Partial Data"));
    } else {
        kpi3Value_->setText("N/A");
        kpi3Sub_->setText("Cost data unavailable");
    }

    kpi4Title_->setText("PAYMENT BREAKDOWN");
    kpi4Value_->setText(QString("Cash: %1 | Card: %2").arg(s.cashOrdersCount).arg(s.cardOrdersCount));
    kpi4Sub_->setText(QString("Cash: %1 | Card: %2")
                          .arg(formatRs(s.cashPaidAmount), formatRs(s.cardPaidAmount)));

    const QStringList headers = {"Sales & Order Metric", "Quantity / Count", "Amount (Rs)", "Notes / Status"};
    table_->clear();
    table_->setColumnCount(headers.size());
    table_->setHorizontalHeaderLabels(headers);
    table_->setRowCount(0);

    auto addRow = [&](const QString& metric, const QString& count, const QString& amount, const QString& notes) {
        const int row = table_->rowCount();
        table_->insertRow(row);
        setCell(table_, row, 0, metric)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setCell(table_, row, 1, count);
        setCell(table_, row, 2, amount)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        setCell(table_, row, 3, notes)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    };

    addRow("Completed Orders (Served)", QString::number(s.completedOrders), "-", "Successfully served");
    addRow("In-Progress Orders (Pending/Preparing/Ready)", QString::number(s.inProgressOrders), "-", "Active order queue");
    addRow("Cancelled Orders", QString::number(s.cancelledOrders), "-", "Stock restored, excluded from revenue");
    addRow("Total Orders Placed", QString::number(s.totalOrders), formatRs(s.totalPaidRevenue), "All placed orders in period");
    addRow("Paid Orders (Collected)", QString::number(s.paidOrdersCount), formatRs(s.totalPaidRevenue), "Paid via Cash or Card");
    addRow("Unpaid Non-Cancelled Orders", QString::number(s.unpaidOrdersCount), formatRs(s.totalUnpaidAmount), "Pending payment collection");
    addRow("Cash Payments Collected", QString::number(s.cashOrdersCount), formatRs(s.cashPaidAmount), "Cash transactions");
    addRow("Card Payments Collected", QString::number(s.cardOrdersCount), formatRs(s.cardPaidAmount), "Card transactions");
    addRow("Net Sales (Subtotal excl. Tax)", "-", formatRs(s.totalPaidSubtotal), "Pre-tax paid item sales");
    addRow("Tax Collected", "-", formatRs(s.totalPaidTax), "Configured sales tax");
    addRow("Cost of Goods Sold (COGS)", "-", s.hasAnyCostData ? formatRs(s.totalCostOfGoodsSold) : "Unavailable",
           s.hasFullCostData ? "Full recipe costs" : (s.hasAnyCostData ? "Partial cost data" : "Cost data unavailable"));
    addRow("Estimated Gross Profit", "-", s.hasAnyCostData ? formatRs(s.estimatedGrossProfit) : "Unavailable",
           s.hasAnyCostData ? "Net Sales minus COGS" : "No cost data recorded");

    adjustTableColumns(table_);
}

// ================= 2. Product Analytics =================
void ReportsTab::updateProductSalesReport(const cn::DateFilter& filter) {
    cn::ProductSaleList prodList;
    cn::Analytics::computeProductSales(orders_, menu_, inventory_, filter, prodList);

    if (sortCombo_->currentIndex() == 1) {
        prodList.sortByRevenueDesc();
    } else {
        prodList.sortByQuantityDesc();
    }

    int totalSold = 0;
    double totalRev = 0.0;
    double totalCostAll = 0.0;
    bool anyCostKnown = false;
    QString topItem = "-";
    int topQty = -1;
    QString leastItem = "-";
    int leastQty = 9999999;

    prodList.traverse([&](const cn::ProductSaleNode& p) {
        totalSold += p.quantitySold;
        totalRev += p.totalRevenue;
        if (p.hasCostData) {
            totalCostAll += p.totalCost;
            anyCostKnown = true;
        }
        if (p.quantitySold > topQty) {
            topQty = p.quantitySold;
            topItem = toQ(p.name);
        }
        if (p.quantitySold < leastQty) {
            leastQty = p.quantitySold;
            leastItem = toQ(p.name);
        }
    });

    kpi1Title_->setText("TOTAL REVENUE");
    kpi1Value_->setText(formatRs(totalRev));
    kpi1Sub_->setText(QString("Total Units Sold: %1").arg(totalSold));

    kpi2Title_->setText("BEST SELLER");
    kpi2Value_->setText(topItem);
    kpi2Sub_->setText(QString("%1 sold").arg(topQty >= 0 ? topQty : 0));

    kpi3Title_->setText("LEAST SELLER");
    kpi3Value_->setText(leastItem);
    kpi3Sub_->setText(QString("%1 sold").arg(leastQty < 999999 ? leastQty : 0));

    kpi4Title_->setText("MENU ITEMS ANALYZED");
    kpi4Value_->setText(QString::number(prodList.count()));
    kpi4Sub_->setText(QString("Catalog Items Tracked"));

    const QStringList headers = {
        "Menu Item", "Category", "Qty Sold", "Revenue (Rs)",
        "Unit Recipe Cost", "Total Cost (Rs)", "Gross Profit (Rs)", "Profit Status"
    };
    table_->clear();
    table_->setColumnCount(headers.size());
    table_->setHorizontalHeaderLabels(headers);
    table_->setRowCount(0);

    prodList.traverse([&](const cn::ProductSaleNode& p) {
        const int row = table_->rowCount();
        table_->insertRow(row);
        setCell(table_, row, 0, toQ(p.name))->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setCell(table_, row, 1, toQ(p.category));
        setCell(table_, row, 2, QString::number(p.quantitySold));
        setCell(table_, row, 3, formatRs(p.totalRevenue))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (p.hasCostData) {
            setCell(table_, row, 4, formatRs(p.unitRecipeCost))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            setCell(table_, row, 5, formatRs(p.totalCost))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            setCell(table_, row, 6, formatRs(p.grossProfit))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            setCell(table_, row, 7, "Available");
        } else {
            setCell(table_, row, 4, "N/A");
            setCell(table_, row, 5, "N/A");
            setCell(table_, row, 6, "N/A");
            setCell(table_, row, 7, "Cost data unavailable / Partial");
        }
    });

    if (prodList.count() > 0) {
        const int totRow = table_->rowCount();
        table_->insertRow(totRow);
        auto makeBold = [](QTableWidgetItem* it) {
            QFont f = it->font();
            f.setBold(true);
            it->setFont(f);
            it->setBackground(QColor("#f6ead9"));
            return it;
        };
        makeBold(setCell(table_, totRow, 0, "TOTAL"))->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        makeBold(setCell(table_, totRow, 1, "-"));
        makeBold(setCell(table_, totRow, 2, QString::number(totalSold)));
        makeBold(setCell(table_, totRow, 3, formatRs(totalRev)))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        makeBold(setCell(table_, totRow, 4, "-"));
        makeBold(setCell(table_, totRow, 5, anyCostKnown ? formatRs(totalCostAll) : "N/A"));
        makeBold(setCell(table_, totRow, 6, anyCostKnown ? formatRs(totalRev - totalCostAll) : "N/A"));
        makeBold(setCell(table_, totRow, 7, anyCostKnown ? "Summary" : "Cost data unavailable"));
    }

    adjustTableColumns(table_);
}

// ================= 3. Revenue & Profit Report =================
void ReportsTab::updateRevenueProfitReport(const cn::DateFilter& filter) {
    const cn::SalesSummary s = cn::Analytics::computeSalesSummary(orders_, menu_, inventory_, filter);
    cn::CategorySaleList catList;
    cn::Analytics::computeCategorySales(orders_, menu_, filter, catList);

    kpi1Title_->setText("TOTAL REVENUE");
    kpi1Value_->setText(formatRs(s.totalPaidRevenue));
    kpi1Sub_->setText(QString("Net Sales: %1").arg(formatRs(s.totalPaidSubtotal)));

    kpi2Title_->setText("TAX COLLECTED");
    kpi2Value_->setText(formatRs(s.totalPaidTax));
    kpi2Sub_->setText("Tax Collected Separately");

    kpi3Title_->setText("INGREDIENT COST (COGS)");
    if (s.hasAnyCostData) {
        kpi3Value_->setText(formatRs(s.totalCostOfGoodsSold));
        kpi3Sub_->setText(s.hasFullCostData ? "100% Recipe Data" : "Partial Recipe Costs");
    } else {
        kpi3Value_->setText("N/A");
        kpi3Sub_->setText("Cost data unavailable");
    }

    kpi4Title_->setText("GROSS PROFIT");
    if (s.hasAnyCostData) {
        kpi4Value_->setText(formatRs(s.estimatedGrossProfit));
        const double margin = (s.totalPaidSubtotal > 0.0) ? (s.estimatedGrossProfit / s.totalPaidSubtotal * 100.0) : 0.0;
        kpi4Sub_->setText(QString("Gross Margin: %1%").arg(QString::number(margin, 'f', 1)));
    } else {
        kpi4Value_->setText("N/A");
        kpi4Sub_->setText("Cost data unavailable");
    }

    const QStringList headers = {"Category / Revenue Stream", "Orders / Units", "Amount (Rs)", "Share of Sales", "Notes / Cost Status"};
    table_->clear();
    table_->setColumnCount(headers.size());
    table_->setHorizontalHeaderLabels(headers);
    table_->setRowCount(0);

    catList.traverse([&](const cn::CategorySaleNode& c) {
        const int row = table_->rowCount();
        table_->insertRow(row);
        const double pct = (s.totalPaidSubtotal > 0.0) ? (c.totalRevenue / s.totalPaidSubtotal * 100.0) : 0.0;
        setCell(table_, row, 0, toQ(c.name))->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setCell(table_, row, 1, QString("%1 units").arg(c.itemsSold));
        setCell(table_, row, 2, formatRs(c.totalRevenue))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        setCell(table_, row, 3, QString("%1%").arg(QString::number(pct, 'f', 1)));
        setCell(table_, row, 4, s.hasAnyCostData ? "Available" : "Cost data unavailable / Partial");
    });

    // Payment method & tax summary rows for full billing consistency
    auto addSummaryRow = [&](const QString& label, const QString& countText, double amt, const QString& share, const QString& note) {
        const int row = table_->rowCount();
        table_->insertRow(row);
        setCell(table_, row, 0, label)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setCell(table_, row, 1, countText);
        setCell(table_, row, 2, formatRs(amt))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        setCell(table_, row, 3, share);
        setCell(table_, row, 4, note);
    };

    const double cashPct = (s.totalPaidRevenue > 0.0) ? (s.cashPaidAmount / s.totalPaidRevenue * 100.0) : 0.0;
    const double cardPct = (s.totalPaidRevenue > 0.0) ? (s.cardPaidAmount / s.totalPaidRevenue * 100.0) : 0.0;
    addSummaryRow("Payment Breakdown — Cash", QString("%1 orders").arg(s.cashOrdersCount), s.cashPaidAmount,
                  QString("%1%").arg(QString::number(cashPct, 'f', 1)), "Cash collected (incl. tax)");
    addSummaryRow("Payment Breakdown — Card", QString("%1 orders").arg(s.cardOrdersCount), s.cardPaidAmount,
                  QString("%1%").arg(QString::number(cardPct, 'f', 1)), "Card collected (incl. tax)");
    addSummaryRow("Tax Collected", "-", s.totalPaidTax, "-", "Separated from Net Sales");
    addSummaryRow("Total Collected Revenue (Gross)", QString("%1 paid").arg(s.paidOrdersCount), s.totalPaidRevenue,
                  "100.0%", "Net Sales + Tax Collected");

    adjustTableColumns(table_);
}

// ================= 4. Inventory Consumption Report =================
void ReportsTab::updateInventoryUsageReport(const cn::DateFilter& filter) {
    cn::IngredientUsageList usageList;
    cn::Analytics::computeIngredientUsage(orders_, inventory_, menu_, filter, usageList);

    int totalIng = usageList.count();
    int lowStock = 0;
    int outOfStock = 0;
    int adequateStock = 0;

    usageList.traverse([&](const cn::IngredientUsageNode& u) {
        if (u.currentStock <= 0.0) ++outOfStock;
        else if (u.currentStock <= u.minStock) ++lowStock;
        else ++adequateStock;
    });

    int restockInPeriod = 0;
    restockTable_->setRowCount(0);
    inventory_.restockLogs().traverse([&](const cn::RestockNode& r) {
        if (r.timestamp > 0 && !filter.matches(r.timestamp)) return;
        if (r.timestamp == 0 && filter.type != cn::DateRangeType::AllTime) return;

        ++restockInPeriod;
        const int row = restockTable_->rowCount();
        restockTable_->insertRow(row);
        const cn::IngredientNode* ing = inventory_.search(r.ingredient);
        const QString unit = ing ? toQ(ing->unit) : "-";
        const QString dtStr = (r.timestamp > 0)
            ? QDateTime::fromSecsSinceEpoch(r.timestamp).toString("yyyy-MM-dd HH:mm:ss")
            : "Historical";
        setCell(restockTable_, row, 0, toQ(r.ingredient))->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setCell(restockTable_, row, 1, QString::number(r.amountAdded, 'f', 1));
        setCell(restockTable_, row, 2, unit);
        setCell(restockTable_, row, 3, dtStr);
    });
    adjustTableColumns(restockTable_);

    kpi1Title_->setText("TRACKED RAW INGREDIENTS");
    kpi1Value_->setText(QString::number(totalIng));
    kpi1Sub_->setText("Active Inventory Items");

    kpi2Title_->setText("ADEQUATE STOCK LEVELS");
    kpi2Value_->setText(QString::number(adequateStock));
    kpi2Sub_->setText(adequateStock == totalIng ? "All Stocked Normally" : "Above Minimum Stock");

    kpi3Title_->setText("LOW / OUT OF STOCK");
    kpi3Value_->setText(QString::number(lowStock + outOfStock));
    kpi3Sub_->setText(QString("Low: %1 | Out: %2").arg(lowStock).arg(outOfStock));

    kpi4Title_->setText("TOTAL RESTOCKING EVENTS");
    kpi4Value_->setText(QString::number(restockInPeriod));
    kpi4Sub_->setText("Restocks in Selected Period");

    const QStringList headers = {
        "Ingredient", "Unit", "Current Stock", "Min Threshold",
        "Stock Status", "Consumed In Period", "Unit Cost (Rs)", "Usage Cost (Rs)"
    };
    table_->clear();
    table_->setColumnCount(headers.size());
    table_->setHorizontalHeaderLabels(headers);
    table_->setRowCount(0);

    usageList.traverse([&](const cn::IngredientUsageNode& u) {
        const int row = table_->rowCount();
        table_->insertRow(row);

        QString status = "Normal";
        if (u.currentStock <= 0.0) status = "Out of Stock";
        else if (u.currentStock <= u.minStock) status = "Low Stock";

        setCell(table_, row, 0, toQ(u.name))->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setCell(table_, row, 1, toQ(u.unit));
        setCell(table_, row, 2, QString::number(u.currentStock, 'f', 1));
        setCell(table_, row, 3, QString::number(u.minStock, 'f', 1));

        auto* stItem = setCell(table_, row, 4, status);
        if (status == "Out of Stock") stItem->setForeground(QColor("#c0392b"));
        else if (status == "Low Stock") stItem->setForeground(QColor("#d35400"));
        else stItem->setForeground(QColor("#27ae60"));

        setCell(table_, row, 5, QString::number(u.totalConsumed, 'f', 1));
        if (u.costPerUnit > 0.0) {
            setCell(table_, row, 6, formatRs(u.costPerUnit))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            setCell(table_, row, 7, formatRs(u.totalUsageCost))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        } else {
            setCell(table_, row, 6, "N/A");
            setCell(table_, row, 7, "Cost data unavailable");
        }
    });

    adjustTableColumns(table_);
}

// ================= 5. Barista Performance Report =================
void ReportsTab::updateBaristaPerformanceReport(const cn::DateFilter& filter) {
    cn::BaristaPerformanceList baristaList;
    cn::Analytics::computeBaristaPerformance(orders_, baristas_, filter, baristaList);

    int totalB = baristaList.count();
    int onDuty = 0;
    int totalServed = 0;
    double topSales = -1.0;
    QString topBarista = "-";

    baristaList.traverse([&](const cn::BaristaPerformanceNode& b) {
        if (b.isOnDuty) ++onDuty;
        totalServed += b.servedOrders;
        if (b.totalSales > topSales) {
            topSales = b.totalSales;
            topBarista = toQ(b.name);
        }
    });

    kpi1Title_->setText("REGISTERED BARISTAS");
    kpi1Value_->setText(QString::number(totalB));
    kpi1Sub_->setText("Active Staff Roster");

    kpi2Title_->setText("CURRENTLY ON DUTY");
    kpi2Value_->setText(QString::number(onDuty));
    kpi2Sub_->setText("On Shift Rotation");

    kpi3Title_->setText("ORDERS SERVED");
    kpi3Value_->setText(QString::number(totalServed));
    kpi3Sub_->setText("Completed in Period");

    kpi4Title_->setText("TOP BARISTA");
    kpi4Value_->setText(topBarista);
    kpi4Sub_->setText(QString("%1 sales").arg(formatRs(topSales > 0 ? topSales : 0.0)));

    const QStringList headers = {
        "Barista Name", "Shift Start", "Shift End", "Duty Status",
        "Total Orders", "Served Orders", "Cancelled Orders", "Total Sales (Rs)"
    };
    table_->clear();
    table_->setColumnCount(headers.size());
    table_->setHorizontalHeaderLabels(headers);
    table_->setRowCount(0);

    baristaList.traverse([&](const cn::BaristaPerformanceNode& b) {
        const int row = table_->rowCount();
        table_->insertRow(row);
        setCell(table_, row, 0, toQ(b.name))->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        setCell(table_, row, 1, toQ(b.shiftStart));
        setCell(table_, row, 2, toQ(b.shiftEnd));
        auto* dutyItem = setCell(table_, row, 3, b.isOnDuty ? "On Duty" : "Off Duty");
        if (b.isOnDuty) dutyItem->setForeground(QColor("#27ae60"));
        setCell(table_, row, 4, QString::number(b.totalOrders));
        setCell(table_, row, 5, QString::number(b.servedOrders));
        setCell(table_, row, 6, QString::number(b.cancelledOrders));
        setCell(table_, row, 7, formatRs(b.totalSales))->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    });

    adjustTableColumns(table_);
}

// ================= Export & Print Implementations =================
QString ReportsTab::generateReportHtml() const {
    const QString repTitle = tableTitle_->text();
    const QString dateRange = tableSubtitle_->text();
    const QString genTime = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");

    QString kpisHtml;
    kpisHtml += QString(R"(
        <div style='display:flex; margin: 12px 0;'>
            <table width='100%' cellspacing='6' cellpadding='8' style='font-size:12px;'>
                <tr>
                    <td width='25%' style='background:#f6ead9; border:1px solid #dcc7a8; border-radius:8px;'>
                        <div style='color:#7a4f37; font-size:10px; font-weight:bold;'>%1</div>
                        <div style='font-size:16px; font-weight:bold; color:#2d1f17; margin:3px 0;'>%2</div>
                        <div style='color:#8a7667; font-size:10px;'>%3</div>
                    </td>
                    <td width='25%' style='background:#f6ead9; border:1px solid #dcc7a8; border-radius:8px;'>
                        <div style='color:#7a4f37; font-size:10px; font-weight:bold;'>%4</div>
                        <div style='font-size:16px; font-weight:bold; color:#2d1f17; margin:3px 0;'>%5</div>
                        <div style='color:#8a7667; font-size:10px;'>%6</div>
                    </td>
                    <td width='25%' style='background:#f6ead9; border:1px solid #dcc7a8; border-radius:8px;'>
                        <div style='color:#7a4f37; font-size:10px; font-weight:bold;'>%7</div>
                        <div style='font-size:16px; font-weight:bold; color:#2d1f17; margin:3px 0;'>%8</div>
                        <div style='color:#8a7667; font-size:10px;'>%9</div>
                    </td>
                    <td width='25%' style='background:#f6ead9; border:1px solid #dcc7a8; border-radius:8px;'>
                        <div style='color:#7a4f37; font-size:10px; font-weight:bold;'>%10</div>
                        <div style='font-size:16px; font-weight:bold; color:#2d1f17; margin:3px 0;'>%11</div>
                        <div style='color:#8a7667; font-size:10px;'>%12</div>
                    </td>
                </tr>
            </table>
        </div>
    )")
    .arg(kpi1Title_->text().toHtmlEscaped()).arg(kpi1Value_->text().toHtmlEscaped()).arg(kpi1Sub_->text().toHtmlEscaped())
    .arg(kpi2Title_->text().toHtmlEscaped()).arg(kpi2Value_->text().toHtmlEscaped()).arg(kpi2Sub_->text().toHtmlEscaped())
    .arg(kpi3Title_->text().toHtmlEscaped()).arg(kpi3Value_->text().toHtmlEscaped()).arg(kpi3Sub_->text().toHtmlEscaped())
    .arg(kpi4Title_->text().toHtmlEscaped()).arg(kpi4Value_->text().toHtmlEscaped()).arg(kpi4Sub_->text().toHtmlEscaped());

    auto buildTableHtml = [](const QTableWidget* tbl) -> QString {
        QString html;
        const int cols = tbl->columnCount();
        const int rows = tbl->rowCount();

        html += "<tr style='background:#2d1f17; color:#f5d9b5;'>";
        for (int c = 0; c < cols; ++c) {
            auto* hItem = tbl->horizontalHeaderItem(c);
            html += QString("<th style='padding:6px; font-size:11px; text-align:left;'>%1</th>")
                        .arg(hItem ? hItem->text().toHtmlEscaped() : "");
        }
        html += "</tr>";

        for (int r = 0; r < rows; ++r) {
            const QString bg = (r % 2 == 0) ? "#ffffff" : "#fdf9f5";
            html += QString("<tr style='background:%1;'>").arg(bg);
            for (int c = 0; c < cols; ++c) {
                auto* item = tbl->item(r, c);
                const QString txt = item ? item->text().toHtmlEscaped() : "";
                html += QString("<td style='padding:6px; border-bottom:1px solid #e8ddd1; font-size:11px;'>%1</td>").arg(txt);
            }
            html += "</tr>";
        }
        return html;
    };

    QString tableRowsHtml = buildTableHtml(table_);
    QString extraSectionHtml;
    if (reportCombo_->currentIndex() == 3 && restockTable_->rowCount() > 0) {
        extraSectionHtml = QString(R"(
            <h3 style='margin-top:16px; color:#5b3a29; font-size:13px;'>Restocking History</h3>
            <table width='100%' cellspacing='0' cellpadding='0' style='margin-top:6px; border-collapse:collapse;'>
                %1
            </table>
        )").arg(buildTableHtml(restockTable_));
    }

    return QString(R"(
        <html>
        <body style='font-family: "Segoe UI", Arial, sans-serif; color:#2d1f17; margin:20px;'>
            <div style='background:#f6ead9; border:1px solid #dcc7a8; border-radius:8px; padding:12px 18px; text-align:center;'>
                <div style='font-family: Georgia, serif; font-size:22px; font-weight:bold; color:#5b3a29;'>Cafe Noir</div>
                <div style='font-size:11px; color:#7a4f37; margin-top:2px;'>Coffee Shop Management System &bull; Official Business Report</div>
            </div>

            <table width='100%' style='margin-top:12px; font-size:11px;'>
                <tr>
                    <td><b>Report:</b> %1</td>
                    <td style='text-align:right;'><b>Date Range:</b> %2</td>
                </tr>
                <tr>
                    <td><b>Generated:</b> %3</td>
                    <td style='text-align:right;'><b>Status:</b> Official / Verified</td>
                </tr>
            </table>

            %4

            <table width='100%' cellspacing='0' cellpadding='0' style='margin-top:12px; border-collapse:collapse;'>
                %5
            </table>

            %6

            <div style='margin-top:20px; font-size:10px; color:#8a7667; text-align:center; border-top:1px solid #e8ddd1; padding-top:8px;'>
                Cafe Noir Management System &bull; Confidential &bull; All manual data structures preserved
            </div>
        </body>
        </html>
    )")
    .arg(repTitle.toHtmlEscaped())
    .arg(dateRange.toHtmlEscaped())
    .arg(genTime)
    .arg(kpisHtml)
    .arg(tableRowsHtml)
    .arg(extraSectionHtml);
}

bool ReportsTab::exportCsv(const QString& filePath) {
    if (dateFilterCombo_->currentIndex() == 5 && fromDateEdit_->date() > toDateEdit_->date()) {
        QMessageBox::warning(this, "Invalid Date Range",
                             "Start date cannot be later than end date.");
        return false;
    }
    if (table_->rowCount() == 0) {
        QMessageBox::warning(this, "Export Warning",
                             "No report data available to export.");
        return false;
    }
    if (filePath.isEmpty()) return false;
    QDir().mkpath(QFileInfo(filePath).absolutePath());

    const cn::DateFilter filter = currentFilter();
    std::string csvContent;

    switch (reportCombo_->currentIndex()) {
    case 0:
        csvContent = cn::Analytics::exportSalesSummaryCsv(
            cn::Analytics::computeSalesSummary(orders_, menu_, inventory_, filter), filter);
        break;
    case 1: {
        cn::ProductSaleList pList;
        cn::Analytics::computeProductSales(orders_, menu_, inventory_, filter, pList);
        if (sortCombo_->currentIndex() == 1) pList.sortByRevenueDesc();
        else pList.sortByQuantityDesc();
        csvContent = cn::Analytics::exportProductSalesCsv(pList, filter);
        break;
    }
    case 2: {
        cn::ProductSaleList pList;
        cn::Analytics::computeProductSales(orders_, menu_, inventory_, filter, pList);
        csvContent = cn::Analytics::exportRevenueProfitCsv(
            cn::Analytics::computeSalesSummary(orders_, menu_, inventory_, filter), pList, filter);
        break;
    }
    case 3: {
        cn::IngredientUsageList uList;
        cn::Analytics::computeIngredientUsage(orders_, inventory_, menu_, filter, uList);
        csvContent = cn::Analytics::exportInventoryUsageCsv(uList, filter);
        csvContent += "\n=== RESTOCKING HISTORY ===\n";
        csvContent += cn::Analytics::exportRestockLogCsv(inventory_.restockLogs(), filter);
        break;
    }
    case 4: {
        cn::BaristaPerformanceList bList;
        cn::Analytics::computeBaristaPerformance(orders_, baristas_, filter, bList);
        csvContent = cn::Analytics::exportBaristaPerformanceCsv(bList, filter);
        break;
    }
    default:
        break;
    }

    std::ofstream out(filePath.toStdString(), std::ios::out | std::ios::trunc | std::ios::binary);
    if (!out.is_open()) return false;
    out << csvContent;
    out.close();
    return true;
}

bool ReportsTab::exportPdf(const QString& filePath) {
    if (dateFilterCombo_->currentIndex() == 5 && fromDateEdit_->date() > toDateEdit_->date()) {
        QMessageBox::warning(this, "Invalid Date Range",
                             "Start date cannot be later than end date.");
        return false;
    }
    if (table_->rowCount() == 0) {
        QMessageBox::warning(this, "Export Warning",
                             "No report data available to export.");
        return false;
    }
    if (filePath.isEmpty()) return false;
    QDir().mkpath(QFileInfo(filePath).absolutePath());

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(filePath);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageMargins(QMarginsF(12, 12, 12, 12), QPageLayout::Millimeter);

    QTextDocument doc;
    doc.setHtml(generateReportHtml());
    doc.print(&printer);
    return true;
}

void ReportsTab::printReport() {
    if (dateFilterCombo_->currentIndex() == 5 && fromDateEdit_->date() > toDateEdit_->date()) {
        QMessageBox::warning(this, "Invalid Date Range",
                             "Start date cannot be later than end date.");
        return;
    }
    if (table_->rowCount() == 0) {
        QMessageBox::warning(this, "Print Warning",
                             "No report data available to print.");
        return;
    }
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dlg(&printer, this);
    if (dlg.exec() == QDialog::Accepted) {
        QTextDocument doc;
        doc.setHtml(generateReportHtml());
        doc.print(&printer);
    }
}

void ReportsTab::onExportCsvClicked() {
    if (dateFilterCombo_->currentIndex() == 5 && fromDateEdit_->date() > toDateEdit_->date()) {
        QMessageBox::warning(this, "Invalid Date Range",
                             "Start date cannot be later than end date.");
        return;
    }
    if (table_->rowCount() == 0) {
        QMessageBox::warning(this, "Export Warning",
                             "No report data available to export.");
        return;
    }
    paths::ensureDataDirectories();
    const QString defaultName = QDir(paths::exportsDir()).filePath(
        QString("CafeNoir_%1_%2.csv")
            .arg(reportCombo_->currentText().left(15).replace(' ', '_'))
            .arg(QDate::currentDate().toString("yyyyMMdd")));
    const QString path = QFileDialog::getSaveFileName(
        this, "Export Report to CSV", defaultName, "CSV Files (*.csv);;All Files (*)");
    if (path.isEmpty()) return;

    if (exportCsv(path)) {
        emit statusMessageRequested(QString("Exported CSV to %1.").arg(QFileInfo(path).fileName()), false);
        QMessageBox::information(this, "Cafe Noir - Export CSV", "Report exported successfully to CSV!");
    } else {
        emit statusMessageRequested("Failed to export CSV.", true);
        QMessageBox::warning(this, "Cafe Noir - Export CSV", "Failed to write CSV file.");
    }
}

void ReportsTab::onExportPdfClicked() {
    if (dateFilterCombo_->currentIndex() == 5 && fromDateEdit_->date() > toDateEdit_->date()) {
        QMessageBox::warning(this, "Invalid Date Range",
                             "Start date cannot be later than end date.");
        return;
    }
    if (table_->rowCount() == 0) {
        QMessageBox::warning(this, "Export Warning",
                             "No report data available to export.");
        return;
    }
    paths::ensureDataDirectories();
    const QString defaultName = QDir(paths::reportsDir()).filePath(
        QString("CafeNoir_%1_%2.pdf")
            .arg(reportCombo_->currentText().left(15).replace(' ', '_'))
            .arg(QDate::currentDate().toString("yyyyMMdd")));
    const QString path = QFileDialog::getSaveFileName(
        this, "Save Report as PDF", defaultName, "PDF Files (*.pdf);;All Files (*)");
    if (path.isEmpty()) return;

    if (exportPdf(path)) {
        emit statusMessageRequested(QString("Exported PDF to %1.").arg(QFileInfo(path).fileName()), false);
        QMessageBox::information(this, "Cafe Noir - Save PDF", "Report saved successfully as PDF!");
    } else {
        emit statusMessageRequested("Failed to save PDF.", true);
        QMessageBox::warning(this, "Cafe Noir - Save PDF", "Failed to write PDF file.");
    }
}

void ReportsTab::onPrintClicked() {
    printReport();
}

} // namespace gui
