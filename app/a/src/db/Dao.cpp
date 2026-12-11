#include "Dao.h"

#include <algorithm>

using namespace std;

namespace
{
    Param optText(const string& v)
    {
        return v.empty() ? Param::null() : Param::text(v);
    }

    Param optId(int v)
    {
        return v == 0 ? Param::null() : Param::integer(v);
    }

    string like(const string& keyword)
    {
        return "%" + keyword + "%";
    }

    /* UPDATE/DELETE 影响 0 行时给出明确提示，而不是假装成功 */
    bool checkAffected(Database& db)
    {
        if (db.affectedRows() == 0)
        {
            db.setLastError("没有找到匹配的记录（可能已被删除或编号不对）");
            return false;
        }
        return true;
    }

    /* v_book_info 与 v_available_book 列结构一致，按视图名复用 */
    bool queryBooks(Database& db, const string& view, const string& keyword, vector<BookRow>& out)
    {
        out.clear();

        string sql =
            "SELECT book_no, title, pub_name, price, stock, min_stock, "
            "       stock_flag, series_name, authors, keywords "
            "  FROM " + view + " ";

        vector<Param> params;
        if (!keyword.empty())
        {
            sql += " WHERE title LIKE ? OR book_no LIKE ? OR authors LIKE ? OR keywords LIKE ? ";
            for (int i = 0; i < 4; ++i)
                params.push_back(Param::text(like(keyword)));
        }
        sql += " ORDER BY book_no";

        ResultSet rs;
        if (!db.queryParams(sql, params, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            BookRow b;
            b.bookNo = rs.text(i, "book_no");
            b.title = rs.text(i, "title");
            b.pubName = rs.text(i, "pub_name");
            b.price = rs.text(i, "price");
            b.stock = rs.integer(i, "stock");
            b.minStock = rs.integer(i, "min_stock");
            b.stockFlag = rs.text(i, "stock_flag");
            b.seriesName = rs.text(i, "series_name");
            b.authors = rs.text(i, "authors");
            b.keywords = rs.text(i, "keywords");
            out.push_back(b);
        }
        return true;
    }
}

namespace dao
{
    /* ------------------------------------------------------------------ 登录 */

    bool login(Database& db, const string& staffId, const string& password, Staff& out)
    {
        ResultSet rs;
        if (!db.queryParams(
                "SELECT staff_id, staff_name, role "
                "  FROM staff "
                " WHERE staff_id = ? AND password = SHA2(?, 256) AND status = '在职'",
                { Param::text(staffId), Param::text(password) }, rs))
            return false;

        if (rs.rowCount() == 0)
        {
            db.clearError();
            out = Staff();
            return false;
        }

        out.id = rs.text(0, "staff_id");
        out.name = rs.text(0, "staff_name");
        out.role = rs.text(0, "role");
        return true;
    }

    /* -------------------------------------------------------------- 图书目录 */

    bool listBooks(Database& db, const string& keyword, vector<BookRow>& out)
    {
        return queryBooks(db, "v_book_info", keyword, out);
    }

    bool listAvailableBooks(Database& db, const string& keyword, vector<BookRow>& out)
    {
        return queryBooks(db, "v_available_book", keyword, out);
    }

    bool getBook(Database& db, const string& bookNo, BookRow& out)
    {
        ResultSet rs;
        if (!db.queryParams(
                "SELECT v.book_no, v.title, v.pub_name, v.price, v.stock, v.min_stock, "
                "       v.stock_flag, v.series_name, v.authors, v.keywords, "
                "       b.pub_id, b.series_id, b.volume_no, b.location_code, b.publish_date "
                "  FROM v_book_info v JOIN book b ON b.book_no = v.book_no "
                " WHERE v.book_no = ?",
                { Param::text(bookNo) }, rs))
            return false;

        if (rs.rowCount() == 0)
        {
            db.clearError();
            return false;
        }

        out.bookNo = rs.text(0, "book_no");
        out.title = rs.text(0, "title");
        out.pubName = rs.text(0, "pub_name");
        out.pubId = (int)rs.integer(0, "pub_id");
        out.price = rs.text(0, "price");
        out.stock = rs.integer(0, "stock");
        out.minStock = rs.integer(0, "min_stock");
        out.stockFlag = rs.text(0, "stock_flag");
        out.seriesName = rs.text(0, "series_name");
        out.seriesId = (int)rs.integer(0, "series_id");
        out.volumeNo = (int)rs.integer(0, "volume_no");
        out.locationCode = rs.text(0, "location_code");
        out.publishDate = rs.text(0, "publish_date");
        out.authors = rs.text(0, "authors");
        out.keywords = rs.text(0, "keywords");
        return true;
    }

    bool addBook(Database& db, const BookInput& book)
    {
        /* 走 p_book_add：书号唯一、出版社/丛书存在、价格库存非负都由数据库校验 */
        std::string msg;
        return db.callProc("p_book_add",
            {
                Param::text(book.bookNo),
                Param::text(book.title),
                Param::integer(book.pubId),
                Param::real(book.price),
                Param::integer(book.stock),
                Param::integer(book.minStock),
                optId(book.seriesId),
                optId(book.volumeNo),
                optText(book.locationCode),
                optText(book.publishDate)
            },
            msg);
    }

    bool updateBook(Database& db, const BookInput& book)
    {
        std::string msg;
        return db.callProc("p_book_update",
            {
                Param::text(book.bookNo),
                Param::text(book.title),
                Param::integer(book.pubId),
                Param::real(book.price),
                Param::integer(book.minStock),
                optId(book.seriesId),
                optId(book.volumeNo),
                optText(book.locationCode),
                optText(book.publishDate)
            },
            msg);
    }

    bool deleteBook(Database& db, const string& bookNo)
    {
        std::string msg;
        return db.callProc("p_book_delete", { Param::text(bookNo) }, msg);
    }

    bool listPublishers(Database& db, vector<PublisherRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.query("SELECT pub_id, pub_name, contact, phone, email, address "
                      "FROM publisher ORDER BY pub_id", rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            PublisherRow p;
            p.id = (int)rs.integer(i, "pub_id");
            p.name = rs.text(i, "pub_name");
            p.contact = rs.text(i, "contact");
            p.phone = rs.text(i, "phone");
            p.email = rs.text(i, "email");
            p.address = rs.text(i, "address");
            out.push_back(p);
        }
        return true;
    }

    bool listSeries(Database& db, vector<SeriesRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.query("SELECT series_id, series_name, IFNULL(pub_id,0) AS pub_id, volume_count "
                      "FROM series ORDER BY series_id", rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            SeriesRow s;
            s.id = (int)rs.integer(i, "series_id");
            s.name = rs.text(i, "series_name");
            s.pubId = (int)rs.integer(i, "pub_id");
            s.volumeCount = (int)rs.integer(i, "volume_count");
            out.push_back(s);
        }
        return true;
    }

    bool addPublisher(Database& db, const PublisherRow& pub, int& newId)
    {
        if (!db.execParams(
                "INSERT INTO publisher(pub_name, contact, phone, email, address) "
                "VALUES(?, ?, ?, ?, ?)",
                {
                    Param::text(pub.name),
                    optText(pub.contact),
                    optText(pub.phone),
                    optText(pub.email),
                    optText(pub.address)
                }))
            return false;

        ResultSet rs;
        if (!db.query("SELECT LAST_INSERT_ID()", rs) || rs.rowCount() == 0)
            return false;

        newId = (int)rs.integer(0, 0);
        return true;
    }

    bool updatePublisher(Database& db, const PublisherRow& pub)
    {
        if (!db.execParams(
                "UPDATE publisher SET pub_name = ?, contact = ?, phone = ?, email = ?, address = ? "
                " WHERE pub_id = ?",
                {
                    Param::text(pub.name),
                    optText(pub.contact),
                    optText(pub.phone),
                    optText(pub.email),
                    optText(pub.address),
                    Param::integer(pub.id)
                }))
            return false;

        return checkAffected(db);
    }

    bool deletePublisher(Database& db, int pubId)
    {
        if (!db.execParams("DELETE FROM publisher WHERE pub_id = ?",
                           { Param::integer(pubId) }))
            return false;

        return checkAffected(db);
    }

    bool addSeries(Database& db, const SeriesRow& series, int& newId)
    {
        if (!db.execParams(
                "INSERT INTO series(series_name, pub_id, volume_count) VALUES(?, ?, ?)",
                {
                    Param::text(series.name),
                    optId(series.pubId),
                    Param::integer(series.volumeCount)
                }))
            return false;

        ResultSet rs;
        if (!db.query("SELECT LAST_INSERT_ID()", rs) || rs.rowCount() == 0)
            return false;

        newId = (int)rs.integer(0, 0);
        return true;
    }

    bool updateSeries(Database& db, const SeriesRow& series)
    {
        if (!db.execParams(
                "UPDATE series SET series_name = ?, pub_id = ?, volume_count = ? "
                " WHERE series_id = ?",
                {
                    Param::text(series.name),
                    optId(series.pubId),
                    Param::integer(series.volumeCount),
                    Param::integer(series.id)
                }))
            return false;

        return checkAffected(db);
    }

    bool deleteSeries(Database& db, int seriesId)
    {
        if (!db.execParams("DELETE FROM series WHERE series_id = ?",
                           { Param::integer(seriesId) }))
            return false;

        return checkAffected(db);
    }

    bool listBookAuthors(Database& db, const string& bookNo, vector<AuthorRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.queryParams(
                "SELECT a.author_id, a.author_name, ba.author_order "
                "  FROM book_author ba "
                "  JOIN author a ON a.author_id = ba.author_id "
                " WHERE ba.book_no = ? ORDER BY ba.author_order",
                { Param::text(bookNo) }, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            AuthorRow a;
            a.id = (int)rs.integer(i, "author_id");
            a.name = rs.text(i, "author_name");
            a.order = rs.integer(i, "author_order");
            out.push_back(a);
        }
        return true;
    }

    bool listBookKeywords(Database& db, const string& bookNo, vector<KeywordRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.queryParams(
                "SELECT k.keyword_id, k.keyword_name, bk.keyword_order "
                "  FROM book_keyword bk "
                "  JOIN keyword k ON k.keyword_id = bk.keyword_id "
                " WHERE bk.book_no = ? ORDER BY bk.keyword_order",
                { Param::text(bookNo) }, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            KeywordRow k;
            k.id = (int)rs.integer(i, "keyword_id");
            k.name = rs.text(i, "keyword_name");
            k.order = rs.integer(i, "keyword_order");
            out.push_back(k);
        }
        return true;
    }

    /* 取作者编号，没有就新建 */
    static bool ensureAuthor(Database& db, const string& name, long long& authorId)
    {
        ResultSet rs;
        if (!db.queryParams("SELECT author_id FROM author WHERE author_name = ?",
                            { Param::text(name) }, rs))
            return false;

        if (rs.rowCount() > 0)
        {
            authorId = rs.integer(0, 0);
            return true;
        }

        if (!db.execParams("INSERT INTO author(author_name) VALUES(?)",
                           { Param::text(name) }))
            return false;

        if (!db.query("SELECT LAST_INSERT_ID()", rs) || rs.rowCount() == 0)
            return false;

        authorId = rs.integer(0, 0);
        return true;
    }

    bool addAuthorToBook(Database& db, const string& bookNo, const string& authorName)
    {
        long long authorId = 0;
        if (!ensureAuthor(db, authorName, authorId))
            return false;

        /* 在 1~4 里找最小的空位，避开唯一键 uk_book_author_order */
        ResultSet used;
        if (!db.queryParams("SELECT author_order FROM book_author WHERE book_no = ?",
                            { Param::text(bookNo) }, used))
            return false;

        bool taken[5] = { false, false, false, false, false };
        for (size_t i = 0; i < used.rowCount(); ++i)
        {
            long long o = used.integer(i, 0);
            if (o >= 1 && o <= 4)
                taken[o] = true;
        }

        long long nextOrder = 0;
        for (int o = 1; o <= 4; ++o)
        {
            if (!taken[o])
            {
                nextOrder = o;
                break;
            }
        }

        if (nextOrder == 0)
        {
            db.clearError();
            return false;
        }

        return db.execParams(
            "INSERT INTO book_author(book_no, author_id, author_order) VALUES(?, ?, ?)",
            { Param::text(bookNo), Param::integer(authorId), Param::integer(nextOrder) });
    }

    static bool ensureKeyword(Database& db, const string& name, long long& keywordId)
    {
        ResultSet rs;
        if (!db.queryParams("SELECT keyword_id FROM keyword WHERE keyword_name = ?",
                            { Param::text(name) }, rs))
            return false;

        if (rs.rowCount() > 0)
        {
            keywordId = rs.integer(0, 0);
            return true;
        }

        if (!db.execParams("INSERT INTO keyword(keyword_name) VALUES(?)",
                           { Param::text(name) }))
            return false;

        if (!db.query("SELECT LAST_INSERT_ID()", rs) || rs.rowCount() == 0)
            return false;

        keywordId = rs.integer(0, 0);
        return true;
    }

    bool addKeywordToBook(Database& db, const string& bookNo, const string& keywordName)
    {
        long long keywordId = 0;
        if (!ensureKeyword(db, keywordName, keywordId))
            return false;

        ResultSet rs;
        if (!db.queryParams(
                "SELECT IFNULL(MAX(keyword_order), 0) + 1 FROM book_keyword WHERE book_no = ?",
                { Param::text(bookNo) }, rs))
            return false;

        long long nextOrder = rs.rowCount() > 0 ? rs.integer(0, 0) : 1;

        return db.execParams(
            "INSERT INTO book_keyword(book_no, keyword_id, keyword_order) VALUES(?, ?, ?)",
            { Param::text(bookNo), Param::integer(keywordId), Param::integer(nextOrder) });
    }

    bool removeAuthorFromBook(Database& db, const string& bookNo, const string& authorName)
    {
        if (!db.execParams(
            "DELETE FROM book_author "
            " WHERE book_no = ? "
            "   AND author_id = (SELECT author_id FROM author WHERE author_name = ?)",
            { Param::text(bookNo), Param::text(authorName) }))
            return false;

        return checkAffected(db);
    }

    bool removeKeywordFromBook(Database& db, const string& bookNo, const string& keywordName)
    {
        if (!db.execParams(
            "DELETE FROM book_keyword "
            " WHERE book_no = ? "
            "   AND keyword_id = (SELECT keyword_id FROM keyword WHERE keyword_name = ?)",
            { Param::text(bookNo), Param::text(keywordName) }))
            return false;

        return checkAffected(db);
    }

    /* ------------------------------------------------------------------ 库存 */

    bool stockIn(Database& db, const string& bookNo, int quantity, long long& newStock)
    {
        if (!db.execParams("CALL p_stock_in(?, ?)",
                           { Param::text(bookNo), Param::integer(quantity) }))
            return false;

        ResultSet rs;
        if (!db.queryParams("SELECT stock FROM book WHERE book_no = ?",
                            { Param::text(bookNo) }, rs) ||
            rs.rowCount() == 0)
            return false;

        newStock = rs.integer(0, 0);
        return true;
    }

    bool stockAdjust(Database& db, const string& bookNo, int newStock, string& msg)
    {
        /* p_stock_adjust：盘点改成绝对库存，跌破下限会触发缺书 */
        return db.callProc("p_stock_adjust",
                           { Param::text(bookNo), Param::integer(newStock) }, msg);
    }

    bool listLowStock(Database& db, vector<LowStockRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.query("SELECT book_no, title, stock, min_stock, need_qty "
                      "FROM v_low_stock ORDER BY book_no", rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            LowStockRow r;
            r.bookNo = rs.text(i, "book_no");
            r.title = rs.text(i, "title");
            r.stock = rs.integer(i, "stock");
            r.minStock = rs.integer(i, "min_stock");
            r.needQty = rs.integer(i, "need_qty");
            out.push_back(r);
        }
        return true;
    }

    bool checkMinStock(Database& db)
    {
        return db.exec("CALL p_check_min_stock()");
    }

    /* ------------------------------------------------------------------ 缺书 */

    bool listShortage(Database& db, vector<ShortageRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.query("SELECT shortage_id, book_no, book_title, supplier_name, "
                      "       quantity, reg_date, source, status "
                      "  FROM v_shortage_list ORDER BY shortage_id DESC", rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            ShortageRow s;
            s.id = rs.integer(i, "shortage_id");
            s.bookNo = rs.text(i, "book_no");
            s.bookTitle = rs.text(i, "book_title");
            s.supplierName = rs.text(i, "supplier_name");
            s.quantity = rs.integer(i, "quantity");
            s.regDate = rs.text(i, "reg_date");
            s.source = rs.text(i, "source");
            s.status = rs.text(i, "status");
            out.push_back(s);
        }
        return true;
    }

    bool addShortage(Database& db,
                     const string& bookNo,
                     int quantity,
                     int supplierId,
                     const string& customerId)
    {
        /* 书名、出版社从 book/publisher 带出来；书号不存在时插入 0 行 */
        if (!db.execParams(
                "INSERT INTO shortage(book_no, book_title, pub_name, supplier_id, "
                "                     quantity, source, customer_id) "
                "SELECT b.book_no, b.title, p.pub_name, ?, ?, '直接登记', ? "
                "  FROM book b JOIN publisher p ON p.pub_id = b.pub_id "
                " WHERE b.book_no = ?",
                {
                    optId(supplierId),
                    Param::integer(quantity),
                    optText(customerId),
                    Param::text(bookNo)
                }))
            return false;

        if (db.affectedRows() == 0)
        {
            db.clearError();
            return false;
        }
        return true;
    }

    /* ------------------------------------------------------------------ 采购 */

    bool generatePurchase(Database& db, int supplierId, string& poNo)
    {
        /* v2：无可采缺书直接 SIGNAL，不再生成空单 */
        return db.callProc("p_generate_purchase",
                           { Param::integer(supplierId) }, poNo);
    }

    bool receivePurchase(Database& db, const string& poNo, string& msg)
    {
        return db.callProc("p_receive_purchase",
                           { Param::text(poNo) }, msg);
    }

    bool listPurchaseOrders(Database& db, vector<PurchaseOrderRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.query(
                "SELECT po.po_no, s.supplier_name, po.order_date, po.status, po.total_amount "
                "  FROM purchase_order po "
                "  JOIN supplier s ON s.supplier_id = po.supplier_id "
                " ORDER BY po.po_no DESC", rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            PurchaseOrderRow r;
            r.poNo = rs.text(i, "po_no");
            r.supplierName = rs.text(i, "supplier_name");
            r.orderDate = rs.text(i, "order_date");
            r.status = rs.text(i, "status");
            r.totalAmount = rs.text(i, "total_amount");
            out.push_back(r);
        }
        return true;
    }

    bool listPurchaseItems(Database& db, const string& poNo, vector<PurchaseItemRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.queryParams(
                "SELECT book_no, title, quantity, purchase_price, amount "
                "  FROM v_purchase_detail WHERE po_no = ? ORDER BY book_no",
                { Param::text(poNo) }, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            PurchaseItemRow r;
            r.bookNo = rs.text(i, "book_no");
            r.title = rs.text(i, "title");
            r.quantity = rs.integer(i, "quantity");
            r.purchasePrice = rs.text(i, "purchase_price");
            r.amount = rs.text(i, "amount");
            out.push_back(r);
        }
        return true;
    }

    /* ---------------------------------------------------------------- 供应商 */

    bool listSuppliers(Database& db, vector<SupplierRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.query("SELECT supplier_id, supplier_name, contact, phone, email, address "
                      "FROM supplier ORDER BY supplier_id", rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            SupplierRow s;
            s.id = (int)rs.integer(i, "supplier_id");
            s.name = rs.text(i, "supplier_name");
            s.contact = rs.text(i, "contact");
            s.phone = rs.text(i, "phone");
            s.email = rs.text(i, "email");
            s.address = rs.text(i, "address");
            out.push_back(s);
        }
        return true;
    }

    bool addSupplier(Database& db, const SupplierRow& supplier, int& newId)
    {
        std::string outId;
        if (!db.callProc("p_supplier_add",
                {
                    Param::text(supplier.name),
                    optText(supplier.contact),
                    optText(supplier.phone),
                    optText(supplier.email),
                    optText(supplier.address)
                },
                outId))
            return false;

        newId = atoi(outId.c_str());
        return true;
    }

    bool updateSupplier(Database& db, const SupplierRow& supplier)
    {
        std::string msg;
        return db.callProc("p_supplier_update",
            {
                Param::integer(supplier.id),
                Param::text(supplier.name),
                optText(supplier.contact),
                optText(supplier.phone),
                optText(supplier.email),
                optText(supplier.address)
            },
            msg);
    }

    bool deleteSupplier(Database& db, int supplierId)
    {
        std::string msg;
        return db.callProc("p_supplier_delete", { Param::integer(supplierId) }, msg);
    }

    bool listBookSupplies(Database& db, const string& bookNo, vector<SupplyRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.queryParams(
                "SELECT bs.book_no, b.title, bs.supplier_id, bs.supply_price, bs.lead_days "
                "  FROM book_supplier bs JOIN book b ON b.book_no = bs.book_no "
                " WHERE bs.book_no = ? ORDER BY bs.supplier_id",
                { Param::text(bookNo) }, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            SupplyRow r;
            r.bookNo = rs.text(i, "book_no");
            r.title = rs.text(i, "title");
            r.supplierId = (int)rs.integer(i, "supplier_id");
            r.supplyPrice = rs.text(i, "supply_price");
            r.leadDays = rs.integer(i, "lead_days");
            out.push_back(r);
        }
        return true;
    }

    bool upsertBookSupply(Database& db, const string& bookNo, int supplierId,
                          double supplyPrice, int leadDays)
    {
        std::string msg;
        return db.callProc("p_supply_upsert",
            {
                Param::text(bookNo),
                Param::integer(supplierId),
                Param::real(supplyPrice),
                Param::integer(leadDays)
            },
            msg);
    }

    /* ------------------------------------------------------------------ 订单 */

    bool listOrders(Database& db, const string& customerId, vector<OrderRow>& out)
    {
        out.clear();

        string sql =
            "SELECT o.order_no, o.order_date, o.customer_id, c.name AS customer_name, "
            "       o.status, o.total_amount, o.paid_amount "
            "  FROM orders o JOIN customer c ON c.customer_id = o.customer_id ";

        vector<Param> params;
        if (!customerId.empty())
        {
            sql += " WHERE o.customer_id = ? ";
            params.push_back(Param::text(customerId));
        }
        sql += " ORDER BY o.order_no DESC";

        ResultSet rs;
        if (!db.queryParams(sql, params, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            OrderRow r;
            r.orderNo = rs.text(i, "order_no");
            r.orderDate = rs.text(i, "order_date");
            r.customerId = rs.text(i, "customer_id");
            r.customerName = rs.text(i, "customer_name");
            r.status = rs.text(i, "status");
            r.totalAmount = rs.text(i, "total_amount");
            r.paidAmount = rs.text(i, "paid_amount");
            out.push_back(r);
        }
        return true;
    }

    bool listOrderItems(Database& db, const string& orderNo, vector<OrderItemRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.queryParams(
                "SELECT book_no, title, quantity, unit_price, discount, amount "
                "  FROM v_order_detail WHERE order_no = ? ORDER BY book_no",
                { Param::text(orderNo) }, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            OrderItemRow r;
            r.bookNo = rs.text(i, "book_no");
            r.title = rs.text(i, "title");
            r.quantity = rs.integer(i, "quantity");
            r.unitPrice = rs.text(i, "unit_price");
            r.discount = rs.text(i, "discount");
            r.amount = rs.text(i, "amount");
            out.push_back(r);
        }
        return true;
    }

    bool createOrder(Database& db, const string& orderNo, const string& customerId,
                     const string& shipAddress, const vector<NewOrderItem>& items)
    {
        if (items.empty())
        {
            db.clearError();
            return false;
        }

        if (!db.exec("START TRANSACTION"))
            return false;

        if (!db.execParams(
                "INSERT INTO orders(order_no, customer_id, ship_address) VALUES(?, ?, ?)",
                { Param::text(orderNo), Param::text(customerId), optText(shipAddress) }))
        {
            db.exec("ROLLBACK");
            return false;
        }

        for (const auto& it : items)
        {
            /* 单价、折扣、小计由 trg_order_item_before 自动写入 */
            if (!db.execParams(
                    "INSERT INTO order_item(order_no, book_no, quantity) VALUES(?, ?, ?)",
                    { Param::text(orderNo), Param::text(it.bookNo), Param::integer(it.quantity) }))
            {
                db.exec("ROLLBACK");
                return false;
            }
        }

        return db.exec("COMMIT");
    }

    bool shipOrder(Database& db, const string& orderNo, string& msg)
    {
        return db.callProc("p_ship_order", { Param::text(orderNo) }, msg);
    }

    bool cancelOrder(Database& db, const string& orderNo, string& msg)
    {
        return db.callProc("p_cancel_order", { Param::text(orderNo) }, msg);
    }

    bool listShipments(Database& db, const string& orderNo, vector<ShipmentRow>& out)
    {
        out.clear();

        /* v_shipment_detail：发货单 + 订单 + 客户 + 书目 */
        string sql =
            "SELECT ship_no, order_no, ship_date, express_no, status, amount, "
            "       customer_id, customer_name, book_no, title, quantity "
            "  FROM v_shipment_detail ";

        vector<Param> params;
        if (!orderNo.empty())
        {
            sql += " WHERE order_no = ? ";
            params.push_back(Param::text(orderNo));
        }
        sql += " ORDER BY ship_no DESC, book_no";

        ResultSet rs;
        if (!db.queryParams(sql, params, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            ShipmentRow r;
            r.shipNo = rs.text(i, "ship_no");
            r.orderNo = rs.text(i, "order_no");
            r.shipDate = rs.text(i, "ship_date");
            r.expressNo = rs.text(i, "express_no");
            r.status = rs.text(i, "status");
            r.amount = rs.text(i, "amount");
            r.customerId = rs.text(i, "customer_id");
            r.customerName = rs.text(i, "customer_name");
            r.bookNo = rs.text(i, "book_no");
            r.title = rs.text(i, "title");
            r.quantity = rs.integer(i, "quantity");
            out.push_back(r);
        }
        return true;
    }

    /* ------------------------------------------------------------------ 客户 */

    bool listCustomers(Database& db, vector<CustomerRow>& out)
    {
        out.clear();
        ResultSet rs;
        if (!db.query("SELECT customer_id, name, balance, credit_level, total_buy "
                      "FROM customer ORDER BY customer_id", rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            CustomerRow c;
            c.id = rs.text(i, "customer_id");
            c.name = rs.text(i, "name");
            c.balance = rs.text(i, "balance");
            c.creditLevel = rs.text(i, "credit_level");
            c.totalBuy = rs.text(i, "total_buy");
            out.push_back(c);
        }
        return true;
    }

    bool listCustomerSummary(Database& db, vector<CustomerSummaryRow>& out)
    {
        out.clear();

        /* v_customer_summary：信用等级、折扣、订单数、订单总额 */
        ResultSet rs;
        if (!db.query(
                "SELECT customer_id, name, balance, credit_level, discount, "
                "       order_count, order_amount, total_buy "
                "  FROM v_customer_summary ORDER BY customer_id", rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            CustomerSummaryRow r;
            r.id = rs.text(i, "customer_id");
            r.name = rs.text(i, "name");
            r.balance = rs.text(i, "balance");
            r.creditLevel = rs.text(i, "credit_level");
            r.discount = rs.text(i, "discount");
            r.orderCount = rs.integer(i, "order_count");
            r.orderAmount = rs.text(i, "order_amount");
            r.totalBuy = rs.text(i, "total_buy");
            out.push_back(r);
        }
        return true;
    }

    bool listBalanceLog(Database& db, const string& customerId, vector<BalanceLogRow>& out)
    {
        out.clear();

        string sql =
            "SELECT log_id, customer_id, change_amount, balance_after, "
            "       type, order_no, memo, created_at "
            "  FROM balance_log ";

        vector<Param> params;
        if (!customerId.empty())
        {
            sql += " WHERE customer_id = ? ";
            params.push_back(Param::text(customerId));
        }
        sql += " ORDER BY log_id DESC";

        ResultSet rs;
        if (!db.queryParams(sql, params, rs))
            return false;

        for (size_t i = 0; i < rs.rowCount(); ++i)
        {
            BalanceLogRow r;
            r.id = rs.integer(i, "log_id");
            r.customerId = rs.text(i, "customer_id");
            r.changeAmount = rs.text(i, "change_amount");
            r.balanceAfter = rs.text(i, "balance_after");
            r.type = rs.text(i, "type");
            r.orderNo = rs.text(i, "order_no");
            r.memo = rs.text(i, "memo");
            r.createdAt = rs.text(i, "created_at");
            out.push_back(r);
        }
        return true;
    }

    bool adjustCredit(Database& db)
    {
        /* p_adjust_credit：按 total_buy 重算信用等级（会写 customer.credit_level） */
        return db.exec("CALL p_adjust_credit()");
    }

    bool addBalance(Database& db, const string& customerId, double amount,
                    const string& memo, string& msg)
    {
        return db.callProc("p_add_balance",
                           { Param::text(customerId), Param::real(amount), Param::text(memo) },
                           msg);
    }
}
