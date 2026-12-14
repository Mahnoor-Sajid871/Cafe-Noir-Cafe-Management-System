#pragma once
#include <QDialog>
#include "datastructures/OrderList.h"

class QTextBrowser;

namespace gui {

// Professional Cafe Noir invoice/receipt preview dialog with Print and Save as PDF.
class InvoiceDialog : public QDialog {
    Q_OBJECT
public:
    explicit InvoiceDialog(const cn::OrderNode& order, QWidget* parent = nullptr);

    // Exposed so automated tests and callers can export directly or verify HTML content.
    QString invoiceHtml() const { return html_; }
    bool exportPdf(const QString& filePath);

private slots:
    void onPrint();
    void onSavePdf();

private:
    QString       invoiceNumber_;
    QString       customerName_;
    bool          hasValidItems_;
    QString       html_;
    QTextBrowser* viewer_;

    static QString buildHtml(const cn::OrderNode& order);
};

} // namespace gui
