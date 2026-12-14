#include "MainWindow.h"
#include "AppPaths.h"
#include "BaristaTab.h"
#include "BillingTab.h"
#include "DashboardTab.h"
#include "GuiCommon.h"
#include "InventoryTab.h"
#include "LoginDialog.h"
#include "MenuTab.h"
#include "OrdersTab.h"
#include "ReportsTab.h"
#include "datastructures/Storage.h"

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <ctime>

namespace gui {

namespace {

// page order = sidebar order
enum Page { PageDashboard = 0, PageMenu, PageOrders, PageBilling, PageInventory, PageBaristas, PageReports };
const char* kPageNames[] = {"Dashboard", "Menu", "Orders", "Billing / POS", "Inventory", "Baristas", "Reports / Analytics"};
const Icon  kPageIcons[] = {Icon::Home, Icon::Cup, Icon::Bag, Icon::Receipt, Icon::Box, Icon::Person, Icon::Chart};

// Persistent files are stored in the portable data/ folder (<ProjectRoot>/data/ or <ExeDir>/data/).
QString adminPhotoFile() {
    return paths::adminPhotoFile();
}

QString dataStorageFile() {
    return paths::databaseFile();
}

unsigned nextRand(unsigned& seed) {                  // tiny deterministic random numbers for sample data
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 16) & 0x7fff;
}

} // namespace

MainWindow::MainWindow(bool enablePersistence, QWidget* parent)
    : QMainWindow(parent), persistenceEnabled_(enablePersistence) {
    setWindowTitle("Cafe Noir - Coffee Shop Management System");
    resize(1240, 800);
    setMinimumSize(1000, 680);

    dashboard_    = new DashboardTab(orders_, menu_, baristas_, inventory_);
    ordersTab_    = new OrdersTab(orders_, menu_, baristas_, inventory_, taxRate_);
    billingTab_   = new BillingTab(orders_, menu_, baristas_, inventory_, categories_, taxRate_);
    menuTab_      = new MenuTab(menu_, orders_, categories_, inventory_);
    inventoryTab_ = new InventoryTab(inventory_, menu_, orders_);
    baristaTab_   = new BaristaTab(baristas_, orders_);
    reportsTab_   = new ReportsTab(orders_, menu_, baristas_, inventory_, categories_);

    pages_ = new QStackedWidget;
    pages_->addWidget(dashboard_);     // PageDashboard
    pages_->addWidget(menuTab_);       // PageMenu
    pages_->addWidget(ordersTab_);     // PageOrders
    pages_->addWidget(billingTab_);    // PageBilling
    pages_->addWidget(inventoryTab_);  // PageInventory
    pages_->addWidget(baristaTab_);    // PageBaristas
    pages_->addWidget(reportsTab_);    // PageReports

    connect(reportsTab_, &ReportsTab::statusMessageRequested, this, &MainWindow::showMessage);

    // ---- sidebar: logo, navigation, logout
    sidebar_ = new QWidget;
    sidebar_->setObjectName("sidebar");
    sidebar_->setAttribute(Qt::WA_StyledBackground, true);
    sidebar_->setFixedWidth(210);
    auto* sideLay = new QVBoxLayout(sidebar_);
    sideLay->setContentsMargins(14, 22, 14, 16);
    sideLay->setSpacing(4);
    auto* logoIcon = new QLabel;
    logoIcon->setPixmap(lineIcon(Icon::Cup, QColor("#d9a066"), 44));
    logoIcon->setAlignment(Qt::AlignCenter);
    auto* logoText = new QLabel("Cafe Noir");
    logoText->setObjectName("logoText");
    logoText->setAlignment(Qt::AlignCenter);
    auto* tagline = new QLabel("Good Coffee. Good Mood.");
    tagline->setObjectName("tagline");
    tagline->setAlignment(Qt::AlignCenter);
    sideLay->addWidget(logoIcon);
    sideLay->addWidget(logoText);
    sideLay->addWidget(tagline);
    sideLay->addSpacing(24);

    navGroup_ = new QButtonGroup(this);
    navGroup_->setExclusive(true);
    for (int i = 0; i < 7; ++i) {
        auto* b = new QPushButton("  " + QString(kPageNames[i]));
        b->setObjectName("navBtn");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        QIcon icon;                                         // cream icon on espresso sidebar, dark coffee when active
        icon.addPixmap(lineIcon(kPageIcons[i], QColor("#d8c3af"), 20), QIcon::Normal, QIcon::Off);
        icon.addPixmap(lineIcon(kPageIcons[i], QColor("#24160e"), 20), QIcon::Normal, QIcon::On);
        b->setIcon(icon);
        b->setIconSize(QSize(20, 20));
        navGroup_->addButton(b, i);
        sideLay->addWidget(b);
    }
    sideLay->addStretch(1);
    auto* logoutBtn = new QPushButton("  Logout");
    logoutBtn->setObjectName("navBtn");
    logoutBtn->setCursor(Qt::PointingHandCursor);
    logoutBtn->setIcon(QIcon(lineIcon(Icon::Logout, QColor("#d8c3af"), 20)));
    logoutBtn->setIconSize(QSize(20, 20));
    connect(logoutBtn, &QPushButton::clicked, this, &MainWindow::onLogout);
    sideLay->addWidget(logoutBtn);
    connect(navGroup_, &QButtonGroup::idClicked, this, [this](int i) { setPage(i); });

    // ---- top bar: menu toggle, page title, notifications, admin menu
    auto* topbar = new QWidget;
    topbar->setObjectName("topbar");
    topbar->setAttribute(Qt::WA_StyledBackground, true);
    topbar->setFixedHeight(62);
    auto* topLay = new QHBoxLayout(topbar);
    topLay->setContentsMargins(20, 0, 22, 0);
    topLay->setSpacing(6);

    auto* toggleBtn = new QToolButton;
    toggleBtn->setObjectName("iconBtn");
    toggleBtn->setIcon(QIcon(lineIcon(Icon::Menu, QColor("#5b3a29"), 24)));
    toggleBtn->setIconSize(QSize(24, 24));
    toggleBtn->setCursor(Qt::PointingHandCursor);
    toggleBtn->setToolTip("Show / hide the sidebar");
    connect(toggleBtn, &QToolButton::clicked, this, [this]() { sidebar_->setVisible(!sidebar_->isVisible()); });
    pageTitle_ = new QLabel("Dashboard");
    pageTitle_->setObjectName("pageTitle");

    bellBtn_ = new QToolButton;
    bellBtn_->setObjectName("iconBtn");
    bellBtn_->setIconSize(QSize(26, 26));
    bellBtn_->setCursor(Qt::PointingHandCursor);
    bellBtn_->setToolTip("Orders waiting to be served");
    connect(bellBtn_, &QToolButton::clicked, this, [this]() { setPage(PageOrders); });

    adminBtn_ = new QToolButton;
    adminBtn_->setObjectName("adminBtn");
    adminBtn_->setText("Admin");
    adminBtn_->setIconSize(QSize(36, 36));
    adminBtn_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    adminBtn_->setPopupMode(QToolButton::InstantPopup);
    adminBtn_->setCursor(Qt::PointingHandCursor);
    auto* adminMenu = new QMenu(adminBtn_);
    adminMenu->addAction("Change Photo...", this, &MainWindow::onChangeAdminPhoto);
    adminMenu->addAction("Remove Photo",    this, &MainWindow::onRemoveAdminPhoto);
    adminMenu->addSeparator();
    adminMenu->addAction("Logout",          this, &MainWindow::onLogout);
    adminBtn_->setMenu(adminMenu);

    topLay->addWidget(toggleBtn);
    topLay->addSpacing(6);
    topLay->addWidget(pageTitle_);
    topLay->addStretch(1);
    topLay->addWidget(bellBtn_);
    topLay->addSpacing(8);
    topLay->addWidget(adminBtn_);

    // ---- content area
    auto* content = new QWidget;
    content->setObjectName("content");
    content->setAttribute(Qt::WA_StyledBackground, true);
    auto* contentLay = new QVBoxLayout(content);
    contentLay->setContentsMargins(20, 16, 14, 10);
    contentLay->addWidget(pages_);

    auto* right = new QWidget;
    auto* rightLay = new QVBoxLayout(right);
    rightLay->setContentsMargins(0, 0, 0, 0);
    rightLay->setSpacing(0);
    rightLay->addWidget(topbar);
    rightLay->addWidget(content, 1);

    auto* central = new QWidget;
    auto* lay = new QHBoxLayout(central);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    lay->addWidget(sidebar_);
    lay->addWidget(right, 1);
    setCentralWidget(central);

    // every tab reports through the same two signals
    connect(ordersTab_,    &OrdersTab::statusMessage,    this, &MainWindow::showMessage);
    connect(ordersTab_,    &OrdersTab::dataChanged,      this, &MainWindow::onDataChanged);
    connect(billingTab_,   &BillingTab::statusMessage,   this, &MainWindow::showMessage);
    connect(billingTab_,   &BillingTab::dataChanged,     this, &MainWindow::onDataChanged);
    connect(menuTab_,      &MenuTab::statusMessage,      this, &MainWindow::showMessage);
    connect(menuTab_,      &MenuTab::dataChanged,        this, &MainWindow::onDataChanged);
    connect(inventoryTab_, &InventoryTab::statusMessage, this, &MainWindow::showMessage);
    connect(inventoryTab_, &InventoryTab::dataChanged,   this, &MainWindow::onDataChanged);
    connect(baristaTab_,   &BaristaTab::statusMessage,   this, &MainWindow::showMessage);
    connect(baristaTab_,   &BaristaTab::dataChanged,     this, &MainWindow::onDataChanged);

    // dashboard shortcuts: "View All" opens the Orders page, "Explore Menu" opens the Menu page
    connect(dashboard_, &DashboardTab::viewAllOrdersRequested, this, [this]() { setPage(PageOrders); });
    connect(dashboard_, &DashboardTab::exploreMenuRequested,   this, [this]() { setPage(PageMenu); });

    buildMenuBar();
    applyTheme();
    loadAdminPhoto();
    loadDataOnStartup();
    setPage(PageDashboard);
}

void MainWindow::setPage(int index) {
    pages_->setCurrentIndex(index);
    pageTitle_->setText(kPageNames[index]);
    if (auto* b = navGroup_->button(index)) b->setChecked(true);
    refreshAll();
}

void MainWindow::buildMenuBar() {
    QMenu* file = menuBar()->addMenu("&File");
    QAction* backupAct = file->addAction("&Backup Data...", this, &MainWindow::onBackupData);
    backupAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    QAction* restoreAct = file->addAction("&Restore Backup...", this, &MainWindow::onRestoreBackup);
    restoreAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    file->addSeparator();
    file->addAction("Load &Sample Data", this, &MainWindow::onLoadSample);
    file->addAction("&Clear All Data",   this, &MainWindow::onClearAll);
    file->addSeparator();
    file->addAction("Change &Admin Photo...", this, &MainWindow::onChangeAdminPhoto);
    file->addAction("Remove Admin &Photo",    this, &MainWindow::onRemoveAdminPhoto);
    file->addSeparator();
    QAction* exitAct = file->addAction("E&xit", this, &QWidget::close);
    exitAct->setShortcut(QKeySequence::Quit);
    QMenu* help = menuBar()->addMenu("&Help");
    help->addAction("&Data Structures Used", this, &MainWindow::onDataStructures);
    help->addAction("&About", this, &MainWindow::onAbout);
}

// ------------------------------------------------------------ persistence
void MainWindow::loadDataOnStartup() {
    if (!persistenceEnabled_) {
        categories_.seedDefaults();
        return;
    }

    QString dirErr;
    if (!paths::ensureDataDirectories(&dirErr)) {
        loadFailed_ = true;
        QMessageBox::critical(this, "Cafe Noir - Data Folder Error", dirErr);
        showMessage(dirErr, true);
        return;
    }

    const QString path = dataStorageFile();
    bool migratedFromLegacy = false;

    // Safe one-time migration from legacy Windows AppData without deleting or modifying old files
    if (!QFileInfo::exists(path)) {
        const QString legacyDir = paths::legacyAppDataDir();
        const QString legacyDb = legacyDir.isEmpty() ? QString() : QDir(legacyDir).filePath("cafenoir_data.cn");
        if (!legacyDb.isEmpty() && QFileInfo::exists(legacyDb)) {
            if (!QFile::copy(legacyDb, path)) {
                loadFailed_ = true;
                const QString msg = QString("Failed to migrate existing database from:\n%1\nto:\n%2")
                                        .arg(legacyDb, path);
                QMessageBox::critical(this, "Cafe Noir - Migration Error", msg);
                showMessage(msg, true);
                return;
            }
            const QString legacyPhoto = QDir(legacyDir).filePath("admin_photo.png");
            if (QFileInfo::exists(legacyPhoto) && !QFileInfo::exists(adminPhotoFile())) {
                QFile::copy(legacyPhoto, adminPhotoFile());
            }
            const QDir legacyImgDir(QDir(legacyDir).filePath("menu_images"));
            if (legacyImgDir.exists()) {
                for (const QFileInfo& fi : legacyImgDir.entryInfoList(QDir::Files)) {
                    const QString destImg = QDir(paths::menuImagesDir()).filePath(fi.fileName());
                    if (!QFileInfo::exists(destImg)) {
                        QFile::copy(fi.absoluteFilePath(), destImg);
                    }
                }
            }
            migratedFromLegacy = true;
        }
    }

    if (!QFileInfo::exists(path)) {
        categories_.seedDefaults();
        statusBar()->showMessage("Welcome to Cafe Noir. Add records or use File > Load Sample Data.");
        return;
    }

    try {
        cn::Storage::load(toStd(path), orders_, menu_, baristas_, inventory_, categories_, taxRate_);
        if (categories_.isEmpty()) categories_.seedDefaults();

        // Normalize migrated absolute menu_images paths to portable relative "menu_images/<file>"
        bool normalizedImages = false;
        menu_.traverseForward([&](const cn::MenuNode& m) {
            if (m.imagePath.empty()) return;
            const QString imgQ = toQ(m.imagePath);
            if (QFileInfo(imgQ).isAbsolute()) {
                const QString fileName = QFileInfo(imgQ).fileName();
                if (QFileInfo::exists(QDir(paths::menuImagesDir()).filePath(fileName))) {
                    menu_.setImage(m.name, toStd(QString("menu_images/%1").arg(fileName)));
                    normalizedImages = true;
                }
            }
        });
        if (migratedFromLegacy || normalizedImages) {
            saveData(false);
        }

        ordersTab_->resetForm();
        billingTab_->resetForm();
        loadAdminPhoto();
        statusBar()->showMessage(
            QString("%1Loaded %2 order(s), %3 menu item(s), %4 ingredient(s), %5 barista(s) from data/.")
                .arg(migratedFromLegacy ? "Migrated legacy AppData! " : "")
                .arg(orders_.count()).arg(menu_.count())
                .arg(inventory_.count()).arg(baristas_.count()),
            8000);
    } catch (const cn::DSError& e) {
        loadFailed_ = true;
        QMessageBox::critical(this, "Cafe Noir - Startup Load Error",
                              QString("Saved database could not be loaded:\n%1\n\nExisting data was preserved and will not be overwritten.")
                                  .arg(toQ(e.what())));
        showMessage(toQ(e.what()), true);
    }
}

bool MainWindow::saveData(bool showErrorDialog) {
    if (!persistenceEnabled_) return true;
    if (loadFailed_) return false;
    QString dirErr;
    if (!paths::ensureDataDirectories(&dirErr)) {
        showMessage("Auto-save failed: " + dirErr, true);
        if (showErrorDialog) {
            QMessageBox::warning(this, "Cafe Noir - Save Error", dirErr);
        }
        return false;
    }
    try {
        cn::Storage::save(toStd(dataStorageFile()), orders_, menu_, baristas_,
                          inventory_, categories_, taxRate_);
        return true;
    } catch (const cn::DSError& e) {
        showMessage("Auto-save failed: " + toQ(e.what()), true);
        if (showErrorDialog) {
            QMessageBox::warning(this, "Cafe Noir - Save Error", toQ(e.what()));
        }
        return false;
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveData(true);
    event->accept();
}

// ------------------------------------------------------------ admin photo
void MainWindow::loadAdminPhoto() {
    QPixmap photo;
    const QString path = adminPhotoFile();
    if (QFileInfo::exists(path)) photo.load(path);
    adminBtn_->setIcon(QIcon(circularAvatar(photo, 36)));
}

void MainWindow::onChangeAdminPhoto() {
    const QString file = QFileDialog::getOpenFileName(
        this, "Choose the admin photo", QString(), "Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)");
    if (file.isEmpty()) return;
    const QPixmap src(file);
    if (src.isNull()) {
        QMessageBox::warning(this, "Cafe Noir", "That file could not be opened as a picture.");
        return;
    }
    QPixmap square = src.scaled(256, 256, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    square = square.copy((square.width() - 256) / 2, (square.height() - 256) / 2, 256, 256);
    QDir().mkpath(QFileInfo(adminPhotoFile()).absolutePath());
    if (!square.save(adminPhotoFile(), "PNG")) {
        QMessageBox::warning(this, "Cafe Noir", "The photo could not be saved.");
        return;
    }
    loadAdminPhoto();
    showMessage("Admin photo updated.", false);
}

void MainWindow::onRemoveAdminPhoto() {
    QFile::remove(adminPhotoFile());
    loadAdminPhoto();
    showMessage("Admin photo removed.", false);
}

// ---------------------------------------------------------------- messages
void MainWindow::showMessage(const QString& text, bool isError) {
    // Non-blocking feedback in the status bar (avoids modal popups on minor validation/search misses).
    statusBar()->setStyleSheet(
        isError ? "QStatusBar { background: #fdecea; color: #b71c1c; border-top: 1px solid #f5c6cb; font-weight: bold; }"
                : "QStatusBar { background: #ffffff; color: #1b5e20; border-top: 1px solid #e8ddd1; font-weight: bold; }");
    statusBar()->showMessage(isError ? "Error: " + text : text, 12000);
}

void MainWindow::onDataChanged() {
    saveData();
    refreshAll();
}

void MainWindow::refreshAll() {
    dashboard_->refresh();
    ordersTab_->refresh();
    billingTab_->refresh();
    menuTab_->refresh();
    inventoryTab_->refresh();
    baristaTab_->refresh();
    reportsTab_->refresh();
    updateBell();
}

// red counter on the bell = active orders waiting to be served
void MainWindow::updateBell() {
    int waiting = 0;
    orders_.traverse([&](const cn::OrderNode& n) {
        if (n.status != cn::OrderStatus::Served && n.status != cn::OrderStatus::Cancelled)
            ++waiting;
    });
    bellBtn_->setIcon(QIcon(bellIcon(QColor("#5b3a29"), waiting, 26)));
}

// ----------------------------------------------------------- menu actions
void MainWindow::onLoadSample() { loadSampleData(true); }

void MainWindow::loadSampleData(bool askConfirmation) {
    const bool hasData = !orders_.isEmpty() || !menu_.isEmpty() ||
                         !baristas_.isEmpty() || !inventory_.isEmpty();
    if (askConfirmation && hasData) {
        const auto answer = QMessageBox::question(
            this, "Load sample data", "This will replace all current records. Continue?");
        if (answer != QMessageBox::Yes) return;
    }
    orders_.clear();
    menu_.clear();
    baristas_.clear();
    inventory_.clear();
    categories_.clear();
    try {
        categories_.insertEnd("Coffee");
        categories_.insertEnd("Snacks");
        categories_.insertEnd("Desserts");

        inventory_.insertEnd("Coffee Beans",    2000, "g",      300, 1.50);
        inventory_.insertEnd("Fresh Milk",      5000, "ml",     800, 0.20);
        inventory_.insertEnd("Cocoa Powder",     150, "g",      200, 2.00);   // low-stock alert example
        inventory_.insertEnd("Sugar",           1000, "g",      150, 0.15);
        inventory_.insertEnd("Butter Croissant",  20, "pieces",   5, 80.00);
        inventory_.insertEnd("Burger Buns",       30, "pieces",   8, 40.00);

        inventory_.restockLogs().addLog("Coffee Beans", 1000, std::time(nullptr) - 86400 * 2);

        // 6 sample menu items: 2 Coffee, 2 Snacks, 2 Desserts
        menu_.insertEnd("Cappuccino",        380, "menu_images/cappuccino.jpg",        "Coffee");
        menu_.setRecipeItem("Cappuccino", "Coffee Beans", 18);
        menu_.setRecipeItem("Cappuccino", "Fresh Milk", 150);

        menu_.insertEnd("Latte",             350, "menu_images/latte.jpg",             "Coffee");
        menu_.setRecipeItem("Latte", "Coffee Beans", 18);
        menu_.setRecipeItem("Latte", "Fresh Milk", 180);

        menu_.insertEnd("Classic Burger",    550, "menu_images/burger.jpg",            "Snacks");
        menu_.setRecipeItem("Classic Burger", "Burger Buns", 1);

        menu_.insertEnd("Crispy Fries",      250, "menu_images/fries.png",             "Snacks");

        menu_.insertEnd("Chocolate Brownie", 290, "menu_images/chocolate_brownie.png", "Desserts");
        menu_.setRecipeItem("Chocolate Brownie", "Cocoa Powder", 20);
        menu_.setRecipeItem("Chocolate Brownie", "Sugar", 15);

        menu_.insertEnd("Butter Croissant",  320, "menu_images/butter_croissant.jpg",  "Desserts");
        menu_.setRecipeItem("Butter Croissant", "Butter Croissant", 1);

        // 3 baristas
        baristas_.insertEnd("Ali",   "06:00", "14:00");
        baristas_.insertEnd("Sara",  "14:00", "22:00");
        baristas_.insertEnd("Hamza", "18:00", "02:00");

        // 2 sample orders
        const std::time_t now = std::time(nullptr);
        orders_.insertEnd(101, "Ayesha", "Latte",      baristas_.assign(), cn::OrderStatus::Served,    367.5, now - 2 * 3600, 1, false);
        orders_.setBilling(101, 350, 5.0, 17.5, 367.5);
        orders_.setPayment(101, cn::PaymentMethod::Card, cn::PaymentStatus::Paid, 367.5, 0.0);

        orders_.insertEnd(102, "Bilal",  "Cappuccino", baristas_.assign(), cn::OrderStatus::Preparing, 798.0, now - 1800,     2, false);
        orders_.setBilling(102, 760, 5.0, 38.0, 798.0);
        orders_.setPayment(102, cn::PaymentMethod::Cash, cn::PaymentStatus::Paid, 1000.0, 202.0);
    } catch (const cn::DSError& e) {
        QMessageBox::critical(this, "Cafe Noir", toQ(e.what()));
    }
    saveData();
    ordersTab_->resetForm();
    billingTab_->resetForm();
    refreshAll();
    statusBar()->showMessage("Sample data loaded.", 6000);
}

void MainWindow::onClearAll() {
    const auto answer = QMessageBox::question(
        this, "Clear all data", "Delete ALL orders, menu items, ingredients and baristas?");
    if (answer != QMessageBox::Yes) return;
    orders_.clear();
    menu_.clear();
    baristas_.clear();
    inventory_.clear();
    categories_.clear();
    categories_.seedDefaults();
    saveData();
    ordersTab_->resetForm();
    billingTab_->resetForm();
    refreshAll();
    showMessage("All data cleared.", false);
}

void MainWindow::onBackupData() {
    paths::ensureDataDirectories();
    const QString defaultName = QDir(paths::backupsDir()).filePath(
        QString("CafeNoir_Backup_%1.cn").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmm")));
    const QString file = QFileDialog::getSaveFileName(
        this, "Backup Cafe Noir Data", defaultName, "Cafe Noir Backup (*.cn);;All Files (*)");
    if (file.isEmpty()) return;
    try {
        cn::Storage::save(toStd(file), orders_, menu_, baristas_, inventory_, categories_, taxRate_);
        showMessage(QString("Backup saved to %1.").arg(QFileInfo(file).fileName()), false);
    } catch (const cn::DSError& e) {
        QMessageBox::warning(this, "Cafe Noir - Backup Failed", toQ(e.what()));
        showMessage("Backup failed: " + toQ(e.what()), true);
    }
}

void MainWindow::onRestoreBackup() {
    const bool hasData = !orders_.isEmpty() || !menu_.isEmpty() ||
                         !baristas_.isEmpty() || !inventory_.isEmpty();
    if (hasData) {
        const auto answer = QMessageBox::question(
            this, "Restore backup", "Restoring a backup will replace all current records. Continue?");
        if (answer != QMessageBox::Yes) return;
    }
    paths::ensureDataDirectories();
    const QString file = QFileDialog::getOpenFileName(
        this, "Restore Cafe Noir Backup", paths::backupsDir(), "Cafe Noir Backup (*.cn);;All Files (*)");
    if (file.isEmpty()) return;
    try {
        cn::Storage::load(toStd(file), orders_, menu_, baristas_, inventory_, categories_, taxRate_);
        if (categories_.isEmpty()) categories_.seedDefaults();
        loadFailed_ = false;
        saveData(true);
        ordersTab_->resetForm();
        billingTab_->resetForm();
        refreshAll();
        showMessage(QString("Restored %1 order(s), %2 menu item(s), %3 ingredient(s), %4 barista(s) from %5.")
                        .arg(orders_.count()).arg(menu_.count())
                        .arg(inventory_.count()).arg(baristas_.count())
                        .arg(QFileInfo(file).fileName()),
                    false);
    } catch (const cn::DSError& e) {
        QMessageBox::warning(this, "Cafe Noir - Restore Failed", toQ(e.what()));
        showMessage("Restore failed: " + toQ(e.what()), true);
    }
}

void MainWindow::onAbout() {
    QMessageBox::about(this, "About Cafe Noir",
        "<b>Cafe Noir</b><br>Coffee Shop Management System<br><br>"
        "Data Structures - Assignment 2<br>"
        "Orders: singly linked list<br>Menu: doubly linked list<br>"
        "Barista rotation: circular linked list<br><br>"
        "All lists are hand-written (no STL containers).");
}

void MainWindow::onDataStructures() {
    QMessageBox box(this);
    box.setWindowTitle("Data structures used");
    box.setTextFormat(Qt::RichText);
    box.setText(
        "<p><b>Customer Orders &rarr; Singly Linked List</b><br>"
        "Every order node has one <i>next</i> pointer. Orders can be inserted at the front, "
        "at the end or at a position, and deleted from the front, the end or by ID. "
        "<i>Serve Next</i> marks the first unserved order as Served and keeps it, so it still "
        "counts in revenue and sales.</p>"
        "<p><b>Coffee Menu &rarr; Doubly Linked List</b><br>"
        "Each menu node has <i>next</i> and <i>prev</i> pointers and the list keeps both a "
        "front and an end pointer, so the menu can be shown forward and backward and the "
        "last item can be removed without walking the whole list.</p>"
        "<p><b>Barista Rotation &rarr; Circular Linked List</b><br>"
        "The last barista points back to the first. A <i>duty</i> pointer marks whose turn it "
        "is; <i>assign()</i> returns that barista and moves the turn forward.</p>"
        "<p><b>How they work together</b><br>"
        "Placing an order: (1) the coffee must exist in the menu list, (2) every input is "
        "validated, (3) the barista on duty is taken from the circular list, (4) the order "
        "node is inserted into the order list. The rotation only advances if the order is "
        "valid.</p>"
        "<p><b>Dashboard</b><br>"
        "Cards, charts, recent orders and top sellers are calculated by walking the lists "
        "(<i>traverse</i>); nothing is copied into a vector.</p>");
    box.exec();
}

void MainWindow::setAuthenticatedUser(const QString& username) {
    QString display = username.trimmed();
    if (!display.isEmpty()) {
        display[0] = display[0].toUpper();
    } else {
        display = QStringLiteral("Admin");
    }
    adminBtn_->setText(display);
}

void MainWindow::onLogout() {
    const auto answer = QMessageBox::question(
        this, "Logout", "Log out of Cafe Noir and lock the dashboard?");
    if (answer != QMessageBox::Yes) return;

    saveData(true);
    hide();

    // Keep the event loop alive while MainWindow is hidden and LoginDialog is shown.
    QApplication::setQuitOnLastWindowClosed(false);
    LoginDialog login;
    const int result = login.exec();
    QApplication::setQuitOnLastWindowClosed(true);

    if (result == QDialog::Accepted) {
        setAuthenticatedUser(login.username());
        setPage(PageDashboard);
        show();
        raise();
        activateWindow();
        showMessage(QString("Signed in as %1.").arg(adminBtn_->text()), false);
    } else {
        QApplication::quit();
    }
}

// ------------------------------------------------------------- screenshots
bool MainWindow::saveScreenshots(const QString& directory) {
    if (!QDir().mkpath(directory)) return false;
    loadSampleData(false);
    resize(1240, 800);
    show();
    const char* names[] = {"01_dashboard", "02_menu", "03_orders", "04_billing", "05_inventory", "06_baristas", "07_reports"};
    bool allSaved = true;
    for (int i = 0; i < pages_->count() && i < 7; ++i) {
        setPage(i);
        QApplication::processEvents();
        QApplication::processEvents();
        const QString file = QDir(directory).filePath(QString("%1.png").arg(names[i]));
        allSaved = grab().save(file) && allSaved;
    }

    // Also capture all 5 report views on the Reports page
    setPage(PageReports);
    const char* reportNames[] = {
        "07_report_1_sales",
        "07_report_2_products",
        "07_report_3_revenue",
        "07_report_4_inventory",
        "07_report_5_baristas"
    };
    for (int r = 0; r < 5; ++r) {
        reportsTab_->setSelectedReportIndex(r);
        QApplication::processEvents();
        QApplication::processEvents();
        const QString file = QDir(directory).filePath(QString("%1.png").arg(reportNames[r]));
        allSaved = grab().save(file) && allSaved;
    }
    return allSaved;
}

// ------------------------------------------------------------------- theme
void MainWindow::applyTheme() {
    setStyleSheet(R"(
        QWidget                       { font-family: "Segoe UI", "Helvetica Neue", Arial, sans-serif;
                                        font-size: 13px; color: #2c1b12; }
        QMainWindow, QDialog          { background: #faf6f0; color: #2c1b12; }
        QMessageBox                   { background: #fffdf9; color: #2c1b12; }
        QWidget#content, QWidget#dashPage { background: #faf6f0; }
        QScrollArea                   { background: #faf6f0; border: none; }
        QScrollArea > QWidget         { background: #faf6f0; }
        QScrollArea > QWidget > QWidget { background: #faf6f0; }
        QAbstractScrollArea::corner   { background: #faf6f0; border: none; }
        QSplitter                     { background: #faf6f0; }
        QSplitter::handle             { background: #e6d8c8; border-radius: 3px; }
        QSplitter::handle:hover       { background: #c98a4b; }
        QListWidget                   { background: #fffdf9; color: #2c1b12; border: 1px solid #decbb7;
                                        border-radius: 8px; outline: 0; }
        QListWidget::item             { padding: 6px 10px; color: #2c1b12; }
        QListWidget::item:selected    { background: #f0d9bd; color: #2c1b12; font-weight: bold; }
        QLabel                        { background: transparent; color: #2c1b12; }

        /* ---- dark espresso sidebar */
        QWidget#sidebar               { background: #2c1d15; border-right: 1px solid #21150f; }
        QLabel#logoText               { color: #fff6ea; font-family: Georgia, "Times New Roman", serif;
                                        font-size: 25px; font-weight: bold; }
        QLabel#tagline                { color: #c4a990; font-size: 10px; }
        QPushButton#navBtn            { background: transparent; color: #e6d5c3; text-align: left;
                                        padding: 10px 14px; border-radius: 8px; font-size: 13px;
                                        font-weight: 600; }
        QPushButton#navBtn:hover      { background: #3b281e; color: #fff6ea; }
        QPushButton#navBtn:checked    { background: #c98a4b; color: #24160e; }

        /* ---- top bar */
        QWidget#topbar                { background: #fffdf9; border-bottom: 1px solid #e6d8c8; }
        QLabel#pageTitle              { font-family: Georgia, "Times New Roman", serif; font-size: 18px;
                                        font-weight: bold; color: #2c1b12; }
        QToolButton#iconBtn           { background: transparent; border: none; border-radius: 8px; padding: 6px; }
        QToolButton#iconBtn:hover     { background: #f2e8dc; }
        QToolButton#adminBtn          { background: transparent; border: none; border-radius: 8px;
                                        padding: 4px 10px; font-weight: 600; color: #2c1b12; }
        QToolButton#adminBtn:hover    { background: #f2e8dc; }
        QToolButton#adminBtn::menu-indicator { subcontrol-position: right center; subcontrol-origin: padding; right: 2px; }

        QMenuBar                      { background: #fffdf9; color: #2c1b12; border-bottom: 1px solid #e6d8c8; }
        QMenuBar::item                { padding: 5px 10px; background: transparent; }
        QMenuBar::item:selected       { background: #f2e8dc; border-radius: 4px; }
        QMenu                         { background: #fffdf9; color: #2c1b12; border: 1px solid #decbb7; padding: 5px; border-radius: 8px; }
        QMenu::item                   { padding: 7px 22px; border-radius: 5px; color: #2c1b12; }
        QMenu::item:selected          { background: #f0d9bd; color: #2c1b12; }
        QMenu::separator              { height: 1px; background: #e6d8c8; margin: 4px 8px; }
        QToolTip                      { background: #2c1d15; color: #fff6ea; border: none; padding: 5px; }

        /* ---- forms & section cards */
        QGroupBox                     { background: #fffdf9; border: 1px solid #e6d8c8; border-radius: 10px;
                                        margin-top: 2px; padding: 28px 12px 12px 12px; font-weight: bold; }
        QGroupBox::title              { subcontrol-origin: border; subcontrol-position: top left;
                                        left: 14px; top: 8px; padding: 0px;
                                        color: #2c1b12; font-family: Georgia, "Times New Roman", serif;
                                        font-size: 14px; font-weight: bold; background: transparent; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QTimeEdit {
                                        background: #ffffff; border: 1px solid #decbb7; border-radius: 6px;
                                        padding: 5px 8px; min-height: 20px; color: #2c1b12;
                                        selection-background-color: #c98a4b; selection-color: #ffffff; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QTimeEdit:focus { border: 2px solid #c98a4b; }
        QLineEdit:read-only           { background: #faf5ee; color: #6b5a4d; }
        QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled, QTimeEdit:disabled { background: #efe7de; color: #9b8b7e; }
        QComboBox QAbstractItemView   { background: #fffdf9; color: #2c1b12; border: 1px solid #decbb7;
                                        selection-background-color: #f0d9bd; selection-color: #2c1b12; outline: 0; }
        QPushButton                   { background: #6b4423; color: #fff8f0; border: none;
                                        border-radius: 6px; padding: 8px 14px; font-weight: 600; }
        QPushButton:hover             { background: #7d512b; }
        QPushButton:pressed           { background: #523319; }
        QPushButton#secondaryBtn, QPushButton#actionsBtn {
                                        background: #f2e8dc; color: #382317; border: 1px solid #decbb7; }
        QPushButton#secondaryBtn:hover, QPushButton#actionsBtn:hover {
                                        background: #ead9c5; border-color: #c98a4b; }
        QPushButton#actionsBtn::menu-indicator { subcontrol-origin: padding; subcontrol-position: right center; right: 8px; }
        QPushButton#dangerBtn         { background: #a8402f; color: #fff8f0; }
        QPushButton#dangerBtn:hover   { background: #c24f3c; }
        QToolButton#rowActionBtn      { background: #f2e8dc; color: #382317; border: 1px solid #decbb7;
                                        border-radius: 6px; padding: 2px 8px; font-weight: bold; font-size: 14px; }
        QToolButton#rowActionBtn:hover { background: #e6cfb3; border-color: #c98a4b; }
        QToolButton#rowActionBtn::menu-indicator { image: none; width: 0px; }

        /* ---- tables */
        QTableWidget                  { background: #fffdf9; alternate-background-color: #faf3ea;
                                        border: 1px solid #e6d8c8; border-radius: 8px; color: #2c1b12;
                                        selection-background-color: #f0d9bd; selection-color: #2c1b12; }
        QTableWidget::item            { padding: 4px; }
        QHeaderView::section          { background: #2c1d15; color: #f5dec2; padding: 9px;
                                        border: none; font-weight: 600; }
        QTableCornerButton::section   { background: #2c1d15; border: none; }

        /* ---- dashboard & cards */
        QFrame#card, QFrame#kpi       { background: #faf3ea; border: 1px solid #e6d8c8; border-radius: 12px; }
        QLabel#kpiTitle               { color: #7a604e; font-size: 11px; font-weight: 600; }
        QLabel#kpiValue               { color: #2c1b12; font-family: Georgia, "Times New Roman", serif;
                                        font-size: 20px; font-weight: bold; }
        QLabel#kpiChange              { font-size: 11px; font-weight: bold; color: #7a604e; }
        QLabel#kpiChange[trend="up"]   { color: #2e8b3d; }
        QLabel#kpiChange[trend="down"] { color: #c0392b; }
        QLabel#cardHeading            { color: #2c1b12; font-family: Georgia, "Times New Roman", serif;
                                        font-size: 14px; font-weight: bold; }
        QPushButton#linkBtn           { background: transparent; color: #9c6234; padding: 2px 4px;
                                        font-size: 12px; font-weight: 600; border-radius: 4px; }
        QPushButton#linkBtn:hover     { background: transparent; color: #523319; }
        QWidget#listRow               { border-bottom: 1px solid #ebe0d2; }
        QLabel#rowName                { font-weight: 600; color: #2c1b12; }
        QLabel#rowSub                 { color: #7a604e; font-size: 11px; }
        QLabel#pill                   { border-radius: 10px; padding: 3px 10px; font-size: 11px;
                                        font-weight: bold; background: #e8ddd1; color: #5b3a29; }
        QLabel#pill[status="Pending"]   { background: #f3c77f; color: #5a3b0a; }
        QLabel#pill[status="Preparing"] { background: #ead7b9; color: #5b3a29; }
        QLabel#pill[status="Ready"]     { background: #2b7a78; color: #ffffff; }
        QLabel#pill[status="Served"]    { background: #4f9a4a; color: #ffffff; }
        QLabel#pill[status="Cancelled"] { background: #e7b4af; color: #7d1d16; }
        QProgressBar#topBar           { background: #e8dccb; border: none; border-radius: 3px; }
        QProgressBar#topBar::chunk    { border-radius: 3px; background: #c98a4b; }
        QLabel#emptyNote              { color: #8c7866; padding: 14px; }
        QLabel#heroTitle              { color: #2c1b12; font-family: Georgia, "Times New Roman", serif;
                                        font-size: 22px; font-weight: bold; }
        QLabel#heroSub                { color: #634d3e; font-size: 13px; }
        QLabel#datePill               { background: #fffdf9; border: 1px solid #decbb7;
                                        border-radius: 9px; padding: 3px 10px; color: #5b3a29; font-size: 12px; }
        QLabel#promoTitle             { color: #6b4423; font-family: "Brush Script MT", "Segoe Script", Georgia, serif;
                                        font-style: italic; font-size: 30px; }
        QPushButton#pillBtn           { background: #6b4423; color: #fff8f0; border-radius: 12px;
                                        padding: 5px 14px; font-weight: 600; font-size: 12px; }
        QPushButton#pillBtn:hover     { background: #7d512b; }
        QComboBox#smallCombo          { background: #fffdf9; border: 1px solid #decbb7; border-radius: 8px;
                                        padding: 4px 10px; min-height: 18px; font-size: 12px; color: #5b3a29; }

        QStatusBar                    { background: #fffdf9; border-top: 1px solid #e6d8c8; color: #634d3e; }
        QScrollBar:vertical           { background: transparent; width: 11px; margin: 2px; }
        QScrollBar::handle:vertical   { background: #cdb9a5; border-radius: 4px; min-height: 28px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar:horizontal         { background: transparent; height: 11px; margin: 2px; }
        QScrollBar::handle:horizontal { background: #cdb9a5; border-radius: 4px; min-width: 28px; }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
    )");
}

} // namespace gui
