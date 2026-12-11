#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QSettings>
#include <QTimer>

#include "LoginDialog.h"
#include "MainWindow.h"
#include "UiUtil.h"
#include "db/Dao.h"
#include "db/Database.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("BookshopQt"));

    /* ---------- 读取 config.ini，密码不写死在代码里 ---------- */
    QString cfgPath = QCoreApplication::applicationDirPath() + QStringLiteral("/config.ini");
    if (!QFile::exists(cfgPath))
        cfgPath = QStringLiteral("config.ini");

    if (!QFile::exists(cfgPath))
    {
        QMessageBox::critical(nullptr, QStringLiteral("缺少配置"),
                              QStringLiteral("找不到 config.ini。\n"
                                             "请在程序目录下创建，内容示例：\n\n"
                                             "dsn=Bookshop_ODBC\nuser=root\n"
                                             "password=你的密码\ndatabase=bookshop"));
        return 1;
    }

    QSettings cfg(cfgPath, QSettings::IniFormat);
    QString dsn = cfg.value(QStringLiteral("dsn")).toString();
    QString user = cfg.value(QStringLiteral("user")).toString();
    QString password = cfg.value(QStringLiteral("password")).toString();
    QString database = cfg.value(QStringLiteral("database")).toString();

    if (dsn.isEmpty() || database.isEmpty())
    {
        QMessageBox::critical(nullptr, QStringLiteral("配置错误"),
                              QStringLiteral("config.ini 里 dsn 或 database 为空。"));
        return 1;
    }

    /* ---------- 连接数据库 ---------- */
    Database db;
    if (!db.connect(ToU8(dsn), ToU8(user), ToU8(password), ToU8(database)))
    {
        QMessageBox::critical(nullptr, QStringLiteral("数据库连接失败"),
                              U8(db.lastError()));
        return 1;
    }

    /* ---------- 登录 ---------- */
    bool smoke = false;
    QString shotPath;
    for (int i = 1; i < argc; ++i)
    {
        QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QStringLiteral("--smoke"))
            smoke = true;
        else if (arg.endsWith(QStringLiteral(".png")))
            shotPath = arg;
    }

    Staff staff;

    if (smoke)
    {
        /* 自动登录 + 截图后退出，用于无人值守自检 */
        if (!dao::login(db, "admin", "123456", staff))
        {
            QMessageBox::critical(nullptr, QStringLiteral("自检失败"),
                                  QStringLiteral("admin/123456 登录失败：") + U8(db.lastError()));
            return 1;
        }
        if (shotPath.isEmpty())
            shotPath = QStringLiteral("smoke.png");
    }
    else
    {
        LoginDialog login(db);
        if (login.exec() != QDialog::Accepted)
            return 0;
        staff = login.staff();
    }

    /* ---------- 主窗口 ---------- */
    MainWindow window(db, staff);
    window.show();

    if (smoke)
    {
        /* 逐页切换并截图，最后退出 */
        QFileInfo fi(shotPath);
        QString prefix = fi.absolutePath() + QStringLiteral("/") + fi.completeBaseName();

        auto* timer = new QTimer(&app);
        auto* index = new int(0);
        QObject::connect(timer, &QTimer::timeout, [&window, timer, index, prefix]() {
            if (*index >= 6)
            {
                timer->stop();
                qApp->quit();
                return;
            }
            window.selectTab(*index);
            qApp->processEvents();
            window.grab().save(QStringLiteral("%1_tab%2.png").arg(prefix).arg(*index));
            ++(*index);
        });
        timer->start(400);
    }

    int ret = app.exec();
    db.disconnect();
    return ret;
}
