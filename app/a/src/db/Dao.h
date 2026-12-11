#pragma once

/*
 * Dao.h —— 面向 v2 数据库契约的访问对象
 *
 * 与 db.zip / db-fix-report.docx 的对应关系：
 *   - 图书目录：表 book / publisher / series / author / keyword / book_author / book_keyword，视图 v_book_info
 *   - 库存：p_stock_in、v_low_stock、p_check_min_stock、trg_book_low_stock
 *   - 缺书：shortage（active_book_no 唯一约束）、v_shortage_list
 *   - 采购：p_generate_purchase、p_receive_purchase、purchase_shortage、v_purchase_detail
 *   - 供应商：supplier、book_supplier
 *   - 订单：p_ship_order、p_cancel_order、v_order_detail
 *   - 客户与余额：p_add_balance、balance_log
 *   - 登录：staff（密码 SHA-256，由 MySQL 的 SHA2() 校验）
 *
 * 所有函数返回 false 时，错误信息在 db.lastError() 里（含 SIGNAL 的 45000 文本）。
 */

#include "Database.h"

#include <string>
#include <vector>

/* ---------------- 数据结构 ---------------- */

struct Staff
{
    std::string id;
    std::string name;
    std::string role;
};

struct BookRow
{
    std::string bookNo;
    std::string title;
    std::string pubName;
    int pubId = 0;
    std::string price;
    long long stock = 0;
    long long minStock = 0;
    std::string stockFlag;
    std::string seriesName;
    int seriesId = 0;
    int volumeNo = 0;
    std::string locationCode;
    std::string publishDate;
    std::string authors;
    std::string keywords;
};

struct BookInput
{
    std::string bookNo;
    std::string title;
    int pubId = 0;
    double price = 0.0;
    int stock = 0;
    int minStock = 5;
    int seriesId = 0;          /* 0 表示不属于任何丛书 */
    int volumeNo = 0;          /* 0 表示无册次 */
    std::string locationCode;
    std::string publishDate;   /* YYYY-MM-DD，空表示 NULL */
};

struct PublisherRow
{
    int id = 0;
    std::string name;
    std::string contact;
    std::string phone;
    std::string email;
    std::string address;
};

struct SeriesRow
{
    int id = 0;
    std::string name;
    int pubId = 0;
    int volumeCount = 0;
};

struct AuthorRow
{
    int id = 0;
    std::string name;
    long long order = 0;
};

struct KeywordRow
{
    int id = 0;
    std::string name;
    long long order = 0;
};

struct SupplierRow
{
    int id = 0;
    std::string name;
    std::string contact;
    std::string phone;
    std::string email;
    std::string address;
};

struct SupplyRow
{
    std::string bookNo;
    std::string title;
    int supplierId = 0;
    std::string supplyPrice;
    long long leadDays = 0;
};

struct ShortageRow
{
    long long id = 0;
    std::string bookNo;
    std::string bookTitle;
    std::string supplierName;
    long long quantity = 0;
    std::string regDate;
    std::string source;
    std::string status;
};

struct LowStockRow
{
    std::string bookNo;
    std::string title;
    long long stock = 0;
    long long minStock = 0;
    long long needQty = 0;
};

struct PurchaseOrderRow
{
    std::string poNo;
    std::string supplierName;
    std::string orderDate;
    std::string status;
    std::string totalAmount;
};

struct PurchaseItemRow
{
    std::string bookNo;
    std::string title;
    long long quantity = 0;
    std::string purchasePrice;
    std::string amount;
};

struct OrderRow
{
    std::string orderNo;
    std::string orderDate;
    std::string customerId;
    std::string customerName;
    std::string status;
    std::string totalAmount;
    std::string paidAmount;
};

struct OrderItemRow
{
    std::string bookNo;
    std::string title;
    long long quantity = 0;
    std::string unitPrice;
    std::string discount;
    std::string amount;
};

struct CustomerRow
{
    std::string id;
    std::string name;
    std::string balance;
    std::string creditLevel;
    std::string totalBuy;
};

struct NewOrderItem
{
    std::string bookNo;
    int quantity = 0;
};

struct ShipmentRow
{
    std::string shipNo;
    std::string orderNo;
    std::string shipDate;
    std::string expressNo;
    std::string status;
    std::string amount;
    std::string customerId;
    std::string customerName;
    std::string bookNo;
    std::string title;
    long long quantity = 0;
};

struct CustomerSummaryRow
{
    std::string id;
    std::string name;
    std::string balance;
    std::string creditLevel;
    std::string discount;
    long long orderCount = 0;
    std::string orderAmount;
    std::string totalBuy;
};

struct BalanceLogRow
{
    long long id = 0;
    std::string customerId;
    std::string changeAmount;
    std::string balanceAfter;
    std::string type;
    std::string orderNo;
    std::string memo;
    std::string createdAt;
};

/* ---------------- 登录 ---------------- */

namespace dao
{
    bool login(Database& db, const std::string& staffId, const std::string& password, Staff& out);

    /* ---------------- 图书目录 ---------------- */

    bool listBooks(Database& db, const std::string& keyword, std::vector<BookRow>& out);
    bool listAvailableBooks(Database& db, const std::string& keyword, std::vector<BookRow>& out);
    bool getBook(Database& db, const std::string& bookNo, BookRow& out);
    bool addBook(Database& db, const BookInput& book);
    bool updateBook(Database& db, const BookInput& book);
    bool deleteBook(Database& db, const std::string& bookNo);

    bool listPublishers(Database& db, std::vector<PublisherRow>& out);
    bool listSeries(Database& db, std::vector<SeriesRow>& out);

    bool addPublisher(Database& db, const PublisherRow& pub, int& newId);
    bool updatePublisher(Database& db, const PublisherRow& pub);
    bool deletePublisher(Database& db, int pubId);

    bool addSeries(Database& db, const SeriesRow& series, int& newId);
    bool updateSeries(Database& db, const SeriesRow& series);
    bool deleteSeries(Database& db, int seriesId);

    bool listBookAuthors(Database& db, const std::string& bookNo, std::vector<AuthorRow>& out);
    bool listBookKeywords(Database& db, const std::string& bookNo, std::vector<KeywordRow>& out);
    bool addAuthorToBook(Database& db, const std::string& bookNo, const std::string& authorName);
    bool addKeywordToBook(Database& db, const std::string& bookNo, const std::string& keywordName);
    bool removeAuthorFromBook(Database& db, const std::string& bookNo, const std::string& authorName);
    bool removeKeywordFromBook(Database& db, const std::string& bookNo, const std::string& keywordName);

    /* ---------------- 库存 ---------------- */

    bool stockIn(Database& db, const std::string& bookNo, int quantity, long long& newStock);
    bool stockAdjust(Database& db, const std::string& bookNo, int newStock, std::string& msg);
    bool listLowStock(Database& db, std::vector<LowStockRow>& out);
    bool checkMinStock(Database& db);

    /* ---------------- 缺书 ---------------- */

    bool listShortage(Database& db, std::vector<ShortageRow>& out);
    bool addShortage(Database& db,
                     const std::string& bookNo,
                     int quantity,
                     int supplierId,
                     const std::string& customerId);

    /* ---------------- 采购 ---------------- */

    bool generatePurchase(Database& db, int supplierId, std::string& poNo);
    bool receivePurchase(Database& db, const std::string& poNo, std::string& msg);
    bool listPurchaseOrders(Database& db, std::vector<PurchaseOrderRow>& out);
    bool listPurchaseItems(Database& db, const std::string& poNo, std::vector<PurchaseItemRow>& out);

    /* ---------------- 供应商 ---------------- */

    bool listSuppliers(Database& db, std::vector<SupplierRow>& out);
    bool addSupplier(Database& db, const SupplierRow& supplier, int& newId);
    bool updateSupplier(Database& db, const SupplierRow& supplier);
    bool deleteSupplier(Database& db, int supplierId);
    bool listBookSupplies(Database& db, const std::string& bookNo, std::vector<SupplyRow>& out);
    bool upsertBookSupply(Database& db, const std::string& bookNo, int supplierId,
                          double supplyPrice, int leadDays);

    /* ---------------- 订单 ---------------- */

    bool listOrders(Database& db, const std::string& customerId, std::vector<OrderRow>& out);
    bool listOrderItems(Database& db, const std::string& orderNo, std::vector<OrderItemRow>& out);
    bool createOrder(Database& db, const std::string& orderNo, const std::string& customerId,
                     const std::string& shipAddress, const std::vector<NewOrderItem>& items);
    bool shipOrder(Database& db, const std::string& orderNo, std::string& msg);
    bool cancelOrder(Database& db, const std::string& orderNo, std::string& msg);
    bool listShipments(Database& db, const std::string& orderNo, std::vector<ShipmentRow>& out);

    /* ---------------- 客户 ---------------- */

    bool listCustomers(Database& db, std::vector<CustomerRow>& out);
    bool listCustomerSummary(Database& db, std::vector<CustomerSummaryRow>& out);
    bool listBalanceLog(Database& db, const std::string& customerId, std::vector<BalanceLogRow>& out);
    bool adjustCredit(Database& db);
    bool addBalance(Database& db, const std::string& customerId, double amount,
                    const std::string& memo, std::string& msg);
}
