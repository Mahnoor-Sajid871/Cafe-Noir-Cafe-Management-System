#include <QApplication>
#include <QAbstractButton>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTimer>

#include <cassert>
#include <cmath>
#include <iostream>

#include "gui/MainWindow.h"
#include "gui/LoginDialog.h"
#include "gui/DashboardTab.h"
#include "gui/OrdersTab.h"
#include "gui/BillingTab.h"
#include "gui/MenuTab.h"
#include "gui/InventoryTab.h"
#include "gui/BaristaTab.h"
#include "gui/InvoiceDialog.h"
#include "gui/ReportsTab.h"

#include <QAction>
#include <QMenu>
#include <QToolButton>
#include <functional>

static QPushButton* findButton(QWidget* root, const QString& textContains) {
    for (auto* btn : root->findChildren<QPushButton*>()) {
        if (btn->text().contains(textContains, Qt::CaseInsensitive))
            return btn;
    }
    return nullptr;
}

static QAction* findMenuAction(QWidget* root, const QString& textContains) {
    std::function<QAction*(QMenu*)> scan = [&](QMenu* m) -> QAction* {
        if (!m) return nullptr;
        for (QAction* a : m->actions()) {
            if (a->menu()) {
                if (auto* sub = scan(a->menu())) return sub;
            }
            if (a->text().contains(textContains, Qt::CaseInsensitive)) return a;
        }
        return nullptr;
    };
    for (auto* btn : root->findChildren<QPushButton*>()) {
        if (btn->menu()) {
            if (auto* found = scan(btn->menu())) return found;
        }
    }
    return nullptr;
}

static int findRowByColText(QTableWidget* table, int col, const QString& needle) {
    for (int r = 0; r < table->rowCount(); ++r) {
        auto* item = table->item(r, col);
        if (item && item->text().trimmed().compare(needle.trimmed(), Qt::CaseInsensitive) == 0)
            return r;
    }
    return -1;
}

static double parseMoney(const QString& text) {
    QString s = text;
    s.remove("Rs");
    s.remove(",");
    s = s.trimmed();
    bool ok = false;
    double v = s.toDouble(&ok);
    assert(ok);
    return v;
}

static double inventoryQty(gui::InventoryTab* invTab, const QString& ingName) {
    auto* table = invTab->findChild<QTableWidget*>();
    assert(table != nullptr);
    int r = findRowByColText(table, 1, ingName);
    assert(r >= 0);
    QString raw = table->item(r, 2)->text().trimmed();
    QString numPart = raw.section(' ', 0, 0);
    bool ok = false;
    double val = numPart.toDouble(&ok);
    assert(ok);
    return val;
}

int main(int argc, char** argv) {
    std::cout << "[E2E] Starting Phase 3 E2E test..." << std::endl;
    QStandardPaths::setTestModeEnabled(true);
    QApplication app(argc, argv);
    app.setOrganizationName("CafeNoir");
    app.setApplicationName("Cafe Noir");

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir(dataDir).removeRecursively();
    QDir().mkpath(dataDir);

    const QString pdfPath = QDir::current().filePath("test_invoice_502.pdf");
    QFile::remove(pdfPath);
    bool sawWarn = false;
    bool invoiceVerified = false;
    bool pdfSaved = false;

    // Background timer to inspect and auto-accept any modal dialogs during headless execution
    QTimer autoCloser;
    QObject::connect(&autoCloser, &QTimer::timeout, [&]() {
        for (QWidget* top : QApplication::topLevelWidgets()) {
            if (auto* dlg = qobject_cast<gui::InvoiceDialog*>(top)) {
                const QString html = dlg->invoiceHtml();
                std::cout << "[DEBUG InvoiceDialog] saw InvoiceDialog with html len=" << html.size() << std::endl;
                if (html.contains("INV-000502")) {
                    bool hasCafeNoir = html.contains("Cafe Noir", Qt::CaseInsensitive);
                    bool hasCap      = html.contains("Cappuccino");
                    bool hasBrownie  = html.contains("Chocolate Brownie");
                    bool hasUnpaid   = html.contains("Unpaid");
                    bool hasTax      = html.contains("10.00%");
                    std::cout << "[DEBUG InvoiceDialog] flags: CafeNoir=" << hasCafeNoir
                              << " Cap=" << hasCap << " Brownie=" << hasBrownie
                              << " Unpaid=" << hasUnpaid << " Tax=" << hasTax << std::endl;
                    invoiceVerified = hasCafeNoir && hasCap && hasBrownie && hasUnpaid && hasTax;
                    pdfSaved = dlg->exportPdf(pdfPath);
                }
                dlg->accept();
            } else if (auto* mb = qobject_cast<QMessageBox*>(top)) {
                if (mb->text().contains("Insufficient stock", Qt::CaseInsensitive)) {
                    sawWarn = true;
                }
                if (auto* yesBtn = mb->button(QMessageBox::Yes)) {
                    yesBtn->click();
                } else if (auto* okBtn = mb->button(QMessageBox::Ok)) {
                    okBtn->click();
                } else {
                    mb->accept();
                }
            }
        }
    });
    autoCloser.start(5);

    // 1. Verify LoginDialog authenticates admin / admin123
    {
        gui::LoginDialog login;
        auto edits = login.findChildren<QLineEdit*>();
        assert(edits.size() >= 2);
        edits[0]->setText("admin");
        edits[1]->setText("wrongpass");
        auto* signInBtn = findButton(&login, "Sign In");
        if (!signInBtn) signInBtn = findButton(&login, "Login");
        assert(signInBtn != nullptr);
        signInBtn->click();
        app.processEvents();
        assert(login.result() != QDialog::Accepted);

        edits[1]->setText("admin123");
        signInBtn->click();
        app.processEvents();
        assert(login.result() == QDialog::Accepted);
        assert(login.username() == "admin");
        std::cout << "[E2E ok] LoginDialog validated" << std::endl;
    }

    double beansInit = 0.0;
    double milkInit  = 0.0;
    double afterPlaceBeans = 0.0;
    double afterPlaceMilk  = 0.0;
    double expectedOrder502Total = 0.0;

    {
        gui::MainWindow win(true);
        win.setAuthenticatedUser("admin");
        win.loadSampleData(false);
        app.processEvents();

        auto* stack = win.findChild<QStackedWidget*>();
        assert(stack != nullptr && stack->count() == 7);
        auto* ordersTab  = win.findChild<gui::OrdersTab*>();
        auto* billingTab = win.findChild<gui::BillingTab*>();
        auto* invTab     = win.findChild<gui::InventoryTab*>();
        auto* menuTab    = win.findChild<gui::MenuTab*>();
        auto* dashTab    = win.findChild<gui::DashboardTab*>();
        assert(ordersTab && billingTab && invTab && menuTab && dashTab);

        // Verify UI layout fixes:
        // 1) Dashboard has both Cash and Card progress bars (3 topBars + 2 payment bars = 5)
        assert(dashTab->findChildren<QProgressBar*>().size() >= 5);
        // 2) MenuTab has horizontal splitter for side-by-side Menu & Recipe tables
        auto* menuSplitter = menuTab->findChild<QSplitter*>();
        assert(menuSplitter != nullptr && menuSplitter->orientation() == Qt::Horizontal && menuSplitter->count() == 2);
        std::cout << "[E2E ok] UI layout checks (Dashboard Cash+Card bars, Menu side-by-side splitter) verified\n";

        QObject::connect(billingTab, &gui::BillingTab::statusMessage, [](const QString& msg, bool isErr) {
            std::cout << "[STATUS BillingTab] " << (isErr ? "ERR: " : "OK: ") << msg.toStdString() << std::endl;
        });

        // Verify zero discount controls anywhere
        for (auto* lbl : billingTab->findChildren<QLabel*>()) {
            assert(!lbl->text().contains("discount", Qt::CaseInsensitive));
        }
        for (auto* btn : billingTab->findChildren<QPushButton*>()) {
            assert(!btn->text().contains("discount", Qt::CaseInsensitive));
        }

        // 2. Inventory initial stock from InventoryTab
        beansInit = inventoryQty(invTab, "Coffee Beans");
        milkInit  = inventoryQty(invTab, "Fresh Milk");
        assert(beansInit > 100.0 && milkInit > 500.0);

        // 3. Test automatic deduction in OrdersTab: 2 Cappuccinos -> -36g beans, -300ml milk
        auto oEdits  = ordersTab->findChildren<QLineEdit*>();
        auto oCombos = ordersTab->findChildren<QComboBox*>();
        auto* oQtySpin = ordersTab->findChild<QSpinBox*>();
        auto* oTable = ordersTab->findChild<QTableWidget*>();
        assert(oEdits.size() >= 2 && oCombos.size() >= 3 && oQtySpin && oTable);

        oEdits[0]->setText("501");
        oEdits[1]->setText("GUI Tester");
        int capIdx = oCombos[0]->findText("Cappuccino");
        assert(capIdx >= 0);
        oCombos[0]->setCurrentIndex(capIdx);
        oQtySpin->setValue(2);

        auto* placeSingleBtn = findButton(ordersTab, "Place Order");
        assert(placeSingleBtn != nullptr);
        placeSingleBtn->click();
        app.processEvents();

        int r501 = findRowByColText(oTable, 1, "501");
        assert(r501 >= 0);
        assert(std::fabs(inventoryQty(invTab, "Coffee Beans") - (beansInit - 36.0)) < 1e-6);
        assert(std::fabs(inventoryQty(invTab, "Fresh Milk")   - (milkInit  - 300.0)) < 1e-6);
        std::cout << "[E2E ok] 2 Cappuccinos deducted 36g Coffee Beans & 300ml Fresh Milk\n";

        // 4. Test insufficient stock block + popup in OrdersTab
        oEdits[0]->setText("599");
        oEdits[1]->setText("TooMuch");
        oQtySpin->setValue(500);
        sawWarn = false;
        placeSingleBtn->click();
        app.processEvents();
        assert(sawWarn);
        assert(findRowByColText(oTable, 1, "599") < 0);
        assert(std::fabs(inventoryQty(invTab, "Coffee Beans") - (beansInit - 36.0)) < 1e-6);
        std::cout << "[E2E ok] Insufficient stock blocked cleanly with warning" << std::endl;

        // 5. Cancel #501 -> restores once; second cancel does NOT restore twice
        oTable->setCurrentCell(r501, 1);
        oEdits[0]->setText("501");
        app.processEvents();
        auto* cancelAction = findMenuAction(ordersTab, "Cancel Selected Order");
        assert(cancelAction != nullptr);
        cancelAction->trigger();
        app.processEvents();
        assert(std::fabs(inventoryQty(invTab, "Coffee Beans") - beansInit) < 1e-6);
        assert(std::fabs(inventoryQty(invTab, "Fresh Milk")   - milkInit)  < 1e-6);

        cancelAction->trigger();
        app.processEvents();
        assert(std::fabs(inventoryQty(invTab, "Coffee Beans") - beansInit) < 1e-6);
        std::cout << "[E2E ok] Cancel order restored ingredients once without double restore\n";

        // 6. BillingTab multi-item Cart + Billing + Tax + Payment + Invoice + PDF
        auto bTables = billingTab->findChildren<QTableWidget*>();
        assert(bTables.size() == 2);
        QTableWidget* catalogTbl = bTables[0];
        QTableWidget* cartTbl    = bTables[1];
        auto* bAddQtySpin = billingTab->findChild<QSpinBox*>();
        auto* bTaxSpin    = billingTab->findChild<QDoubleSpinBox*>();
        auto* addCartBtn  = findButton(billingTab, "Add to Cart");
        auto* incBtn      = findButton(billingTab, "+1");
        auto* decBtn      = findButton(billingTab, "-1");
        auto* remBtn      = findButton(billingTab, "Remove Item");
        assert(catalogTbl && cartTbl && bAddQtySpin && bTaxSpin && addCartBtn && incBtn && decBtn && remBtn);

        int rowBrownie = findRowByColText(catalogTbl, 0, "Chocolate Brownie");
        int rowCap     = findRowByColText(catalogTbl, 0, "Cappuccino");
        assert(rowBrownie >= 0 && rowCap >= 0);

        catalogTbl->selectRow(rowBrownie);
        bAddQtySpin->setValue(2);
        addCartBtn->click();
        app.processEvents();
        assert(cartTbl->rowCount() == 1);

        cartTbl->selectRow(0);
        incBtn->click(); // qty 3
        decBtn->click(); // qty 2
        app.processEvents();
        assert(cartTbl->item(0, 1)->text().toInt() == 2);

        remBtn->click();
        app.processEvents();
        assert(cartTbl->rowCount() == 0);

        const double capPrice     = catalogTbl->item(rowCap, 2)->text().toDouble();
        const double browniePrice = catalogTbl->item(rowBrownie, 2)->text().toDouble();

        catalogTbl->selectRow(rowCap);
        bAddQtySpin->setValue(2);
        addCartBtn->click();
        catalogTbl->selectRow(rowBrownie);
        bAddQtySpin->setValue(1);
        addCartBtn->click();
        app.processEvents();
        assert(cartTbl->rowCount() == 2);

        // Configure Tax = 10%
        bTaxSpin->setValue(10.0);
        app.processEvents();

        const double expectedSub   = std::round((2.0 * capPrice + browniePrice) * 100.0) / 100.0;
        const double expectedTax   = std::round((expectedSub * 0.10) * 100.0) / 100.0;
        expectedOrder502Total      = std::round((expectedSub + expectedTax) * 100.0) / 100.0;

        auto bLabels = billingTab->findChildren<QLabel*>();
        bool sawSubtotal = false, sawGrand = false;
        for (auto* l : bLabels) {
            if (l->text().contains(QString::number(expectedSub, 'f', 2))) sawSubtotal = true;
            if (l->text().contains(QString::number(expectedOrder502Total, 'f', 2))) sawGrand = true;
        }
        assert(sawSubtotal && sawGrand);

        QLineEdit* bIdEdit = nullptr;
        QLineEdit* bCustEdit = nullptr;
        QLineEdit* bPaidEdit = nullptr;
        for (auto* e : billingTab->findChildren<QLineEdit*>()) {
            if (e->placeholderText().contains("101")) bIdEdit = e;
            else if (e->placeholderText().contains("Customer")) bCustEdit = e;
            else if (e->placeholderText().contains("Amount")) bPaidEdit = e;
        }
        assert(bIdEdit && bCustEdit && bPaidEdit);

        QComboBox* bPayMethod = nullptr;
        QComboBox* bPayStatus = nullptr;
        QComboBox* bExistingOrd = nullptr;
        for (auto* c : billingTab->findChildren<QComboBox*>()) {
            if (c->findText("Card") >= 0) bPayMethod = c;
            else if (c->findText("Unpaid") >= 0) bPayStatus = c;
            else if (c->findText("Pending") < 0 && c->findText("End") < 0 && c->findText("All Categories") < 0) {
                bExistingOrd = c;
            }
        }
        assert(bPayMethod && bPayStatus && bExistingOrd);

        bIdEdit->setText("502");
        bCustEdit->setText("Fatima");
        bPayMethod->setCurrentIndex(0); // Cash
        bPayStatus->setCurrentIndex(0); // Paid
        bPaidEdit->setText("10.00");    // Insufficient amount -> MUST fail

        auto* placeBillBtn = findButton(billingTab, "Place Order & Generate Invoice");
        assert(placeBillBtn != nullptr);
        placeBillBtn->click();
        app.processEvents();
        assert(findRowByColText(oTable, 1, "502") < 0);
        assert(std::fabs(inventoryQty(invTab, "Coffee Beans") - beansInit) < 1e-6);

        // Place as Unpaid first so we can test Settle Payment + live InvoiceDialog + PDF export
        bIdEdit->setText("502");
        bCustEdit->setText("Fatima");
        bPayStatus->setCurrentIndex(1); // Unpaid
        invoiceVerified = false;
        pdfSaved = false;
        placeBillBtn->click();
        app.processEvents();
        std::cout << "[DEBUG] order 502 row=" << findRowByColText(oTable, 1, "502")
                  << " invoiceVerified=" << invoiceVerified << " pdfSaved=" << pdfSaved << std::endl;
        assert(invoiceVerified);
        assert(pdfSaved);

        QFile pdfFile(pdfPath);
        assert(pdfFile.exists() && pdfFile.size() > 1000);
        assert(pdfFile.open(QIODevice::ReadOnly));
        QByteArray header = pdfFile.read(5);
        assert(header == "%PDF-");
        pdfFile.close();
        std::cout << "[E2E ok] Multi-item Billing + InvoiceDialog + PDF verified (" << pdfFile.size() << " bytes)\n";

        afterPlaceBeans = inventoryQty(invTab, "Coffee Beans");
        afterPlaceMilk  = inventoryQty(invTab, "Fresh Milk");
        assert(std::fabs(afterPlaceBeans - (beansInit - 36.0)) < 1e-6);
        assert(std::fabs(afterPlaceMilk  - (milkInit  - 300.0)) < 1e-6);

        // Settle payment for #502: Cash with +100.00 change
        int idx502 = bExistingOrd->findData(502);
        assert(idx502 >= 0);
        bExistingOrd->setCurrentIndex(idx502);
        bPayMethod->setCurrentIndex(0); // Cash
        bPayStatus->setCurrentIndex(0); // Paid
        bPaidEdit->setText(QString::number(expectedOrder502Total + 100.0, 'f', 2));
        auto* settleBtn = findButton(billingTab, "Settle Payment");
        assert(settleBtn != nullptr);
        settleBtn->click();
        app.processEvents();

        int r502 = findRowByColText(oTable, 1, "502");
        assert(r502 >= 0);
        assert(oTable->item(r502, 7)->text().contains("Paid", Qt::CaseInsensitive));
        assert(oTable->item(r502, 8)->text() == "INV-000502");
        std::cout << "[E2E ok] Cash payment settled with change calculation\n";

        win.close();
        app.processEvents();
    }

    // 7. Restart MainWindow(true) -> verify permanent CAFENOIR_DATA_V3 persistence
    {
        gui::MainWindow win2(true);
        app.processEvents();

        auto* ordersTab  = win2.findChild<gui::OrdersTab*>();
        auto* billingTab = win2.findChild<gui::BillingTab*>();
        auto* invTab     = win2.findChild<gui::InventoryTab*>();
        auto* oTable     = ordersTab->findChild<QTableWidget*>();
        auto* bTaxSpin   = billingTab->findChild<QDoubleSpinBox*>();

        assert(std::fabs(bTaxSpin->value() - 10.0) < 1e-6);
        assert(std::fabs(inventoryQty(invTab, "Coffee Beans") - afterPlaceBeans) < 1e-6);
        assert(std::fabs(inventoryQty(invTab, "Fresh Milk")   - afterPlaceMilk)  < 1e-6);

        int r501 = findRowByColText(oTable, 1, "501");
        int r502 = findRowByColText(oTable, 1, "502");
        assert(r501 >= 0 && r502 >= 0);
        assert(oTable->item(r501, 10)->text().contains("Cancelled"));
        assert(oTable->item(r502, 7)->text().contains("Paid"));
        assert(oTable->item(r502, 8)->text() == "INV-000502");
        assert(std::fabs(parseMoney(oTable->item(r502, 6)->text()) - expectedOrder502Total) < 0.02);

        // Cancel #502 after restart -> verifies loaded multi-item ORDER_ITEMs restore recipes accurately!
        oTable->setCurrentCell(r502, 1);
        auto oEdits2 = ordersTab->findChildren<QLineEdit*>();
        assert(oEdits2.size() >= 1);
        oEdits2[0]->setText("502");
        app.processEvents();
        auto* cancelAction2 = findMenuAction(ordersTab, "Cancel Selected Order");
        assert(cancelAction2 != nullptr);
        cancelAction2->trigger();
        app.processEvents();
        assert(std::fabs(inventoryQty(invTab, "Coffee Beans") - beansInit) < 1e-6);
        assert(std::fabs(inventoryQty(invTab, "Fresh Milk")   - milkInit)  < 1e-6);
        std::cout << "[E2E ok] V3 persistence & post-restart multi-item cancellation restore verified\n";

        // 8. Phase 4 Reports & Analytics GUI test
        auto* reportsTab = win2.findChild<gui::ReportsTab*>();
        assert(reportsTab != nullptr);
        std::cout << "[E2E ok] ReportsTab found in MainWindow\n";

        // Test each report category & verify dynamic KPI labels
        auto hasKpiTitle = [&](const QString& expected) {
            for (auto* lbl : reportsTab->findChildren<QLabel*>()) {
                if (lbl->objectName() == "kpiTitle" && lbl->text() == expected) return true;
            }
            return false;
        };

        reportsTab->setSelectedReportIndex(0);
        app.processEvents();
        assert(hasKpiTitle("COLLECTED REVENUE") && hasKpiTitle("TOTAL ORDERS") && hasKpiTitle("PAYMENT BREAKDOWN"));

        reportsTab->setSelectedReportIndex(1);
        app.processEvents();
        assert(hasKpiTitle("BEST SELLER") && hasKpiTitle("LEAST SELLER") && hasKpiTitle("MENU ITEMS ANALYZED"));

        reportsTab->setSelectedReportIndex(2);
        app.processEvents();
        assert(hasKpiTitle("TAX COLLECTED") && !hasKpiTitle("TOTAL ORDERS"));

        reportsTab->setSelectedReportIndex(3);
        app.processEvents();
        assert(hasKpiTitle("TRACKED RAW INGREDIENTS") && hasKpiTitle("ADEQUATE STOCK LEVELS") &&
               hasKpiTitle("LOW / OUT OF STOCK") && hasKpiTitle("TOTAL RESTOCKING EVENTS"));

        reportsTab->setSelectedReportIndex(4);
        app.processEvents();
        assert(hasKpiTitle("REGISTERED BARISTAS") && hasKpiTitle("CURRENTLY ON DUTY") &&
               hasKpiTitle("ORDERS SERVED") && hasKpiTitle("TOP BARISTA"));

        for (int i = 0; i <= 4; ++i) {
            reportsTab->setSelectedReportIndex(i);
            app.processEvents();
            assert(reportsTab->tableWidget() != nullptr);
            assert(reportsTab->tableWidget()->columnCount() > 0);
            assert(reportsTab->tableWidget()->rowCount() >= 0);
        }
        std::cout << "[E2E ok] All 5 report views & dynamic KPI labels verified\n";

        // Test Date Filter
        reportsTab->setDateRange(cn::DateRangeType::AllTime);
        app.processEvents();
        reportsTab->setDateRange(cn::DateRangeType::Today);
        app.processEvents();

        // Test CSV export
        const QString repCsvPath = QDir::current().filePath("test_report_e2e.csv");
        assert(reportsTab->exportCsv(repCsvPath));
        QFile csvFile(repCsvPath);
        assert(csvFile.exists() && csvFile.size() > 0);
        csvFile.close();
        QFile::remove(repCsvPath);
        std::cout << "[E2E ok] Reports CSV export verified\n";

        // Test PDF export
        const QString repPdfPath = QDir::current().filePath("test_report_e2e.pdf");
        assert(reportsTab->exportPdf(repPdfPath));
        QFile pdfRepFile(repPdfPath);
        assert(pdfRepFile.exists() && pdfRepFile.size() > 0);
        pdfRepFile.close();
        QFile::remove(repPdfPath);
        std::cout << "[E2E ok] Reports PDF export verified\n";

        // 9. Comprehensive Validation Tests across ALL modules
        QString lastWarnText;
        QObject::disconnect(&autoCloser, nullptr, nullptr, nullptr);
        QObject::connect(&autoCloser, &QTimer::timeout, [&]() {
            for (QWidget* top : QApplication::topLevelWidgets()) {
                if (auto* mb = qobject_cast<QMessageBox*>(top)) {
                    lastWarnText = mb->text();
                    if (auto* okBtn = mb->button(QMessageBox::Ok)) okBtn->click();
                    else if (auto* yesBtn = mb->button(QMessageBox::Yes)) yesBtn->click();
                    else mb->accept();
                } else if (auto* dlg = qobject_cast<gui::InvoiceDialog*>(top)) {
                    dlg->accept();
                }
            }
        });

        // 9a. Login with empty credentials & spaces only
        {
            gui::LoginDialog loginVal;
            auto edits = loginVal.findChildren<QLineEdit*>();
            auto* loginBtn = findButton(&loginVal, "Login");
            assert(edits.size() >= 2 && loginBtn != nullptr);

            edits[0]->setText("   ");
            edits[1]->setText("");
            lastWarnText.clear();
            loginBtn->click();
            app.processEvents();
            assert(lastWarnText == "Please enter username.");
            assert(loginVal.result() != QDialog::Accepted);

            edits[0]->setText("admin");
            edits[1]->setText("   ");
            lastWarnText.clear();
            loginBtn->click();
            app.processEvents();
            assert(lastWarnText == "Please enter password.");
            assert(loginVal.result() != QDialog::Accepted);
            std::cout << "[E2E ok] Login validation (empty/spaces) verified\n";
        }

        // 9b. Menu item with zero price, empty name, and duplicate name
        {
            auto* menuTab = win2.findChild<gui::MenuTab*>();
            assert(menuTab != nullptr);
            auto* menuTbl = menuTab->findChild<QTableWidget*>();
            int initialRows = menuTbl->rowCount();
            auto mEdits = menuTab->findChildren<QLineEdit*>();
            auto* addMenuBtn = findButton(menuTab, "Add Item");
            assert(mEdits.size() >= 2 && addMenuBtn != nullptr);

            mEdits[0]->setText("   ");
            mEdits[1]->setText("300");
            lastWarnText.clear();
            addMenuBtn->click();
            app.processEvents();
            assert(lastWarnText == "Please enter menu item name.");
            assert(menuTbl->rowCount() == initialRows);

            mEdits[0]->setText("TestZero");
            mEdits[1]->setText("0");
            lastWarnText.clear();
            addMenuBtn->click();
            app.processEvents();
            assert(lastWarnText == "Please enter a valid price.");
            assert(menuTbl->rowCount() == initialRows);

            mEdits[0]->setText("Cappuccino");
            mEdits[1]->setText("350");
            lastWarnText.clear();
            addMenuBtn->click();
            app.processEvents();
            assert(lastWarnText.contains("already exists", Qt::CaseInsensitive));
            assert(menuTbl->rowCount() == initialRows);
            std::cout << "[E2E ok] Menu validation (empty/zero price/duplicate) verified\n";
        }

        // 9c. Inventory ingredient with negative quantity
        {
            auto* invTbl = invTab->findChild<QTableWidget*>();
            int initInvRows = invTbl->rowCount();
            auto iEdits = invTab->findChildren<QLineEdit*>();
            auto* addInvBtn = findButton(invTab, "Add Ingredient");
            assert(iEdits.size() >= 3 && addInvBtn != nullptr);

            iEdits[0]->setText("Sugar Syrup");
            iEdits[1]->setText("-50");
            iEdits[2]->setText("10");
            lastWarnText.clear();
            addInvBtn->click();
            app.processEvents();
            assert(lastWarnText == "Please enter a valid stock quantity.");
            assert(invTbl->rowCount() == initInvRows);
            std::cout << "[E2E ok] Inventory validation (negative quantity) verified\n";
        }

        // 9d. Barista without a name
        {
            auto* baristaTab = win2.findChild<gui::BaristaTab*>();
            assert(baristaTab != nullptr);
            auto* bTbl = baristaTab->findChild<QTableWidget*>();
            int initBarRows = bTbl->rowCount();
            auto bEdits = baristaTab->findChildren<QLineEdit*>();
            auto* addBarBtn = findButton(baristaTab, "Add Barista");
            assert(!bEdits.isEmpty() && addBarBtn != nullptr);

            // Verify redesigned Actions dropdown & row (⋮) menu buttons exist across tabs
            auto* menuTabCheck = win2.findChild<gui::MenuTab*>();
            assert(menuTabCheck != nullptr);
            assert(findButton(ordersTab, "Actions") != nullptr);
            assert(findButton(menuTabCheck, "Actions") != nullptr);
            assert(findButton(invTab, "Actions") != nullptr);
            assert(findButton(baristaTab, "Actions") != nullptr);
            assert(!ordersTab->findChildren<QToolButton*>("rowActionBtn").isEmpty());
            assert(!menuTabCheck->findChildren<QToolButton*>("rowActionBtn").isEmpty());
            assert(!invTab->findChildren<QToolButton*>("rowActionBtn").isEmpty());
            assert(!baristaTab->findChildren<QToolButton*>("rowActionBtn").isEmpty());

            bEdits[0]->setText("   ");
            lastWarnText.clear();
            addBarBtn->click();
            app.processEvents();
            assert(lastWarnText == "Please enter barista name.");
            assert(bTbl->rowCount() == initBarRows);
            std::cout << "[E2E ok] Barista validation (empty/spaces name) verified\n";
        }

        // 9e. Billing: empty cart, empty customer name (invoice check), underpayment
        {
            auto bTables = billingTab->findChildren<QTableWidget*>();
            QTableWidget* catalogTbl = bTables[0];
            QTableWidget* cartTbl    = bTables[1];
            auto* clearCartBtn = findButton(billingTab, "Clear Cart");
            auto* placeBillBtn = findButton(billingTab, "Place Order & Generate Invoice");
            auto* addCartBtn   = findButton(billingTab, "Add to Cart");
            assert(clearCartBtn && placeBillBtn && addCartBtn);

            clearCartBtn->click();
            app.processEvents();
            lastWarnText.clear();
            placeBillBtn->click();
            app.processEvents();
            assert(lastWarnText == "Please add at least one item.");

            catalogTbl->selectRow(0);
            addCartBtn->click();
            app.processEvents();
            assert(cartTbl->rowCount() == 1);

            // Empty customer name -> blocks and preserves cart!
            QLineEdit* bCustEdit = nullptr;
            QLineEdit* bPaidEdit = nullptr;
            for (auto* le : billingTab->findChildren<QLineEdit*>()) {
                if (le->placeholderText().contains("Customer", Qt::CaseInsensitive)) bCustEdit = le;
                else if (le->placeholderText().contains("Amount", Qt::CaseInsensitive)) bPaidEdit = le;
            }
            assert(bCustEdit && bPaidEdit);
            bCustEdit->setText("   ");
            lastWarnText.clear();
            placeBillBtn->click();
            app.processEvents();
            assert(lastWarnText == "Customer name is required to generate invoice.");
            assert(cartTbl->rowCount() == 1); // cart preserved!

            // Underpayment -> blocks and preserves cart!
            bCustEdit->setText("TestCustomer");
            bPaidEdit->setText("1.00");
            lastWarnText.clear();
            placeBillBtn->click();
            app.processEvents();
            assert(lastWarnText == "Insufficient payment amount.");
            assert(cartTbl->rowCount() == 1); // cart preserved!
            clearCartBtn->click();
            std::cout << "[E2E ok] Billing & Invoice validation (empty cart, missing customer, underpayment) verified\n";
        }

        // 9f. Reports: invalid custom date range
        {
            reportsTab->setDateRange(cn::DateRangeType::Custom, QDate(2026, 12, 10), QDate(2026, 12, 1));
            app.processEvents();
            lastWarnText.clear();
            assert(!reportsTab->exportCsv("should_not_exist.csv"));
            assert(lastWarnText == "Start date cannot be later than end date.");
            assert(!QFile::exists("should_not_exist.csv"));
            std::cout << "[E2E ok] Reports custom date range validation verified\n";
        }
    }

    QFile::remove(pdfPath);
    QDir(dataDir).removeRecursively();
    std::cout << "ALL PHASE 4 E2E GUI TESTS PASSED\n";
    return 0;
}
