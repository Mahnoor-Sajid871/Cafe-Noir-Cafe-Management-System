#include "LoginDialog.h"
#include "GuiCommon.h"

#include <QCheckBox>
#include <QCryptographicHash>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace gui {

namespace {

// Simple salted SHA-256 verification for the single admin account (admin / admin123).
const char* kAdminUsername   = "admin";
const char* kAuthSaltPrefix  = "CafeNoir:admin:";
const char* kAdminPassSha256 = "f3ceb94610b8fa41529239e2d32d745e1512ee8b364183191797164ac2022474";

} // namespace

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("Cafe Noir - Admin Login");
    setWindowFlags(Qt::Dialog | Qt::WindowTitleHint | Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint);
    setFixedSize(440, 520);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(16);

    // ---- warm golden-espresso header banner
    auto* header = new QFrame;
    header->setObjectName("loginHeader");
    auto* headLay = new QVBoxLayout(header);
    headLay->setContentsMargins(20, 18, 20, 18);
    headLay->setSpacing(4);

    auto* cupIcon = new QLabel;
    cupIcon->setPixmap(lineIcon(Icon::Cup, QColor("#7a4f37"), 44));
    cupIcon->setAlignment(Qt::AlignCenter);

    auto* brand = new QLabel("Cafe Noir");
    brand->setObjectName("loginBrand");
    brand->setAlignment(Qt::AlignCenter);

    auto* subtitle = new QLabel("Admin Portal  •  Good Coffee. Good Mood.");
    subtitle->setObjectName("loginSub");
    subtitle->setAlignment(Qt::AlignCenter);

    headLay->addWidget(cupIcon);
    headLay->addWidget(brand);
    headLay->addWidget(subtitle);
    root->addWidget(header);

    // ---- white card with username/password form
    auto* card = new QFrame;
    card->setObjectName("loginCard");
    auto* cardLay = new QVBoxLayout(card);
    cardLay->setContentsMargins(24, 22, 24, 22);
    cardLay->setSpacing(10);

    auto* title = new QLabel("Sign In");
    title->setObjectName("loginHeading");
    auto* hint = new QLabel("Enter your administrator credentials to access the dashboard.");
    hint->setObjectName("loginHint");
    hint->setWordWrap(true);

    auto* userLabel = new QLabel("Username");
    userLabel->setObjectName("fieldLabel");
    usernameEdit_ = new QLineEdit;
    usernameEdit_->setPlaceholderText("Enter admin username");
    usernameEdit_->setClearButtonEnabled(true);

    auto* passLabel = new QLabel("Password");
    passLabel->setObjectName("fieldLabel");
    passwordEdit_ = new QLineEdit;
    passwordEdit_->setPlaceholderText("Enter password");
    passwordEdit_->setEchoMode(QLineEdit::Password);

    showPassCheck_ = new QCheckBox("Show password");
    showPassCheck_->setCursor(Qt::PointingHandCursor);

    errorLabel_ = new QLabel;
    errorLabel_->setObjectName("loginError");
    errorLabel_->setWordWrap(true);
    errorLabel_->setVisible(false);

    auto* btnRow = new QHBoxLayout;
    btnRow->setSpacing(10);
    exitBtn_ = new QPushButton("Exit");
    exitBtn_->setObjectName("secondaryBtn");
    exitBtn_->setCursor(Qt::PointingHandCursor);
    loginBtn_ = new QPushButton("Login");
    loginBtn_->setObjectName("primaryBtn");
    loginBtn_->setCursor(Qt::PointingHandCursor);
    loginBtn_->setDefault(true);
    btnRow->addWidget(exitBtn_, 1);
    btnRow->addWidget(loginBtn_, 2);

    cardLay->addWidget(title);
    cardLay->addWidget(hint);
    cardLay->addSpacing(4);
    cardLay->addWidget(userLabel);
    cardLay->addWidget(usernameEdit_);
    cardLay->addWidget(passLabel);
    cardLay->addWidget(passwordEdit_);
    cardLay->addWidget(showPassCheck_);
    cardLay->addWidget(errorLabel_);
    cardLay->addStretch(1);
    cardLay->addLayout(btnRow);

    root->addWidget(card, 1);

    connect(loginBtn_,     &QPushButton::clicked,      this, &LoginDialog::onLogin);
    connect(exitBtn_,      &QPushButton::clicked,      this, &QDialog::reject);
    connect(showPassCheck_,&QCheckBox::toggled,        this, &LoginDialog::onTogglePassword);
    connect(usernameEdit_, &QLineEdit::textChanged,    this, &LoginDialog::clearError);
    connect(passwordEdit_, &QLineEdit::textChanged,    this, &LoginDialog::clearError);
    connect(usernameEdit_, &QLineEdit::returnPressed,  this, [this]() {
        if (passwordEdit_->text().isEmpty()) passwordEdit_->setFocus();
        else onLogin();
    });
    connect(passwordEdit_, &QLineEdit::returnPressed,  this, &LoginDialog::onLogin);

    applyStyle();
    usernameEdit_->setFocus();
}

QString LoginDialog::username() const {
    return usernameEdit_->text().trimmed();
}

bool LoginDialog::authenticate(const QString& username, const QString& password) {
    const QString user = username.trimmed();
    if (user.compare(QString::fromLatin1(kAdminUsername), Qt::CaseInsensitive) != 0)
        return false;
    const QByteArray payload = QByteArray(kAuthSaltPrefix) + password.toUtf8();
    const QByteArray digest = QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex();
    return digest == QByteArray(kAdminPassSha256);
}

void LoginDialog::onLogin() {
    const QString user = usernameEdit_->text().trimmed();
    const QString pass = passwordEdit_->text();

    if (user.isEmpty()) {
        showError("Please enter username.");
        QMessageBox::warning(this, "Login Validation", "Please enter username.");
        usernameEdit_->setFocus();
        return;
    }
    if (pass.trimmed().isEmpty()) {
        showError("Please enter password.");
        QMessageBox::warning(this, "Login Validation", "Please enter password.");
        passwordEdit_->setFocus();
        return;
    }
    if (!authenticate(user, pass)) {
        showError("Invalid username or password.");
        QMessageBox::warning(this, "Login Failed", "Invalid username or password.");
        passwordEdit_->selectAll();
        passwordEdit_->setFocus();
        return;
    }

    accept();
}

void LoginDialog::onTogglePassword(bool show) {
    passwordEdit_->setEchoMode(show ? QLineEdit::Normal : QLineEdit::Password);
}

void LoginDialog::clearError() {
    if (errorLabel_->isVisible()) errorLabel_->setVisible(false);
}

void LoginDialog::showError(const QString& message) {
    errorLabel_->setText(message);
    errorLabel_->setVisible(true);
}

void LoginDialog::applyStyle() {
    setStyleSheet(R"(
        QDialog                  { background: #f4efe9; font-family: "Segoe UI", "Helvetica Neue", Arial, sans-serif;
                                   font-size: 13px; color: #2d1f17; }
        QFrame#loginHeader       { background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                                               stop:0 #fbf3e8, stop:0.55 #f3e1c8, stop:1 #e6c79d);
                                   border: 1px solid #e1cdb2; border-radius: 14px; }
        QLabel#loginBrand        { color: #5b3a29; font-family: Georgia, "Times New Roman", serif;
                                   font-size: 28px; font-weight: bold; background: transparent; }
        QLabel#loginSub          { color: #6b5a4d; font-size: 12px; background: transparent; }
        QFrame#loginCard         { background: #ffffff; border: 1px solid #e8ddd1; border-radius: 14px; }
        QLabel#loginHeading      { color: #2d1f17; font-family: Georgia, "Times New Roman", serif;
                                   font-size: 19px; font-weight: bold; background: transparent; }
        QLabel#loginHint         { color: #8a7667; font-size: 12px; background: transparent; }
        QLabel#fieldLabel        { color: #5b3a29; font-weight: 600; font-size: 12px; background: transparent; }
        QLineEdit                { background: #ffffff; border: 1px solid #d9cbbb; border-radius: 8px;
                                   padding: 8px 10px; min-height: 22px; color: #2d1f17;
                                   selection-background-color: #c98a4b; selection-color: #ffffff; }
        QLineEdit:focus          { border: 2px solid #c98a4b; }
        QCheckBox                { color: #6b5a4d; font-size: 12px; spacing: 8px; background: transparent; }
        QCheckBox::indicator     { width: 15px; height: 15px; border: 1.5px solid #bfa892;
                                   border-radius: 4px; background: #ffffff; }
        QCheckBox::indicator:hover   { border-color: #c98a4b; }
        QCheckBox::indicator:checked { background: #5b3a29; border-color: #5b3a29; }
        QLabel#loginError        { background: #fdecea; color: #b71c1c; border: 1px solid #f5c6cb;
                                   border-radius: 8px; padding: 7px 10px; font-size: 12px; font-weight: 600; }
        QPushButton#primaryBtn   { background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                               stop:0 #7a4f37, stop:1 #5b3a29);
                                   color: #fff8f0; border: 1px solid #c98a4b; border-radius: 8px;
                                   padding: 10px 16px; font-weight: bold; font-size: 13px; }
        QPushButton#primaryBtn:hover   { background: #7a4f37; }
        QPushButton#primaryBtn:pressed { background: #3e2518; }
        QPushButton#secondaryBtn { background: #f4efe9; color: #5b3a29; border: 1px solid #d9cbbb;
                                   border-radius: 8px; padding: 10px 14px; font-weight: 600; font-size: 13px; }
        QPushButton#secondaryBtn:hover { background: #eadbc8; }
    )");
}

} // namespace gui
