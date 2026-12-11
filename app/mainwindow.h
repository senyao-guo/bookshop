#pragma once

#include <QMainWindow>
#include <QStringList>

class Database;
class BookPage;
class StockPage;
class ShortagePage;
class PurchasePage;
class SupplierPage;
class ResourcesPage;
class QComboBox;
class QStackedWidget;
class QListWidget;
class QTableWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(Database &aDb, const QString &staffName, const QString &staffRole,
                        QWidget *parent = nullptr);

    void showPage(int index);

private slots:
    void refreshBooks();
    void refreshCustomers();
    void refreshOrders();
    void refreshShipments();
    void refreshShortages();
    void refreshPurchases();
    void refreshSuppliers();
    void shipSelectedOrder();
    void adjustBalance();
    void editCustomer();
    void adjustCredit();
    void showOrderDetail();
    void cancelOrder();
    void setExpressNo();
    void createPurchase();
    void receivePurchase();

private:
    QWidget *makeBookPage();
    QWidget *makeCustomerPage();
    QWidget *makeOrderPage();
    QWidget *makeShipmentPage();
    QWidget *makePurchasePage();
    QWidget *makeSupplierPage();
    QTableWidget *createTable(const QStringList &headers);
    void fill(QTableWidget *table, const QString &sql);

    QStackedWidget *m_stack = nullptr;
    QListWidget *m_nav = nullptr;
    QTableWidget *m_bookTable = nullptr;
    QTableWidget *m_customerTable = nullptr;
    QTableWidget *m_orderTable = nullptr;
    QTableWidget *m_shipmentTable = nullptr;
    QTableWidget *m_shortageTable = nullptr;
    QTableWidget *m_purchaseTable = nullptr;
    QTableWidget *m_supplierTable = nullptr;
    QTableWidget *m_supplyTable = nullptr;
    QComboBox *m_supplierCombo = nullptr;
    BookPage *m_aBookPage = nullptr;
    StockPage *m_aStockPage = nullptr;
    ShortagePage *m_aShortagePage = nullptr;
    PurchasePage *m_aPurchasePage = nullptr;
    SupplierPage *m_aSupplierPage = nullptr;
    ResourcesPage *m_aResourcesPage = nullptr;
    QString m_staffName;
    QString m_staffRole;
};
