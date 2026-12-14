#pragma once
#include <QWidget>
#include "datastructures/CategoryList.h"
#include "datastructures/InventoryList.h"
#include "datastructures/MenuList.h"
#include "datastructures/OrderList.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QResizeEvent;
class QSpinBox;
class QSplitter;
class QTableWidget;

namespace gui {

// Menu (doubly linked list) with categories and per-item ingredient recipes.
class MenuTab : public QWidget {
    Q_OBJECT
public:
    MenuTab(cn::MenuList& menu, cn::OrderList& orders,
            cn::CategoryList& categories, cn::InventoryList& inventory,
            QWidget* parent = nullptr);
    void refresh();

protected:
    void resizeEvent(QResizeEvent* event) override;

signals:
    void dataChanged();
    void statusMessage(const QString& text, bool isError);

private slots:
    void onAdd();
    void onUpdate();
    void onDeleteByName();
    void onDeleteFront();
    void onDeleteEnd();
    void onDeleteAtPosition();
    void onSearch();
    void onShowAll();
    void onClear();
    void onRowSelected();
    void onLocationChanged(int index);
    void onBrowseImage();
    void onRemoveImage();
    void onManageCategories();
    void onSaveRecipeItem();
    void onRemoveRecipeItem();
    void onRecipeRowSelected();

private:
    cn::MenuList&      menu_;
    cn::OrderList&     orders_;
    cn::CategoryList&  categories_;
    cn::InventoryList& inventory_;

    QLineEdit*    nameEdit_;
    QLineEdit*    priceEdit_;
    QComboBox*    categoryBox_;
    QLineEdit*    imageEdit_;      // path of the chosen picture
    QLabel*       preview_;        // small preview of the picture
    QComboBox*    locationBox_;
    QLabel*       positionLabel_;
    QSpinBox*     positionSpin_;
    QLineEdit*    searchEdit_;
    QComboBox*    filterCatBox_;
    QComboBox*    viewBox_;
    QTableWidget* table_;

    // Recipe editor widgets for selected menu item
    QSplitter*    contentSplitter_;
    QLabel*       recipeTitle_;
    QComboBox*    recipeIngBox_;
    QLineEdit*    recipeAmtEdit_;
    QTableWidget* recipeTable_;
    QString       selectedMenuName_;

    void fillCategoryBoxes();
    void fillInventoryBox();
    void fillTable();
    void fillRecipeTable();
    void putRow(int row, int position, const cn::MenuNode& n);
    void updatePreview();
    bool readPrice(double& out);
    void ok(const QString& m)   { emit statusMessage(m, false); }
    void fail(const QString& m);
};

} // namespace gui
