#pragma once
#include <QMainWindow>

#include "datastructures/BaristaList.h"
#include "datastructures/CategoryList.h"
#include "datastructures/InventoryList.h"
#include "datastructures/MenuList.h"
#include "datastructures/OrderList.h"

class QButtonGroup;
class QCloseEvent;
class QLabel;
class QStackedWidget;
class QToolButton;

namespace gui {

class DashboardTab;
class OrdersTab;
class BillingTab;
class MenuTab;
class InventoryTab;
class BaristaTab;
class ReportsTab;

// Owns the three linked lists (the ONLY place records live) and the four pages.
// Layout: dark sidebar (navigation + logout) on the left, top bar (notifications, admin menu) and the pages on the right.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(bool enablePersistence = true, QWidget* parent = nullptr);

    void setAuthenticatedUser(const QString& username);
    void loadSampleData(bool askConfirmation);
    bool saveScreenshots(const QString& directory);   // used by:  CafeNoir --screenshots <dir>

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void showMessage(const QString& text, bool isError);
    void onDataChanged();
    void refreshAll();
    void onLoadSample();
    void onClearAll();
    void onBackupData();
    void onRestoreBackup();
    void onAbout();
    void onChangeAdminPhoto();
    void onRemoveAdminPhoto();
    void onDataStructures();
    void onLogout();

private:
    // data structures (declared first so they outlive nothing that uses them)
    cn::OrderList     orders_;
    cn::MenuList      menu_;
    cn::BaristaList   baristas_;
    cn::InventoryList inventory_;
    cn::CategoryList  categories_;
    double            taxRate_ = 5.0;
    bool              persistenceEnabled_;
    bool              loadFailed_ = false;

    QStackedWidget* pages_;
    QButtonGroup*   navGroup_;
    QWidget*        sidebar_;
    QLabel*         pageTitle_;
    QToolButton*    bellBtn_;
    QToolButton*    adminBtn_;
    DashboardTab*   dashboard_;
    OrdersTab*      ordersTab_;
    BillingTab*     billingTab_;
    MenuTab*        menuTab_;
    InventoryTab*   inventoryTab_;
    BaristaTab*     baristaTab_;
    ReportsTab*     reportsTab_;

    void setPage(int index);
    void loadDataOnStartup();
    bool saveData(bool showErrorDialog = false);
    void loadAdminPhoto();
    void updateBell();
    void applyTheme();
    void buildMenuBar();
};

} // namespace gui
