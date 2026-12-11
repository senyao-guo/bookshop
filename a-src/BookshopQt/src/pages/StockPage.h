#pragma once

#include <QWidget>

class Database;
class QTableWidget;

/* 库存：入库（p_stock_in）、低库存预警、全库检查下限 */
class StockPage : public QWidget
{
    Q_OBJECT

public:
    explicit StockPage(Database& db, QWidget* parent = nullptr);

    void refresh();

private slots:
    void stockIn();
    void adjustStock();
    void checkMinStock();

private:
    Database& db_;
    QTableWidget* table_ = nullptr;
};
