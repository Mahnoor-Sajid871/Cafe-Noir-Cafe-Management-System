#pragma once
#include <QWidget>
#include <QDate>
#include "datastructures/Analytics.h"
#include "datastructures/BaristaList.h"
#include "datastructures/CategoryList.h"
#include "datastructures/InventoryList.h"
#include "datastructures/MenuList.h"
#include "datastructures/OrderList.h"

class QComboBox;
class QDateEdit;
class QFrame;
class QLabel;
class QPushButton;
class QTableWidget;

namespace gui {

class ReportsTab : public QWidget {
    Q_OBJECT
public:
    ReportsTab(const cn::OrderList& orders, const cn::MenuList& menu,
               const cn::BaristaList& baristas, const cn::InventoryList& inventory,
               const cn::CategoryList& categories, QWidget* parent = nullptr);

    void refresh();

    bool exportCsv(const QString& filePath);
    bool exportPdf(const QString& filePath);
    void printReport();

    // Accessors for GUI automated testing
    int selectedReportIndex() const;
    void setSelectedReportIndex(int idx);
    void setDateRange(cn::DateRangeType rangeType, const QDate& from = QDate(), const QDate& to = QDate());
    QTableWidget* tableWidget() const { return table_; }

signals:
    void statusMessageRequested(const QString& text, bool isError);

private slots:
    void onReportTypeChanged(int index);
    void onDateFilterChanged(int index);
    void onCustomDateChanged();
    void onExportCsvClicked();
    void onExportPdfClicked();
    void onPrintClicked();

private:
    const cn::OrderList&     orders_;
    const cn::MenuList&      menu_;
    const cn::BaristaList&   baristas_;
    const cn::InventoryList& inventory_;
    const cn::CategoryList&  categories_;

    // Controls
    QComboBox*    reportCombo_;
    QComboBox*    dateFilterCombo_;
    QDateEdit*    fromDateEdit_;
    QDateEdit*    toDateEdit_;
    QWidget*      customDatePanel_;
    QComboBox*    sortCombo_;
    QWidget*      sortPanel_;

    QPushButton*  btnCsv_;
    QPushButton*  btnPdf_;
    QPushButton*  btnPrint_;

    // 4 KPI Cards
    QLabel* kpi1Title_; QLabel* kpi1Value_; QLabel* kpi1Sub_;
    QLabel* kpi2Title_; QLabel* kpi2Value_; QLabel* kpi2Sub_;
    QLabel* kpi3Title_; QLabel* kpi3Value_; QLabel* kpi3Sub_;
    QLabel* kpi4Title_; QLabel* kpi4Value_; QLabel* kpi4Sub_;

    // Report Table & Details
    QTableWidget* table_;
    QLabel*       tableTitle_;
    QLabel*       tableSubtitle_;
    QWidget*      restockPanel_;
    QTableWidget* restockTable_;

    cn::DateFilter currentFilter() const;
    QString        generateReportHtml() const;
    void           adjustTableColumns(QTableWidget* tbl);

    void updateSalesSummaryReport(const cn::DateFilter& filter);
    void updateProductSalesReport(const cn::DateFilter& filter);
    void updateRevenueProfitReport(const cn::DateFilter& filter);
    void updateInventoryUsageReport(const cn::DateFilter& filter);
    void updateBaristaPerformanceReport(const cn::DateFilter& filter);
};

} // namespace gui
