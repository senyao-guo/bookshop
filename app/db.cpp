#include "db.h"

#include <QSqlError>

const char *Db::kConnectionName = "bookshop";

bool Db::open(QString *error)
{
    QSqlDatabase db;
    if (QSqlDatabase::contains(kConnectionName))
        db = QSqlDatabase::database(kConnectionName, false);
    else
        db = QSqlDatabase::addDatabase("QODBC", kConnectionName);

    // 方式一：DSN（A 配好 MySQL ODBC 后启用）
    // db.setDatabaseName("bookshop");

    // 方式二：免 DSN 连接串，便于本地先跑起来
    db.setDatabaseName(QStringLiteral(
        "DRIVER={MySQL ODBC 26.10 Unicode Driver};"
        "SERVER=127.0.0.1;PORT=3306;"
        "DATABASE=bookshop;"
        "UID=bookshop;PWD=Bookshop@123;"
        "CHARSET=utf8mb4;"));

    if (!db.open()) {
        if (error)
            *error = db.lastError().text();
        return false;
    }
    return true;
}

void Db::close()
{
    if (QSqlDatabase::contains(kConnectionName)) {
        QSqlDatabase db = QSqlDatabase::database(kConnectionName, false);
        if (db.isOpen())
            db.close();
    }
}

QSqlDatabase Db::connection()
{
    return QSqlDatabase::database(kConnectionName, false);
}
