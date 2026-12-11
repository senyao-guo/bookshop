#pragma once

#include <QSqlDatabase>
#include <QString>

// ODBC 访问层（A 负责最终实现；这里先给出可运行的最小版本，B 只管调用）
class Db
{
public:
    static bool open(QString *error = nullptr);
    static void close();
    static QSqlDatabase connection();

private:
    static const char *kConnectionName;
};
