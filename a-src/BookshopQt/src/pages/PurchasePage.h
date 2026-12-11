#pragma once

#include <QWidget>

class Database;
class QTableWidget;

/* 采购：生成采购单（p_generate_purchase）、到货（p_receive_purchase）、明细 */
class PurchasePage : public QWidget
{
    Q_OBJECT

public:
    explicit PurchasePage(Database& db, QWidget* parent = nullptr);

    void refresh();

private slots:
    void generate();
    void receive();
    void showItems();

private:
    Database& db_;
    QTableWidget* table_ = nullptr;
};
