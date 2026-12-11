#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QMessageBox>
#include <QSettings>
#include <QTimer>

#include "db/Database.h"
#include "logindialog.h"
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("知本书店管理系统"));

    QFont font(QStringLiteral("Microsoft YaHei"), 10);
    app.setFont(font);

    app.setStyleSheet(QStringLiteral(R"QSS(
        QMainWindow, QDialog { background: #f6f3ed; }
        QLabel { color: #211d18; }

        /* 侧栏 */
        #sidebar { background: #1f4d3a; }
        #brandLabel {
            color: #ffffff; font-size: 26px; font-weight: 700;
            padding-left: 22px; letter-spacing: 2px;
        }
        #brandSub {
            color: rgba(255, 255, 255, .5); font-size: 10px;
            letter-spacing: 3px; padding-left: 23px;
        }
        QListWidget#nav {
            background: transparent; border: none; outline: none;
            color: rgba(255, 255, 255, .74); font-size: 14px;
        }
        QListWidget#nav::item {
            padding: 11px 16px; border-radius: 8px; margin: 2px 12px;
        }
        QListWidget#nav::item:hover { background: rgba(255, 255, 255, .07); }
        QListWidget#nav::item:selected {
            background: rgba(255, 255, 255, .14); color: #ffffff; font-weight: 600;
        }
        #sideFoot { color: rgba(255, 255, 255, .42); font-size: 11px; padding-left: 22px; }

        /* 内容区 */
        #pageTitle { font-size: 24px; font-weight: 600; color: #211d18; }
        #pageSub { color: #7d766c; font-size: 13px; }
        #sectionTitle { font-size: 14px; font-weight: 600; color: #5f574b; }

        QComboBox {
            background: #fffdf9; border: 1px solid #d8cfc0; border-radius: 8px;
            padding: 7px 12px; font-size: 13px; color: #211d18;
        }
        QComboBox QAbstractItemView {
            background: #fffdf9; border: 1px solid #e4ddd2;
            selection-background-color: #e8efe9; selection-color: #211d18;
        }
        #placeholder {
            color: #a89f8f; font-size: 15px; background: #fffdf9;
            border: 1px dashed #d8cfc0; border-radius: 12px; padding: 48px;
        }

        QTableWidget {
            background: #fffdf9; border: 1px solid #e4ddd2; border-radius: 10px;
            alternate-background-color: #faf6ee; font-size: 13px;
            color: #211d18;
            selection-background-color: #e8efe9; selection-color: #211d18;
        }
        QTableWidget::item { color: #211d18; }
        QHeaderView::section {
            background: #f2ede4; color: #5f574b; border: none;
            border-bottom: 1px solid #e4ddd2; padding: 9px 10px;
            font-weight: 600; font-size: 13px;
        }
        QTableWidget::item { padding-left: 8px; border-bottom: 1px solid #f2ebdf; }

        QStatusBar { background: #fffdf9; color: #7d766c; border-top: 1px solid #e4ddd2; }

        /* 登录框 */
        #loginDialog { background: #fffdf9; }
        #loginBrand { font-size: 32px; font-weight: 700; color: #211d18; letter-spacing: 2px; }
        #loginSub { color: #7d766c; font-size: 12px; }
        QLineEdit {
            border: 1px solid #e4ddd2; border-radius: 8px; padding: 10px 12px;
            background: #ffffff; font-size: 14px; color: #211d18;
        }
        QLineEdit:focus { border: 1px solid #1f4d3a; }
        #primaryBtn {
            background: #b4552f; color: #ffffff; border: none; border-radius: 9px;
            padding: 12px; font-size: 15px; font-weight: 600;
        }
        #primaryBtn:hover { background: #9d4626; }

        QPushButton {
            background: #fffdf9; color: #211d18; border: 1px solid #d8cfc0;
            border-radius: 8px; padding: 7px 16px; font-size: 13px;
        }
        QPushButton:hover { background: #f2ede4; }
        QPushButton:default { background: #1f4d3a; color: #ffffff; border: none; }
        QPushButton#toolBtn {
            background: #fffdf9; color: #211d18; border: 1px solid #d8cfc0;
            border-radius: 8px; padding: 8px 18px; font-size: 13px;
        }
        QPushButton#toolBtn:hover { background: #f2ede4; }
        QPushButton#shipBtn {
            background: #b4552f; color: #ffffff; border: none;
            border-radius: 8px; padding: 8px 22px; font-size: 13px; font-weight: 600;
        }
        QPushButton#shipBtn:hover { background: #9d4626; }
        #errorLabel { color: #b03a2e; font-size: 12px; }
        #hintLabel { color: #a39a8b; font-size: 11px; }
    )QSS"));

    // A 端 ODBC 连接（Database 类需要 DSN；可用 config.ini 覆盖）
    QString dsn = QStringLiteral("test");
    QString dbUser = QStringLiteral("root");
    QString dbPassword = qEnvironmentVariable("BOOKSHOP_ROOT_PASSWORD", "771925");
    QString dbName = QStringLiteral("bookshop");
    const QString cfgPath = QCoreApplication::applicationDirPath() + QStringLiteral("/config.ini");
    if (QFile::exists(cfgPath)) {
        QSettings cfg(cfgPath, QSettings::IniFormat);
        dsn = cfg.value(QStringLiteral("dsn"), dsn).toString();
        dbUser = cfg.value(QStringLiteral("user"), dbUser).toString();
        dbPassword = cfg.value(QStringLiteral("password"), dbPassword).toString();
        dbName = cfg.value(QStringLiteral("database"), dbName).toString();
    }

    Database aDb;
    if (!aDb.connect(dsn.toStdString(), dbUser.toStdString(), dbPassword.toStdString(),
                     dbName.toStdString())) {
        QMessageBox::warning(
            nullptr, QStringLiteral("数据库连接提示"),
            QStringLiteral("A 端数据访问层连接失败，图书/库存/采购/供应商页面可能不可用。\n%1")
                .arg(QString::fromStdString(aDb.lastError())));
    }

    // 截图模式（用于生成文档配图，不影响正常启动）
    // bookshop.exe --shot D:\path\prefix -platform offscreen
    const QStringList args = app.arguments();
    const int shotIndex = args.indexOf(QStringLiteral("--shot"));
    if (shotIndex >= 0 && shotIndex + 1 < args.size()) {
        const QString prefix = args.at(shotIndex + 1);
        LoginDialog login;
        login.show();
        MainWindow window(aDb, QStringLiteral("系统管理员"), QStringLiteral("管理员"));
        window.show();
        QTimer::singleShot(600, &app, [&login, &window, &prefix, &app]() {
            login.grab().save(prefix + QStringLiteral("_login.png"));
            for (int page = 0; page < 9; ++page) {
                window.showPage(page);
                QCoreApplication::processEvents();
                window.grab().save(prefix + QStringLiteral("_p%1.png").arg(page));
            }
            app.quit();
        });
        return app.exec();
    }

    LoginDialog login;
    if (login.exec() != QDialog::Accepted)
        return 0;

    MainWindow window(aDb, login.staffName(), login.staffRole());
    window.show();
    return app.exec();
}
