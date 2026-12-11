#pragma once

#include <QMainWindow>

#include "db/Dao.h"

class Database;
class QTabWidget;
class BookPage;
class StockPage;
class ShortagePage;
class PurchasePage;
class SupplierPage;
class ResourcesPage;

/* 主窗口：A 端 5 个业务模块 + 基础资料
   （顾客订单、发货、客户余额属于 B 的 Web 端，A 只提供存储过程） */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(Database& db, const Staff& staff, QWidget* parent = nullptr);

    /* 供 --smoke 自检使用：切换标签页 */
    void selectTab(int index);

private slots:
    /* 注销当前账号，重新弹出登录框；取消则退出程序 */
    void logout();

private:
    Database& db_;
    Staff staff_;
    QTabWidget* tabs_ = nullptr;

    BookPage* bookPage_ = nullptr;
    StockPage* stockPage_ = nullptr;
    ShortagePage* shortagePage_ = nullptr;
    PurchasePage* purchasePage_ = nullptr;
    SupplierPage* supplierPage_ = nullptr;
    ResourcesPage* resourcesPage_ = nullptr;

    void refreshAll();
    void updateStatusBar();
};
