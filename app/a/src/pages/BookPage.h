#pragma once

#include <QWidget>

class Database;
class QLineEdit;
class QTableWidget;

/* 图书目录：浏览 / 搜索 / 新增 / 修改 / 删除 / 作者关键字 / 可售书目 */
class BookPage : public QWidget
{
    Q_OBJECT

public:
    explicit BookPage(Database& db, QWidget* parent = nullptr);

    void refresh();

private slots:
    void search();
    void listAvailable();
    void showDetail();
    void addBook();
    void editBook();
    void removeBook();
    void addAuthor();
    void removeAuthor();
    void addKeyword();
    void removeKeyword();

private:
    Database& db_;
    QLineEdit* searchEdit_ = nullptr;
    QTableWidget* table_ = nullptr;
    bool availableOnly_ = false;
};
