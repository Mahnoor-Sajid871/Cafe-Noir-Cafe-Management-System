#include <QApplication>
#include <QColor>
#include <QDialog>
#include <QPalette>
#include <QStringList>
#include <QStyleFactory>

#include "gui/LoginDialog.h"
#include "gui/MainWindow.h"

namespace {

void applyLightCafePalette(QApplication& app) {
    if (QStyleFactory::keys().contains(QStringLiteral("Fusion"))) {
        app.setStyle(QStringLiteral("Fusion"));
    }
    QPalette pal;
    pal.setColor(QPalette::Window,          QColor("#f4efe9"));
    pal.setColor(QPalette::WindowText,      QColor("#2d1f17"));
    pal.setColor(QPalette::Base,            QColor("#ffffff"));
    pal.setColor(QPalette::AlternateBase,   QColor("#faf5ee"));
    pal.setColor(QPalette::ToolTipBase,     QColor("#2d1f17"));
    pal.setColor(QPalette::ToolTipText,     QColor("#fff6ea"));
    pal.setColor(QPalette::Text,            QColor("#2d1f17"));
    pal.setColor(QPalette::Button,          QColor("#5b3a29"));
    pal.setColor(QPalette::ButtonText,      QColor("#fff8f0"));
    pal.setColor(QPalette::BrightText,      QColor("#ffffff"));
    pal.setColor(QPalette::Highlight,       QColor("#f0d9bd"));
    pal.setColor(QPalette::HighlightedText, QColor("#2d1f17"));
    pal.setColor(QPalette::PlaceholderText, QColor("#9b8b7e"));
    app.setPalette(pal);
}

} // namespace

int main(int argc, char* argv[]) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);   // Qt 5 only; automatic in Qt 6
#endif
    QApplication app(argc, argv);
    QApplication::setApplicationName("Cafe Noir");
    applyLightCafePalette(app);

    // Optional:  CafeNoir --screenshots screenshots   -> saves one PNG per tab and exits
    const QStringList args = app.arguments();
    if (args.contains(QStringLiteral("--init-data"))) {
        gui::MainWindow window(true);
        return 0;
    }
    const int flag = args.indexOf(QStringLiteral("--screenshots"));
    if (flag >= 0) {
        const QString dir = (flag + 1 < args.size()) ? args.at(flag + 1) : QStringLiteral("screenshots");
        gui::MainWindow window(false);
        return window.saveScreenshots(dir) ? 0 : 1;
    }

    gui::LoginDialog login;
    if (login.exec() != QDialog::Accepted) {
        return 0;
    }

    gui::MainWindow window(true);
    window.setAuthenticatedUser(login.username());
    window.show();
    return app.exec();
}
