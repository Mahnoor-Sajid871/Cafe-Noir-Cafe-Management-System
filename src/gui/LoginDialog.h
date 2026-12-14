#pragma once
#include <QDialog>
#include <QString>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace gui {

// Modal administrator login dialog styled with the Cafe Noir brown & golden theme.
class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(QWidget* parent = nullptr);

    QString username() const;
    static bool authenticate(const QString& username, const QString& password);

private slots:
    void onLogin();
    void onTogglePassword(bool show);
    void clearError();

private:
    QLineEdit*   usernameEdit_;
    QLineEdit*   passwordEdit_;
    QCheckBox*   showPassCheck_;
    QLabel*      errorLabel_;
    QPushButton* loginBtn_;
    QPushButton* exitBtn_;

    void showError(const QString& message);
    void applyStyle();
};

} // namespace gui
