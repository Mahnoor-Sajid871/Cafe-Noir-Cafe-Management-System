#pragma once
#include <QWidget>
#include "datastructures/BaristaList.h"
#include "datastructures/OrderList.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTableWidget;
class QTimeEdit;

namespace gui {

// Barista rotation (circular linked list) with shift start/end scheduling.
class BaristaTab : public QWidget {
    Q_OBJECT
public:
    BaristaTab(cn::BaristaList& baristas, cn::OrderList& orders, QWidget* parent = nullptr);
    void refresh();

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
    void onNext();
    void onSearch();
    void onShowAll();
    void onClear();
    void onRowSelected();
    void onLocationChanged(int index);

private:
    cn::BaristaList& baristas_;
    cn::OrderList&   orders_;     // only used to keep barista names in old orders in sync on rename

    QLineEdit*    nameEdit_;
    QTimeEdit*    shiftStartEdit_;
    QTimeEdit*    shiftEndEdit_;
    QComboBox*    locationBox_;
    QLabel*       positionLabel_;
    QSpinBox*     positionSpin_;
    QLineEdit*    searchEdit_;
    QLabel*       dutyLabel_;
    QTableWidget* table_;

    void fillTable();
    void updateDutyLabel();
    void putRow(int row, int position, const cn::BaristaNode& n, bool onDuty);
    bool readName(std::string& out);
    void ok(const QString& m)   { emit statusMessage(m, false); }
    void fail(const QString& m);
};

} // namespace gui
