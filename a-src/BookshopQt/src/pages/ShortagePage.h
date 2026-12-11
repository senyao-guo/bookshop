#pragma once

#include <QWidget>

class Database;
class QTableWidget;

/* 缺书登记：查看未解决缺书、手工登记（同一本书未解决前不可重复登记） */
class ShortagePage : public QWidget
{
    Q_OBJECT

public:
    explicit ShortagePage(Database& db, QWidget* parent = nullptr);

    void refresh();

private slots:
    void addShortage();

private:
    Database& db_;
    QTableWidget* table_ = nullptr;
};
