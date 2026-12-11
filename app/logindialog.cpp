#include "logindialog.h"

#include <QCryptographicHash>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QVBoxLayout>

#include "db.h"

LoginDialog::LoginDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("知本书店 · 员工登录"));
    setFixedSize(420, 380);
    setObjectName("loginDialog");

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(42, 40, 42, 34);
    root->setSpacing(10);

    auto *brand = new QLabel(QStringLiteral("知本<span style='color:#b4552f'>书店</span>"));
    brand->setObjectName("loginBrand");
    brand->setTextFormat(Qt::RichText);

    auto *sub = new QLabel(QStringLiteral("书店内部管理端 · 员工登录"));
    sub->setObjectName("loginSub");

    m_user = new QLineEdit;
    m_user->setPlaceholderText(QStringLiteral("员工账号"));
    m_user->setText(QStringLiteral("admin"));

    m_pass = new QLineEdit;
    m_pass->setPlaceholderText(QStringLiteral("密码"));
    m_pass->setEchoMode(QLineEdit::Password);
    m_pass->setText(QStringLiteral("123456"));

    auto *form = new QFormLayout;
    form->setSpacing(8);
    form->addRow(QStringLiteral("账号"), m_user);
    form->addRow(QStringLiteral("密码"), m_pass);

    auto *btn = new QPushButton(QStringLiteral("登 录"));
    btn->setObjectName("primaryBtn");
    btn->setCursor(Qt::PointingHandCursor);

    m_error = new QLabel;
    m_error->setObjectName("errorLabel");
    m_error->setWordWrap(true);

    auto *hint = new QLabel(QStringLiteral("演示账号：admin / keeper / service，密码 123456"));
    hint->setObjectName("hintLabel");

    root->addWidget(brand);
    root->addWidget(sub);
    root->addSpacing(18);
    root->addLayout(form);
    root->addWidget(btn);
    root->addWidget(m_error);
    root->addStretch();
    root->addWidget(hint);

    connect(btn, &QPushButton::clicked, this, &LoginDialog::tryLogin);
    connect(m_pass, &QLineEdit::returnPressed, this, &LoginDialog::tryLogin);

    QString err;
    if (!Db::open(&err)) {
        m_error->setText(QStringLiteral("数据库连接失败：") + err);
    }
}

void LoginDialog::tryLogin()
{
    m_error->clear();

    if (!Db::connection().isOpen()) {
        QString err;
        if (!Db::open(&err)) {
            m_error->setText(QStringLiteral("数据库连接失败：") + err);
            return;
        }
    }

    const QString id = m_user->text().trimmed();
    const QString pwd = m_pass->text();
    if (id.isEmpty() || pwd.isEmpty()) {
        m_error->setText(QStringLiteral("请输入账号和密码"));
        return;
    }

    QSqlQuery query(Db::connection());
    query.prepare(QStringLiteral(
        "SELECT staff_id, staff_name, password, role FROM staff "
        "WHERE staff_id = ? AND status = '在职'"));
    query.addBindValue(id);

    if (!query.exec()) {
        m_error->setText(QStringLiteral("查询失败：") + query.lastError().text());
        return;
    }

    if (!query.next()) {
        m_error->setText(QStringLiteral("账号不存在或已离职"));
        return;
    }

    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(pwd.toUtf8(), QCryptographicHash::Sha256).toHex());

    if (hash != query.value(2).toString()) {
        m_error->setText(QStringLiteral("账号或密码错误"));
        return;
    }

    m_staffId = query.value(0).toString();
    m_staffName = query.value(1).toString();
    m_staffRole = query.value(3).toString();
    accept();
}
