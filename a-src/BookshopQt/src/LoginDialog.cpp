#include "LoginDialog.h"

#include "UiUtil.h"
#include "db/Database.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

LoginDialog::LoginDialog(Database& db, QWidget* parent)
    : QDialog(parent), db_(db)
{
    setWindowTitle(QStringLiteral("登录 - 网上书店管理系统"));
    setMinimumWidth(360);

    auto* title = new QLabel(QStringLiteral("<h3>网上书店管理系统</h3><p>请输入员工账号</p>"));
    title->setTextFormat(Qt::RichText);

    idEdit_ = new QLineEdit(QStringLiteral("admin"));
    pwdEdit_ = new QLineEdit;
    pwdEdit_->setEchoMode(QLineEdit::Password);
    pwdEdit_->setPlaceholderText(QStringLiteral("默认 123456"));

    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("员工账号："), idEdit_);
    form->addRow(QStringLiteral("密码："), pwdEdit_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("登录"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("退出"));

    connect(buttons, &QDialogButtonBox::accepted, this, &LoginDialog::tryLogin);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(title);
    layout->addLayout(form);
    layout->addWidget(buttons);
}

void LoginDialog::tryLogin()
{
    QString id = idEdit_->text().trimmed();
    QString pwd = pwdEdit_->text();

    if (id.isEmpty() || pwd.isEmpty())
    {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("账号和密码都要填。"));
        return;
    }

    if (!dao::login(db_, ToU8(id), ToU8(pwd), staff_))
    {
        /* 数据库错误和“密码错”要区分开 */
        if (db_.lastError().empty())
            QMessageBox::warning(this, QStringLiteral("登录失败"),
                                 QStringLiteral("账号或密码错误（演示账号 admin / 123456）"));
        else
            showDbError(this, QStringLiteral("登录失败"), db_);
        return;
    }

    accept();
}
