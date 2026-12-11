#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include <string>

class QTableWidget;
class QWidget;
class Database;

/* std::string(UTF-8) <-> QString */
QString U8(const std::string& s);
std::string ToU8(const QString& s);

/* 表格通用初始化：整行选中、不编辑、表头拉伸 */
void setupTable(QTableWidget* table, const QStringList& headers);

/* 填充表格，行数据长度不足时自动补空 */
void fillTable(QTableWidget* table, const QVector<QStringList>& rows);

/* 统一的数据库报错弹窗 */
void showDbError(QWidget* parent, const QString& action, Database& db);

/* 读取表格中当前行某一列的文本，没有选中行返回空 */
QString currentCell(QTableWidget* table, int column);
