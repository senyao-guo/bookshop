#pragma once

#include <QWidget>

class Database;
class QTableWidget;

/* 供应商：增删改查、图书供货关系与供货价 */
class SupplierPage : public QWidget
{
    Q_OBJECT

public:
    explicit SupplierPage(Database& db, QWidget* parent = nullptr);

    void refresh();

private slots:
    void addSupplier();
    void editSupplier();
    void removeSupplier();
    void showSupplies();
    void editSupply();
    void removeSupply();

private:
    Database& db_;
    QTableWidget* table_ = nullptr;
};
