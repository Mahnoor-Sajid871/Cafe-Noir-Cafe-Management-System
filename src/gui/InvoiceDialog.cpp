#include "InvoiceDialog.h"
#include "AppPaths.h"
#include "GuiCommon.h"

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPageLayout>
#include <QPageSize>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTextDocument>
#include <QVBoxLayout>

namespace gui {

namespace {

QString moneyStr(double v) {
    return "Rs " + QString::number(v, 'f', 2);
}

QString esc(const std::string& s) {
    return toQ(s).toHtmlEscaped();
}

} // namespace

InvoiceDialog::InvoiceDialog(const cn::OrderNode& order, QWidget* parent)
    : QDialog(parent),
      invoiceNumber_(toQ(order.invoiceNumber)),
      customerName_(toQ(order.customer).trimmed()),
      hasValidItems_(!order.items.isEmpty() || (!order.coffee.empty() && order.quantity > 0)),
      html_(buildHtml(order)) {
    setWindowTitle("Cafe Noir Invoice - " + invoiceNumber_);
    resize(560, 680);
    setMinimumSize(460, 520);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    viewer_ = new QTextBrowser(this);
    viewer_->setHtml(html_);
    viewer_->setStyleSheet(
        "QTextBrowser { background: #ffffff; border: 1px solid #d9cbbb; border-radius: 10px; padding: 8px; }");
    root->addWidget(viewer_, 1);

    auto* btnRow = new QHBoxLayout;
    auto* printBtn = new QPushButton("Print Invoice...");
    auto* pdfBtn   = new QPushButton("Save as PDF...");
    auto* closeBtn = new QPushButton("Close");
    closeBtn->setStyleSheet("background: #efe6db; color: #5b3a29; border: 1px solid #d9cbbb;");

    connect(printBtn, &QPushButton::clicked, this, &InvoiceDialog::onPrint);
    connect(pdfBtn,   &QPushButton::clicked, this, &InvoiceDialog::onSavePdf);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    btnRow->addWidget(printBtn);
    btnRow->addWidget(pdfBtn);
    btnRow->addStretch(1);
    btnRow->addWidget(closeBtn);
    root->addLayout(btnRow);
}

QString InvoiceDialog::buildHtml(const cn::OrderNode& order) {
    const QString dateTimeStr = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(order.placedAt))
                                    .toString("dd MMM yyyy, hh:mm AP");
    const QString payMethodStr = toQ(cn::paymentMethodToString(order.paymentMethod));
    const QString payStatusStr = toQ(cn::paymentStatusToString(order.paymentStatus));
    const QString payBadgeBg   = (order.paymentStatus == cn::PaymentStatus::Paid) ? "#4f9a4a" : "#c0392b";

    QString rowsHtml;
    order.items.traverse([&](const cn::OrderItemNode& item) {
        rowsHtml += QString(
            "<tr>"
            "<td style='padding:7px 6px; border-bottom:1px solid #efe6db;'>%1</td>"
            "<td style='padding:7px 6px; border-bottom:1px solid #efe6db; text-align:center;'>%2</td>"
            "<td style='padding:7px 6px; border-bottom:1px solid #efe6db; text-align:right;'>%3</td>"
            "<td style='padding:7px 6px; border-bottom:1px solid #efe6db; text-align:right; font-weight:bold;'>%4</td>"
            "</tr>")
            .arg(esc(item.name))
            .arg(item.quantity)
            .arg(moneyStr(item.unitPrice))
            .arg(moneyStr(item.subtotal()));
    });

    QString cashChangeRow;
    if (order.paymentMethod == cn::PaymentMethod::Cash &&
        order.paymentStatus == cn::PaymentStatus::Paid) {
        cashChangeRow = QString(
            "<tr><td style='padding:3px 0; color:#6b5a4d;'>Change Returned</td>"
            "<td style='padding:3px 0; text-align:right; font-weight:bold;'>%1</td></tr>")
            .arg(moneyStr(order.changeAmount));
    }

    return QString(R"(
        <html><body style='font-family: "Segoe UI", Arial, sans-serif; color:#2d1f17; margin:14px;'>
        <div style='background:#f6ead9; border:1px solid #dcc7a8; border-radius:10px; padding:14px 18px; text-align:center;'>
            <div style='font-family: Georgia, serif; font-size:24px; font-weight:bold; color:#5b3a29;'>Cafe Noir</div>
            <div style='font-size:11px; color:#7a4f37; margin-top:2px;'>Good Coffee. Good Mood.  &bull;  Official Customer Invoice</div>
        </div>

        <table width='100%' cellspacing='0' cellpadding='3' style='margin-top:14px; font-size:12px;'>
            <tr>
                <td><b>Invoice No:</b> %1</td>
                <td style='text-align:right;'><b>Date:</b> %2</td>
            </tr>
            <tr>
                <td><b>Order ID:</b> #%3</td>
                <td style='text-align:right;'><b>Status:</b> %4</td>
            </tr>
            <tr>
                <td><b>Customer:</b> %5</td>
                <td style='text-align:right;'><b>Barista:</b> %6</td>
            </tr>
        </table>

        <table width='100%' cellspacing='0' cellpadding='0' style='margin-top:14px; border-collapse:collapse; font-size:12px;'>
            <thead>
                <tr style='background:#2d1f17; color:#f5d9b5;'>
                    <th style='padding:8px 6px; text-align:left;'>Item</th>
                    <th style='padding:8px 6px; text-align:center;'>Qty</th>
                    <th style='padding:8px 6px; text-align:right;'>Unit Price</th>
                    <th style='padding:8px 6px; text-align:right;'>Subtotal</th>
                </tr>
            </thead>
            <tbody>%7</tbody>
        </table>

        <table width='100%' cellspacing='0' cellpadding='2' style='margin-top:14px; font-size:13px;'>
            <tr>
                <td style='color:#6b5a4d;'>Subtotal</td>
                <td style='text-align:right;'>%8</td>
            </tr>
            <tr>
                <td style='color:#6b5a4d;'>Tax (%9%)</td>
                <td style='text-align:right;'>%10</td>
            </tr>
            <tr>
                <td style='padding-top:6px; border-top:2px solid #5b3a29; font-size:15px; font-weight:bold;'>Grand Total</td>
                <td style='padding-top:6px; border-top:2px solid #5b3a29; text-align:right; font-size:15px; font-weight:bold; color:#5b3a29;'>%11</td>
            </tr>
        </table>

        <div style='margin-top:14px; background:#faf5ee; border:1px solid #e8ddd1; border-radius:8px; padding:10px 12px;'>
            <table width='100%' cellspacing='0' cellpadding='2' style='font-size:12px;'>
                <tr>
                    <td style='color:#6b5a4d;'>Payment Method</td>
                    <td style='text-align:right; font-weight:bold;'>%12</td>
                </tr>
                <tr>
                    <td style='color:#6b5a4d;'>Payment Status</td>
                    <td style='text-align:right;'><span style='background:%13; color:#ffffff; padding:2px 8px; border-radius:4px; font-weight:bold;'>%14</span></td>
                </tr>
                <tr>
                    <td style='color:#6b5a4d;'>Amount Paid</td>
                    <td style='text-align:right; font-weight:bold;'>%15</td>
                </tr>
                %16
            </table>
        </div>

        <p style='text-align:center; color:#8a7667; font-size:11px; margin-top:18px;'>
            Thank you for visiting Cafe Noir!
        </p>
        </body></html>
    )")
        .arg(toQ(order.invoiceNumber).toHtmlEscaped())
        .arg(dateTimeStr)
        .arg(order.orderId)
        .arg(toQ(cn::statusToString(order.status)))
        .arg(esc(order.customer))
        .arg(esc(order.barista))
        .arg(rowsHtml)
        .arg(moneyStr(order.subtotal))
        .arg(QString::number(order.taxRate, 'f', 2))
        .arg(moneyStr(order.taxAmount))
        .arg(moneyStr(order.amount))
        .arg(payMethodStr)
        .arg(payBadgeBg)
        .arg(payStatusStr)
        .arg(moneyStr(order.amountPaid))
        .arg(cashChangeRow);
}

bool InvoiceDialog::exportPdf(const QString& filePath) {
    if (customerName_.isEmpty()) {
        QMessageBox::warning(this, "Invoice Validation", "Customer name is required to generate invoice.");
        return false;
    }
    if (!hasValidItems_) {
        QMessageBox::warning(this, "Invoice Validation", "Invoice must contain at least one valid item.");
        return false;
    }
    if (filePath.isEmpty()) return false;
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(filePath);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageMargins(QMarginsF(14, 14, 14, 14), QPageLayout::Millimeter);

    QTextDocument doc;
    doc.setHtml(html_);
    doc.print(&printer);
    return QFileInfo::exists(filePath) && QFileInfo(filePath).size() > 0;
}

void InvoiceDialog::onPrint() {
    if (customerName_.isEmpty()) {
        QMessageBox::warning(this, "Invoice Validation", "Customer name is required to generate invoice.");
        return;
    }
    if (!hasValidItems_) {
        QMessageBox::warning(this, "Invoice Validation", "Invoice must contain at least one valid item.");
        return;
    }
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle("Print Invoice - " + invoiceNumber_);
    if (dlg.exec() != QDialog::Accepted) return;

    QTextDocument doc;
    doc.setHtml(html_);
    doc.print(&printer);
    QMessageBox::information(this, "Invoice Printed", "Invoice sent to printer successfully.");
}

void InvoiceDialog::onSavePdf() {
    if (customerName_.isEmpty()) {
        QMessageBox::warning(this, "Invoice Validation", "Customer name is required to generate invoice.");
        return;
    }
    if (!hasValidItems_) {
        QMessageBox::warning(this, "Invoice Validation", "Invoice must contain at least one valid item.");
        return;
    }
    paths::ensureDataDirectories();
    const QString defaultFile = QDir(paths::invoicesDir()).filePath(invoiceNumber_ + ".pdf");
    const QString file = QFileDialog::getSaveFileName(
        this, "Save Invoice as PDF", defaultFile, "PDF Files (*.pdf)");
    if (file.isEmpty()) return;

    if (exportPdf(file)) {
        QMessageBox::information(this, "Invoice Saved",
                                 QString("Invoice PDF saved to:\n%1").arg(file));
    } else {
        QMessageBox::warning(this, "Save PDF Failed",
                             "Could not generate the invoice PDF file.");
    }
}

} // namespace gui
