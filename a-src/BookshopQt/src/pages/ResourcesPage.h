#pragma once

#include <QWidget>

class Database;
class QTableWidget;

/* 基础资料：出版社、丛书（图书目录的下拉项在这里维护） */
class ResourcesPage : public QWidget
{
    Q_OBJECT

public:
    explicit ResourcesPage(Database& db, QWidget* parent = nullptr);

    void refresh();

private slots:
    void addPublisher();
    void editPublisher();
    void removePublisher();
    void addSeries();
    void editSeries();
    void removeSeries();

private:
    Database& db_;
    QTableWidget* pubTable_ = nullptr;
    QTableWidget* seriesTable_ = nullptr;
};
