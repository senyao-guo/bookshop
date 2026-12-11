#pragma once

#include <QDialog>

class QLineEdit;
class QLabel;

class LoginDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LoginDialog(QWidget *parent = nullptr);

    QString staffId() const { return m_staffId; }
    QString staffName() const { return m_staffName; }
    QString staffRole() const { return m_staffRole; }

private slots:
    void tryLogin();

private:
    QLineEdit *m_user;
    QLineEdit *m_pass;
    QLabel *m_error;

    QString m_staffId;
    QString m_staffName;
    QString m_staffRole;
};
