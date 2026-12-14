#include "MenuTab.h"
#include "AppPaths.h"
#include "GuiCommon.h"
#include "datastructures/StringUtil.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cmath>

namespace gui {

namespace {
enum Column { ColNo = 0, ColImage, ColName, ColCategory, ColPrice, ColRecipe, ColActions };
const int kThumb = 52;
enum Location { AtFront = 0, AtEnd = 1, AtPosition = 2 };

QString menuImagesDir() {
    return paths::menuImagesDir();
}

QString persistMenuImage(const QString& srcPath) {
    const QString trimmed = srcPath.trimmed();
    if (trimmed.isEmpty()) return QString();

    const QString storeDir = menuImagesDir();
    const QString resolved = paths::resolveMenuImagePath(trimmed);
    const QFileInfo srcInfo(resolved);
    if (srcInfo.exists() &&
        QDir(srcInfo.absolutePath()).absolutePath() == QDir(storeDir).absolutePath()) {
        return QString("menu_images/%1").arg(srcInfo.fileName());
    }

    const QPixmap src(resolved);
    if (src.isNull()) return trimmed;
    if (!QDir().mkpath(storeDir)) return trimmed;

    const QPixmap scaled = (src.width() > 512 || src.height() > 512)
        ? src.scaled(512, 512, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        : src;
    const QString fileName = QString("item_%1_%2.png")
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(uint(qHash(trimmed)), 0, 16);
    const QString dest = QDir(storeDir).filePath(fileName);
    return scaled.save(dest, "PNG") ? QString("menu_images/%1").arg(fileName) : trimmed;
}

QString formatNum(double v) {
    return QString::number(v, 'f', (v == std::floor(v)) ? 0 : 2);
}

// Modal dialog for managing Menu Categories (Add, Rename, Delete).
class CategoryManagerDialog : public QDialog {
public:
    CategoryManagerDialog(cn::CategoryList& categories, cn::MenuList& menu, QWidget* parent)
        : QDialog(parent), categories_(categories), menu_(menu), changed_(false) {
        setObjectName("categoryDialog");
        setWindowTitle("Manage Menu Categories");
        setMinimumSize(440, 380);

        setStyleSheet(R"(
            QDialog#categoryDialog {
                background-color: #f4efe9;
                color: #2d1f17;
            }
            QDialog#categoryDialog QLabel {
                color: #2d1f17;
                background: transparent;
                font-weight: 600;
            }
            QDialog#categoryDialog QListWidget {
                background-color: #ffffff;
                color: #2d1f17;
                border: 1px solid #d9cbbb;
                border-radius: 8px;
                padding: 4px;
                outline: 0;
            }
            QDialog#categoryDialog QListWidget::item {
                padding: 8px 10px;
                border-radius: 5px;
                color: #2d1f17;
            }
            QDialog#categoryDialog QListWidget::item:hover {
                background-color: #faf3ea;
                color: #2d1f17;
            }
            QDialog#categoryDialog QListWidget::item:selected {
                background-color: #e6c79d;
                color: #2d1f17;
                font-weight: bold;
            }
            QDialog#categoryDialog QLineEdit {
                background-color: #ffffff;
                color: #2d1f17;
                border: 1px solid #d9cbbb;
                border-radius: 6px;
                padding: 6px 10px;
            }
            QDialog#categoryDialog QLineEdit:focus {
                border: 2px solid #c98a4b;
            }
            QDialog#categoryDialog QPushButton {
                background-color: #5b3a29;
                color: #fff8f0;
                border: none;
                border-radius: 6px;
                padding: 8px 14px;
                font-weight: bold;
            }
            QDialog#categoryDialog QPushButton:hover {
                background-color: #7a4f37;
            }
            QDialog#categoryDialog QPushButton#dangerBtn {
                background-color: #a8402f;
                color: #fff8f0;
            }
            QDialog#categoryDialog QPushButton#dangerBtn:hover {
                background-color: #c24f3c;
            }
        )");

        auto* root = new QVBoxLayout(this);
        list_ = new QListWidget;
        root->addWidget(list_, 1);

        auto* inputRow = new QHBoxLayout;
        edit_ = new QLineEdit;
        edit_->setPlaceholderText("Category name");
        inputRow->addWidget(new QLabel("Category:"));
        inputRow->addWidget(edit_, 1);
        root->addLayout(inputRow);

        auto* btnRow = new QHBoxLayout;
        auto* addBtn = new QPushButton("Add");
        auto* renBtn = new QPushButton("Rename Selected");
        auto* delBtn = new QPushButton("Delete Selected");
        delBtn->setObjectName("dangerBtn");
        auto* closeBtn = new QPushButton("Close");
        btnRow->addWidget(addBtn);
        btnRow->addWidget(renBtn);
        btnRow->addWidget(delBtn);
        btnRow->addWidget(closeBtn);
        root->addLayout(btnRow);

        connect(list_, &QListWidget::currentTextChanged, this, [this](const QString& t) {
            if (!t.isEmpty()) edit_->setText(t);
        });
        connect(addBtn,   &QPushButton::clicked, this, &CategoryManagerDialog::onAdd);
        connect(renBtn,   &QPushButton::clicked, this, &CategoryManagerDialog::onRename);
        connect(delBtn,   &QPushButton::clicked, this, &CategoryManagerDialog::onDelete);
        connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

        reload();
    }

    bool modified() const { return changed_; }

private:
    cn::CategoryList& categories_;
    cn::MenuList&     menu_;
    QListWidget*      list_;
    QLineEdit*        edit_;
    bool              changed_;

    void reload() {
        list_->clear();
        categories_.traverse([&](const cn::CategoryNode& c) {
            list_->addItem(toQ(c.name));
        });
    }

    void onAdd() {
        try {
            categories_.insertEnd(edit_->text().toStdString());
            changed_ = true;
            edit_->clear();
            reload();
        } catch (const cn::DSError& e) {
            QMessageBox::warning(this, "Category", toQ(e.what()));
        }
    }

    void onRename() {
        auto* cur = list_->currentItem();
        if (cur == nullptr) {
            QMessageBox::information(this, "Category", "Select a category to rename.");
            return;
        }
        const std::string oldName = cur->text().toStdString();
        const std::string newName = edit_->text().toStdString();
        try {
            categories_.update(oldName, newName);
            menu_.renameCategory(oldName, newName);
            changed_ = true;
            reload();
        } catch (const cn::DSError& e) {
            QMessageBox::warning(this, "Category", toQ(e.what()));
        }
    }

    void onDelete() {
        auto* cur = list_->currentItem();
        if (cur == nullptr) {
            QMessageBox::information(this, "Category", "Select a category to delete.");
            return;
        }
        if (categories_.count() <= 1) {
            QMessageBox::warning(this, "Category", "At least one category must remain.");
            return;
        }
        const std::string target = cur->text().toStdString();
        const int inUse = menu_.countByCategory(target);

        // Pick a fallback category for any existing menu items if confirmed.
        std::string fallback;
        categories_.traverse([&](const cn::CategoryNode& c) {
            if (fallback.empty() && !cn::util::equalsIgnoreCase(c.name, target))
                fallback = c.name;
        });

        QString prompt = QString("Delete category '%1'?").arg(toQ(target));
        if (inUse > 0) {
            prompt += QString("\n%1 menu item(s) will be moved to '%2'.")
                          .arg(inUse).arg(toQ(fallback));
        }
        if (QMessageBox::question(this, "Delete Category", prompt) != QMessageBox::Yes) return;

        try {
            if (inUse > 0 && !fallback.empty()) {
                menu_.renameCategory(target, fallback);
            }
            categories_.deleteByName(target);
            changed_ = true;
            edit_->clear();
            reload();
        } catch (const cn::DSError& e) {
            QMessageBox::warning(this, "Category", toQ(e.what()));
        }
    }
};

} // namespace

MenuTab::MenuTab(cn::MenuList& menu, cn::OrderList& orders,
                 cn::CategoryList& categories, cn::InventoryList& inventory, QWidget* parent)
    : QWidget(parent), menu_(menu), orders_(orders),
      categories_(categories), inventory_(inventory) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 8, 10, 8);
    root->setSpacing(6);

    auto* formBox = new QGroupBox("Menu Item", this);
    auto* grid = new QGridLayout(formBox);
    grid->setContentsMargins(10, 8, 10, 6);
    grid->setVerticalSpacing(4);
    grid->setHorizontalSpacing(8);

    nameEdit_ = new QLineEdit;
    nameEdit_->setPlaceholderText("Coffee / item name");
    priceEdit_ = new QLineEdit;
    priceEdit_->setPlaceholderText("e.g. 350.00");
    categoryBox_ = new QComboBox;
    auto* manageCatsBtn = new QPushButton("Categories...");
    locationBox_ = new QComboBox;
    locationBox_->addItems({"Front", "End", "Position"});
    locationBox_->setCurrentIndex(AtEnd);
    positionLabel_ = new QLabel("Position:");
    positionSpin_ = new QSpinBox;
    positionSpin_->setRange(1, 99999);
    positionLabel_->setVisible(false);
    positionSpin_->setVisible(false);

    auto* catRow = new QHBoxLayout;
    catRow->setSpacing(4);
    catRow->addWidget(categoryBox_, 1);
    catRow->addWidget(manageCatsBtn);

    grid->addWidget(new QLabel("Item name:"),   0, 0); grid->addWidget(nameEdit_,     0, 1);
    grid->addWidget(new QLabel("Price:"),       0, 2); grid->addWidget(priceEdit_,    0, 3);
    grid->addWidget(new QLabel("Category:"),    1, 0); grid->addLayout(catRow,        1, 1);
    grid->addWidget(new QLabel("Insert at:"),   1, 2); grid->addWidget(locationBox_,  1, 3);
    grid->addWidget(positionLabel_,             2, 0); grid->addWidget(positionSpin_, 2, 1);

    imageEdit_ = new QLineEdit;
    imageEdit_->setPlaceholderText("Optional - choose a picture of this item");
    imageEdit_->setReadOnly(true);
    auto* browseBtn = new QPushButton("Browse...");
    auto* removeBtn = new QPushButton("Remove");
    removeBtn->setObjectName("dangerBtn");
    connect(browseBtn, &QPushButton::clicked, this, &MenuTab::onBrowseImage);
    connect(removeBtn, &QPushButton::clicked, this, &MenuTab::onRemoveImage);
    auto* imageRow = new QHBoxLayout;
    imageRow->setSpacing(4);
    imageRow->addWidget(imageEdit_, 1);
    imageRow->addWidget(browseBtn);
    imageRow->addWidget(removeBtn);
    grid->addWidget(new QLabel("Picture:"), 2, 2); grid->addLayout(imageRow, 2, 3);

    preview_ = new QLabel;
    preview_->setFixedSize(64, 64);
    preview_->setAlignment(Qt::AlignCenter);
    grid->addWidget(preview_, 0, 4, 3, 1, Qt::AlignCenter);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    formBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    root->addWidget(formBox);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);

    auto* addBtn = new QPushButton("Add Item");
    connect(addBtn, &QPushButton::clicked, this, &MenuTab::onAdd);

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
        const int maxPos = menu_.count() + 1;
        const int pos = QInputDialog::getInt(
            this, "Insert Menu Item at Position",
            QString("Position (1 to %1):").arg(maxPos),
            1, 1, maxPos, 1, &okPos);
        if (!okPos) return;
        locationBox_->setCurrentIndex(AtPosition);
        positionSpin_->setValue(pos);
        onAdd();
    });

    auto* deleteMenu = actionsMenu->addMenu("Delete");
    connect(deleteMenu->addAction("Delete from Front"),    &QAction::triggered, this, &MenuTab::onDeleteFront);
    connect(deleteMenu->addAction("Delete from End"),      &QAction::triggered, this, &MenuTab::onDeleteEnd);
    connect(deleteMenu->addAction("Delete at Position..."),&QAction::triggered, this, &MenuTab::onDeleteAtPosition);
    connect(deleteMenu->addAction("Delete Selected Record"),&QAction::triggered, this, &MenuTab::onDeleteByName);

    actionsMenu->addSeparator();
    connect(actionsMenu->addAction("Update Selected Record"), &QAction::triggered, this, &MenuTab::onUpdate);
    connect(actionsMenu->addAction("Search Record"),          &QAction::triggered, this, &MenuTab::onSearch);
    connect(actionsMenu->addAction("Display / View All"),     &QAction::triggered, this, &MenuTab::onShowAll);
    actionsMenu->addSeparator();
    connect(actionsMenu->addAction("Manage Categories..."),   &QAction::triggered, this, &MenuTab::onManageCategories);
    actionsBtn->setMenu(actionsMenu);

    auto* clearBtn = new QPushButton("Clear");
    clearBtn->setObjectName("secondaryBtn");
    connect(clearBtn, &QPushButton::clicked, this, &MenuTab::onClear);

    buttons->addWidget(addBtn);
    buttons->addWidget(actionsBtn);
    buttons->addWidget(clearBtn);
    buttons->addStretch(1);
    root->addLayout(buttons);

    auto* searchRow = new QHBoxLayout;
    searchRow->setSpacing(6);
    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText("Item name");
    searchEdit_->setMaximumWidth(180);
    auto* searchBtn = new QPushButton("Search");
    filterCatBox_ = new QComboBox;
    viewBox_ = new QComboBox;
    viewBox_->addItems({"Forward", "Backward"});
    auto* showBtn = new QPushButton("Show All");
    connect(searchBtn,    &QPushButton::clicked, this, &MenuTab::onSearch);
    connect(showBtn,      &QPushButton::clicked, this, &MenuTab::onShowAll);
    connect(searchEdit_,  &QLineEdit::returnPressed, this, &MenuTab::onSearch);
    connect(viewBox_,     QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { fillTable(); });
    connect(filterCatBox_,QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { fillTable(); });
    searchRow->addWidget(new QLabel("Search:"));
    searchRow->addWidget(searchEdit_);
    searchRow->addWidget(searchBtn);
    searchRow->addSpacing(8);
    searchRow->addWidget(new QLabel("Category:"));
    searchRow->addWidget(filterCatBox_);
    searchRow->addSpacing(8);
    searchRow->addWidget(new QLabel("View:"));
    searchRow->addWidget(viewBox_);
    searchRow->addWidget(showBtn);
    searchRow->addStretch(1);
    root->addLayout(searchRow);

    // ---- Side-by-side responsive layout: Menu Items (left) + Recipe Ingredients (right)
    contentSplitter_ = new QSplitter(Qt::Horizontal, this);
    contentSplitter_->setChildrenCollapsible(false);
    contentSplitter_->setHandleWidth(8);

    auto* menuBox = new QGroupBox("Menu Items", this);
    auto* menuLay = new QVBoxLayout(menuBox);
    menuLay->setContentsMargins(8, 8, 8, 8);
    table_ = makeTable({"No.", "Picture", "Item", "Category", "Price", "Recipe", ""}, this);
    table_->setIconSize(QSize(kThumb, kThumb));
    table_->verticalHeader()->setDefaultSectionSize(kThumb + 12);
    table_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    table_->horizontalHeader()->setSectionResizeMode(ColNo,       QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColImage,    QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColCategory, QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColPrice,    QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColRecipe,   QHeaderView::Fixed);
    table_->horizontalHeader()->setSectionResizeMode(ColActions,  QHeaderView::Fixed);
    table_->setColumnWidth(ColNo,       44);
    table_->setColumnWidth(ColImage,    66);
    table_->setColumnWidth(ColCategory, 96);
    table_->setColumnWidth(ColPrice,    82);
    table_->setColumnWidth(ColRecipe,   88);
    table_->setColumnWidth(ColActions,  44);
    menuLay->addWidget(table_, 1);

    // ---- recipe editor for selected menu item (right side)
    auto* recipeBox = new QGroupBox("Recipe Ingredients", this);
    auto* recLay = new QVBoxLayout(recipeBox);
    recLay->setContentsMargins(8, 8, 8, 8);
    recLay->setSpacing(6);

    recipeTitle_ = new QLabel("Select a menu item on the left to view or edit its recipe.");
    recipeTitle_->setObjectName("rowName");
    recipeTitle_->setWordWrap(true);
    recLay->addWidget(recipeTitle_);

    auto* recInputs = new QHBoxLayout;
    recInputs->setSpacing(6);
    recipeIngBox_ = new QComboBox;
    recipeIngBox_->setMinimumWidth(120);
    recipeAmtEdit_ = new QLineEdit;
    recipeAmtEdit_->setPlaceholderText("Qty / unit");
    recipeAmtEdit_->setMaximumWidth(100);
    recInputs->addWidget(new QLabel("Ingredient:"));
    recInputs->addWidget(recipeIngBox_, 1);
    recInputs->addWidget(recipeAmtEdit_);
    recLay->addLayout(recInputs);

    auto* recBtns = new QHBoxLayout;
    recBtns->setSpacing(6);
    auto* saveIngBtn = new QPushButton("Save Ingredient");
    auto* remIngBtn  = new QPushButton("Remove Ingredient");
    remIngBtn->setObjectName("dangerBtn");
    recBtns->addWidget(saveIngBtn, 1);
    recBtns->addWidget(remIngBtn, 1);
    recLay->addLayout(recBtns);

    recipeTable_ = makeTable({"Ingredient", "Qty / Unit", "Unit", "Available Stock"}, this);
    recipeTable_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    recLay->addWidget(recipeTable_, 1);

    contentSplitter_->addWidget(menuBox);
    contentSplitter_->addWidget(recipeBox);
    contentSplitter_->setStretchFactor(0, 3);
    contentSplitter_->setStretchFactor(1, 2);
    root->addWidget(contentSplitter_, 1);

    connect(manageCatsBtn, &QPushButton::clicked, this, &MenuTab::onManageCategories);
    connect(saveIngBtn,    &QPushButton::clicked, this, &MenuTab::onSaveRecipeItem);
    connect(remIngBtn,     &QPushButton::clicked, this, &MenuTab::onRemoveRecipeItem);
    connect(nameEdit_,     &QLineEdit::textChanged, this, [this](const QString&) { updatePreview(); });
    connect(table_,        &QTableWidget::itemSelectionChanged, this, &MenuTab::onRowSelected);
    connect(recipeTable_,  &QTableWidget::itemSelectionChanged, this, &MenuTab::onRecipeRowSelected);
    connect(locationBox_,  QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MenuTab::onLocationChanged);

    updatePreview();
    refresh();
}

void MenuTab::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (contentSplitter_) {
        const Qt::Orientation target = (width() < 760) ? Qt::Vertical : Qt::Horizontal;
        if (contentSplitter_->orientation() != target) {
            contentSplitter_->setOrientation(target);
        }
    }
}

void MenuTab::refresh() {
    fillCategoryBoxes();
    fillInventoryBox();
    fillTable();
    fillRecipeTable();
}

void MenuTab::fillCategoryBoxes() {
    const QString keepForm   = categoryBox_->currentText();
    const QString keepFilter = filterCatBox_->currentText();

    QSignalBlocker b1(categoryBox_);
    QSignalBlocker b2(filterCatBox_);
    categoryBox_->clear();
    filterCatBox_->clear();
    filterCatBox_->addItem("All Categories");

    categories_.traverse([&](const cn::CategoryNode& c) {
        const QString qname = toQ(c.name);
        categoryBox_->addItem(qname);
        filterCatBox_->addItem(qname);
    });
    if (categoryBox_->count() == 0) categoryBox_->addItem("Coffee");

    const int i1 = categoryBox_->findText(keepForm);
    if (i1 >= 0) categoryBox_->setCurrentIndex(i1);
    const int i2 = filterCatBox_->findText(keepFilter);
    if (i2 >= 0) filterCatBox_->setCurrentIndex(i2);
}

void MenuTab::fillInventoryBox() {
    const QString keepIng = recipeIngBox_->currentData().toString();
    QSignalBlocker block(recipeIngBox_);
    recipeIngBox_->clear();
    inventory_.traverseForward([&](const cn::IngredientNode& ing) {
        recipeIngBox_->addItem(
            QString("%1 (%2)").arg(toQ(ing.name), toQ(ing.unit)),
            toQ(ing.name));
    });
    const int idx = recipeIngBox_->findData(keepIng);
    if (idx >= 0) recipeIngBox_->setCurrentIndex(idx);
}

void MenuTab::putRow(int row, int position, const cn::MenuNode& n) {
    setCell(table_, row, ColNo, QString::number(position));
    QTableWidgetItem* pic = setCell(table_, row, ColImage, QString());
    pic->setIcon(QIcon(menuThumb(toQ(n.name), toQ(n.imagePath), kThumb)));
    pic->setData(Qt::UserRole, toQ(n.imagePath));
    setCell(table_, row, ColName,     toQ(n.name));
    setCell(table_, row, ColCategory, toQ(n.category));
    setCell(table_, row, ColPrice,    QString::number(n.price, 'f', 2));
    const int rc = menu_.recipeCount(n.name);
    setCell(table_, row, ColRecipe, rc > 0 ? QString("%1 item(s)").arg(rc) : QString("None"));

    const QString itemName = toQ(n.name);
    auto* rowMenu = new QMenu(table_);
    connect(rowMenu->addAction("Edit / Load"), &QAction::triggered, this, [this, itemName]() {
        for (int r = 0; r < table_->rowCount(); ++r) {
            if (table_->item(r, ColName) && table_->item(r, ColName)->text() == itemName) {
                table_->selectRow(r);
                onRowSelected();
                nameEdit_->setFocus();
                break;
            }
        }
    });
    connect(rowMenu->addAction("Delete Item"), &QAction::triggered, this, [this, itemName]() {
        nameEdit_->setText(itemName);
        onDeleteByName();
    });
    table_->setCellWidget(row, ColActions, makeRowActionButton(rowMenu, table_));
}

void MenuTab::updatePreview() {
    preview_->setPixmap(menuThumb(nameEdit_->text().trimmed(), imageEdit_->text(), 84));
}

void MenuTab::onBrowseImage() {
    const QString file = QFileDialog::getOpenFileName(
        this, "Choose a picture", QString(), "Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp)");
    if (file.isEmpty()) return;
    if (QPixmap(file).isNull()) { fail("That file could not be opened as a picture."); return; }
    imageEdit_->setText(file);
    updatePreview();
}

void MenuTab::onRemoveImage() {
    imageEdit_->clear();
    updatePreview();
}

void MenuTab::fillTable() {
    const int curRow = table_->currentRow();
    const QString prevSelected = (curRow >= 0 && table_->item(curRow, ColName) != nullptr)
        ? table_->item(curRow, ColName)->text()
        : selectedMenuName_;

    QSignalBlocker block(table_);
    table_->clearContents();
    table_->setRowCount(0);

    const bool filterByCat = (filterCatBox_->currentIndex() > 0);
    const std::string wantedCat = toStd(filterCatBox_->currentText());
    const bool forward = (viewBox_->currentIndex() == 0);
    const int total = menu_.count();
    int listIdx = 0;
    int reselectRow = -1;

    auto draw = [&](const cn::MenuNode& n) {
        const int position = forward ? (listIdx + 1) : (total - listIdx);
        ++listIdx;
        if (filterByCat && !cn::util::equalsIgnoreCase(n.category, wantedCat)) return;

        const int r = table_->rowCount();
        table_->insertRow(r);
        putRow(r, position, n);
        if (!prevSelected.isEmpty() &&
            cn::util::equalsIgnoreCase(n.name, toStd(prevSelected))) {
            reselectRow = r;
        }
    };
    if (forward) menu_.traverseForward(draw);
    else         menu_.traverseBackward(draw);
    if (reselectRow >= 0) table_->selectRow(reselectRow);
}

void MenuTab::fillRecipeTable() {
    QSignalBlocker block(recipeTable_);
    recipeTable_->clearContents();
    recipeTable_->setRowCount(0);

    if (selectedMenuName_.isEmpty() || menu_.search(toStd(selectedMenuName_)) == nullptr) {
        selectedMenuName_.clear();
        recipeTitle_->setText("Select a menu item above to view or edit its recipe.");
        return;
    }

    const int rc = menu_.recipeCount(toStd(selectedMenuName_));
    recipeTitle_->setText(QString("Recipe for: %1 (%2 ingredient(s))").arg(selectedMenuName_).arg(rc));
    recipeTable_->setRowCount(rc);
    int row = 0;
    menu_.traverseRecipe(toStd(selectedMenuName_), [&](const cn::RecipeItemNode& r) {
        const cn::IngredientNode* ing = inventory_.search(r.ingredient);
        setCell(recipeTable_, row, 0, toQ(r.ingredient));
        setCell(recipeTable_, row, 1, formatNum(r.amountPerUnit));
        setCell(recipeTable_, row, 2, ing ? toQ(ing->unit) : QString("-"));
        setCell(recipeTable_, row, 3, ing ? QString("%1 %2").arg(formatNum(ing->quantity), toQ(ing->unit))
                                          : QString("Missing"));
        ++row;
    });
}

void MenuTab::fail(const QString& m) {
    emit statusMessage(m, true);
    QMessageBox::warning(this, "Menu Validation", m);
}

bool MenuTab::readPrice(double& out) {
    const QString t = priceEdit_->text().trimmed();
    if (t.isEmpty()) { fail("Please enter a valid price."); priceEdit_->setFocus(); return false; }
    bool numeric = false;
    const double v = t.toDouble(&numeric);
    if (!numeric || !std::isfinite(v) || v <= 0.0) {
        fail("Please enter a valid price.");
        priceEdit_->setFocus();
        return false;
    }
    out = v;
    return true;
}

void MenuTab::onAdd() {
    const QString trimmedName = nameEdit_->text().trimmed();
    if (trimmedName.isEmpty()) {
        fail("Please enter menu item name.");
        nameEdit_->setFocus();
        return;
    }
    const QString catQ = categoryBox_->currentText().trimmed();
    if (catQ.isEmpty()) {
        fail("Please select a category.");
        categoryBox_->setFocus();
        return;
    }
    double price = 0;
    if (!readPrice(price)) return;

    const std::string name = toStd(trimmedName);
    if (menu_.search(name) != nullptr) {
        fail(QString("Menu item '%1' already exists.").arg(trimmedName));
        nameEdit_->setFocus();
        return;
    }
    const int location = locationBox_->currentIndex();
    const std::string image = toStd(persistMenuImage(imageEdit_->text()));
    const std::string cat   = toStd(catQ);
    try {
        if (location == AtFront)         menu_.insertFront(name, price, image, cat);
        else if (location == AtEnd)      menu_.insertEnd(name, price, image, cat);
        else                             menu_.insertAt(positionSpin_->value(), name, price, image, cat);
        selectedMenuName_ = trimmedName;
        ok(QString("'%1' added to the menu (%2).").arg(selectedMenuName_, toQ(cat)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void MenuTab::onUpdate() {
    const int r = table_->currentRow();
    if (r < 0 || table_->item(r, ColName) == nullptr) {
        fail("Select an item in the table first, then change its details and press Update.");
        return;
    }
    const QString trimmedName = nameEdit_->text().trimmed();
    if (trimmedName.isEmpty()) {
        fail("Please enter menu item name.");
        nameEdit_->setFocus();
        return;
    }
    const QString catQ = categoryBox_->currentText().trimmed();
    if (catQ.isEmpty()) {
        fail("Please select a category.");
        categoryBox_->setFocus();
        return;
    }
    double price = 0;
    if (!readPrice(price)) return;
    const std::string oldName = toStd(table_->item(r, ColName)->text());
    const std::string newName = toStd(trimmedName);
    const std::string newCat  = toStd(catQ);
    try {
        menu_.update(oldName, newName, price, newCat);
        menu_.setImage(newName, toStd(persistMenuImage(imageEdit_->text())));
        const int renamed = orders_.renameCoffee(oldName, newName);
        selectedMenuName_ = nameEdit_->text().trimmed();
        QString msg = QString("'%1' updated.").arg(selectedMenuName_);
        if (renamed > 0) msg += QString(" %1 existing order(s) now show the new name.").arg(renamed);
        ok(msg);
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void MenuTab::onDeleteByName() {
    const QString name = nameEdit_->text().trimmed();
    if (menu_.isEmpty()) { fail("The menu is empty."); return; }
    if (name.isEmpty()) { fail("Type or select the item name you want to delete."); return; }
    if (menu_.search(toStd(name)) == nullptr) {
        fail(QString("'%1' was not found on the menu.").arg(name));
        return;
    }
    const auto answer = QMessageBox::question(
        this, "Delete menu item", QString("Delete '%1' from the menu?").arg(name));
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::MenuRecord r = menu_.deleteByName(toStd(name));
        if (cn::util::equalsIgnoreCase(toStd(selectedMenuName_), r.name)) selectedMenuName_.clear();
        ok(QString("'%1' deleted from the menu.").arg(toQ(r.name)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void MenuTab::onDeleteFront() {
    if (menu_.isEmpty()) { fail("The menu is empty."); return; }
    const auto answer = QMessageBox::question(
        this, "Delete first item", "Delete the first item on the menu?");
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::MenuRecord r = menu_.deleteFront();
        if (cn::util::equalsIgnoreCase(toStd(selectedMenuName_), r.name)) selectedMenuName_.clear();
        ok(QString("First item '%1' deleted.").arg(toQ(r.name)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void MenuTab::onDeleteEnd() {
    if (menu_.isEmpty()) { fail("The menu is empty."); return; }
    const auto answer = QMessageBox::question(
        this, "Delete last item", "Delete the last item on the menu?");
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::MenuRecord r = menu_.deleteEnd();
        if (cn::util::equalsIgnoreCase(toStd(selectedMenuName_), r.name)) selectedMenuName_.clear();
        ok(QString("Last item '%1' deleted.").arg(toQ(r.name)));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void MenuTab::onDeleteAtPosition() {
    if (menu_.isEmpty()) { fail("The menu is empty."); return; }
    bool okPos = false;
    const int pos = QInputDialog::getInt(
        this, "Delete Menu Item at Position",
        QString("Position (1 to %1):").arg(menu_.count()),
        1, 1, menu_.count(), 1, &okPos);
    if (!okPos) return;
    const auto answer = QMessageBox::question(
        this, "Delete menu item", QString("Delete menu item at position #%1?").arg(pos));
    if (answer != QMessageBox::Yes) return;
    try {
        const cn::MenuRecord r = menu_.deleteAt(pos);
        if (cn::util::equalsIgnoreCase(toStd(selectedMenuName_), r.name)) selectedMenuName_.clear();
        ok(QString("Menu item '%1' at position %2 deleted.").arg(toQ(r.name)).arg(pos));
        onClear();
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void MenuTab::onSearch() {
    const QString name = searchEdit_->text().trimmed();
    if (name.isEmpty()) { fail("Enter an item name to search for."); return; }
    if (menu_.isEmpty()) { fail("The menu is empty."); return; }
    const cn::MenuNode* node = menu_.search(toStd(name));
    if (node == nullptr) { fail(QString("'%1' was not found on the menu.").arg(name)); return; }
    const int pos = menu_.positionOf(toStd(name));
    {
        QSignalBlocker block(table_);
        table_->clearContents();
        table_->setRowCount(1);
        putRow(0, pos, *node);
    }
    ok(QString("'%1' found at position %2. Click \"Show All\" to see the whole menu.")
           .arg(toQ(node->name)).arg(pos));
}

void MenuTab::onShowAll() {
    searchEdit_->clear();
    filterCatBox_->setCurrentIndex(0);
    fillTable();
    ok(QString("Showing all %1 menu item(s), %2.")
           .arg(menu_.count()).arg(viewBox_->currentText().toLower()));
}

void MenuTab::onClear() {
    nameEdit_->clear();
    priceEdit_->clear();
    imageEdit_->clear();
    positionSpin_->setValue(1);
    table_->clearSelection();
    updatePreview();
}

void MenuTab::onRowSelected() {
    const int r = table_->currentRow();
    if (r < 0 || table_->item(r, ColName) == nullptr) return;
    selectedMenuName_ = table_->item(r, ColName)->text();
    nameEdit_->setText(selectedMenuName_);
    priceEdit_->setText(table_->item(r, ColPrice)->text());
    const QString cat = table_->item(r, ColCategory)->text();
    const int catIdx = categoryBox_->findText(cat);
    if (catIdx >= 0) categoryBox_->setCurrentIndex(catIdx);
    imageEdit_->setText(table_->item(r, ColImage)->data(Qt::UserRole).toString());
    updatePreview();
    fillRecipeTable();
}

void MenuTab::onLocationChanged(int index) {
    const bool showPos = (index == AtPosition);
    positionLabel_->setVisible(showPos);
    positionSpin_->setVisible(showPos);
}

void MenuTab::onManageCategories() {
    CategoryManagerDialog dlg(categories_, menu_, this);
    dlg.exec();
    if (dlg.modified()) {
        ok("Menu categories updated.");
        emit dataChanged();
    }
}

void MenuTab::onSaveRecipeItem() {
    if (selectedMenuName_.isEmpty() || menu_.search(toStd(selectedMenuName_)) == nullptr) {
        fail("Select a menu item in the table first.");
        return;
    }
    if (inventory_.isEmpty() || recipeIngBox_->count() == 0) {
        fail("Inventory is empty. Add ingredients in the Inventory tab first.");
        return;
    }
    const QString t = recipeAmtEdit_->text().trimmed();
    if (t.isEmpty()) { fail("Enter the ingredient quantity per unit."); return; }
    bool numeric = false;
    const double amt = t.toDouble(&numeric);
    if (!numeric) { fail("Recipe quantity must be a valid number."); return; }

    const std::string ingName = toStd(recipeIngBox_->currentData().toString());
    try {
        menu_.setRecipeItem(toStd(selectedMenuName_), ingName, amt);
        recipeAmtEdit_->clear();
        ok(QString("Saved %1 in '%2' recipe.").arg(toQ(ingName), selectedMenuName_));
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void MenuTab::onRemoveRecipeItem() {
    if (selectedMenuName_.isEmpty() || menu_.search(toStd(selectedMenuName_)) == nullptr) {
        fail("Select a menu item in the table first.");
        return;
    }
    const int rr = recipeTable_->currentRow();
    const QString ing = (rr >= 0 && recipeTable_->item(rr, 0) != nullptr)
        ? recipeTable_->item(rr, 0)->text()
        : recipeIngBox_->currentData().toString();
    if (ing.isEmpty()) { fail("Select a recipe ingredient to remove."); return; }
    try {
        menu_.removeRecipeItem(toStd(selectedMenuName_), toStd(ing));
        recipeAmtEdit_->clear();
        ok(QString("Removed '%1' from '%2' recipe.").arg(ing, selectedMenuName_));
        emit dataChanged();
    } catch (const cn::DSError& e) {
        fail(toQ(e.what()));
    }
}

void MenuTab::onRecipeRowSelected() {
    const int r = recipeTable_->currentRow();
    if (r < 0 || recipeTable_->item(r, 0) == nullptr) return;
    const QString ing = recipeTable_->item(r, 0)->text();
    const int idx = recipeIngBox_->findData(ing);
    if (idx >= 0) recipeIngBox_->setCurrentIndex(idx);
    recipeAmtEdit_->setText(recipeTable_->item(r, 1)->text());
}

} // namespace gui
