#pragma once

#include <QDialog>

#include "db/Dao.h"

class QLineEdit;
class Database;

/* 员工登录：走 staff 表，密码由 MySQL 的 SHA2 校验 */
class LoginDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LoginDialog(Database& db, QWidget* parent = nullptr);

    Staff staff() const { return staff_; }

private slots:
    void tryLogin();

private:
    Database& db_;
    QLineEdit* idEdit_ = nullptr;
    QLineEdit* pwdEdit_ = nullptr;
    Staff staff_;
};
