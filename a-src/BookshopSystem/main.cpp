#include "Database.h"
#include "Dao.h"
#include "SelfTest.h"

#include <windows.h>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

/* ------------------------------------------------------------------ 环境 */

static void initConsole()
{
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
}

static string exeDir()
{
    char path[MAX_PATH] = { 0 };
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    string p = path;
    size_t pos = p.find_last_of("\\/");
    return pos == string::npos ? "." : p.substr(0, pos);
}

/* 读取 config.ini（dsn/user/password/database），避免密码硬编码 */
static map<string, string> loadConfig()
{
    map<string, string> cfg;
    const string candidates[] = { "config.ini", exeDir() + "\\config.ini" };

    for (const auto& file : candidates)
    {
        ifstream in(file);
        if (!in)
            continue;

        string line;
        bool firstLine = true;
        while (getline(in, line))
        {
            /* 去掉 UTF-8 BOM，避免记事本保存后第一个键读不到 */
            if (firstLine && line.size() >= 3 &&
                (unsigned char)line[0] == 0xEF &&
                (unsigned char)line[1] == 0xBB &&
                (unsigned char)line[2] == 0xBF)
                line.erase(0, 3);
            firstLine = false;

            if (line.empty() || line[0] == '#' || line[0] == ';')
                continue;
            size_t eq = line.find('=');
            if (eq == string::npos)
                continue;

            string key = line.substr(0, eq);
            string val = line.substr(eq + 1);
            auto trim = [](string& s) {
                while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\t'))
                    s.pop_back();
                size_t b = s.find_first_not_of(" \t");
                if (b == string::npos) s.clear(); else s.erase(0, b);
            };
            trim(key);
            trim(val);
            cfg[key] = val;
        }
        return cfg;
    }
    return cfg;
}

/* ------------------------------------------------------------------ 输入 */

static bool readLine(string& out)
{
    if (!getline(cin, out))
        return false;
    while (!out.empty() && (out.back() == '\r' || out.back() == '\n'))
        out.pop_back();
    return true;
}

static bool askLine(const string& prompt, string& out)
{
    cout << prompt;
    return readLine(out);
}

static bool askInt(const string& prompt, int& out)
{
    string s;
    if (!askLine(prompt, s))
        return false;
    out = atoi(s.c_str());
    return true;
}

static bool askDouble(const string& prompt, double& out)
{
    string s;
    if (!askLine(prompt, s))
        return false;
    out = atof(s.c_str());
    return true;
}

static void pause()
{
    cout << "\n按回车继续...";
    string s;
    readLine(s);
}

static void printError(Database& db, const string& what)
{
    cout << "[失败] " << what;
    if (!db.lastError().empty())
        cout << "：" << db.lastError();
    cout << "\n";
}

/* ------------------------------------------------------------------ 输出 */

static void printBooks(const vector<BookRow>& books)
{
    if (books.empty())
    {
        cout << "（没有书目）\n";
        return;
    }

    cout << left
         << setw(16) << "书号" << setw(24) << "书名" << setw(18) << "出版社"
         << setw(8) << "定价" << setw(6) << "库存" << setw(8) << "状态"
         << setw(16) << "作者" << "关键字\n";
    cout << string(110, '-') << "\n";

    for (const auto& b : books)
    {
        cout << left
             << setw(16) << b.bookNo
             << setw(24) << b.title
             << setw(18) << b.pubName
             << setw(8) << b.price
             << setw(6) << b.stock
             << setw(8) << (b.stockFlag.empty() ? "-" : b.stockFlag)
             << setw(16) << (b.authors.empty() ? "-" : b.authors)
             << (b.keywords.empty() ? "-" : b.keywords) << "\n";
    }
}

/* ------------------------------------------------------------------ 图书 */

static void menuBooks(Database& db)
{
    while (true)
    {
        system("cls");
        cout << "===== 图书目录管理 =====\n"
             << "1. 浏览 / 搜索书目\n"
             << "2. 查看某本书详情（作者、关键字）\n"
             << "3. 新增图书\n"
             << "4. 修改图书\n"
             << "5. 删除图书\n"
             << "6. 给图书加作者 / 关键字\n"
             << "7. 移除作者 / 关键字\n"
             << "8. 可售书目（v_available_book，只看有货）\n"
             << "0. 返回\n";

        int choice = 0;
        if (!askInt("请选择：", choice))
            return;

        if (choice == 0)
            return;

        if (choice == 1)
        {
            string kw;
            askLine("输入关键字（书名/书号/作者/关键字，空=全部）：", kw);

            vector<BookRow> books;
            if (dao::listBooks(db, kw, books))
                printBooks(books);
            else
                printError(db, "查询书目");
            pause();
        }
        else if (choice == 2)
        {
            string bookNo;
            askLine("书号：", bookNo);

            BookRow b;
            if (!dao::getBook(db, bookNo, b))
            {
                printError(db, "该书号不存在");
                pause();
                continue;
            }

            cout << "\n书号：" << b.bookNo << "\n书名：" << b.title
                 << "\n出版社：" << b.pubName << "\n定价：" << b.price
                 << "\n库存：" << b.stock << "（下限 " << b.minStock << "）"
                 << "\n丛书：" << b.seriesName
                 << "\n关键字：" << (b.keywords.empty() ? "-" : b.keywords) << "\n";

            vector<AuthorRow> authors;
            if (dao::listBookAuthors(db, bookNo, authors))
            {
                cout << "作者：";
                for (size_t i = 0; i < authors.size(); ++i)
                {
                    if (i) cout << " / ";
                    cout << authors[i].name;
                }
                cout << "\n";
            }
            pause();
        }
        else if (choice == 3)
        {
            BookInput in;
            askLine("书号（ISBN）：", in.bookNo);
            askLine("书名：", in.title);
            askInt("出版社编号（1=清华 2=人邮 ...）：", in.pubId);
            askDouble("定价：", in.price);
            askInt("初始库存：", in.stock);
            askInt("最低存书量：", in.minStock);
            askLine("存放位置（可空）：", in.locationCode);
            askLine("出版日期 YYYY-MM-DD（可空）：", in.publishDate);

            if (dao::addBook(db, in))
                cout << "[成功] 已新增图书 " << in.bookNo << "\n";
            else
                printError(db, "新增图书");
            pause();
        }
        else if (choice == 4)
        {
            BookInput in;
            askLine("要修改的书号：", in.bookNo);
            askLine("新书名：", in.title);
            askInt("出版社编号：", in.pubId);
            askDouble("定价：", in.price);
            askInt("最低存书量：", in.minStock);
            askLine("存放位置（可空）：", in.locationCode);
            askLine("出版日期 YYYY-MM-DD（可空）：", in.publishDate);

            if (dao::updateBook(db, in))
                cout << "[成功] 已修改（库存请用库存模块入库调整）\n";
            else
                printError(db, "修改图书");
            pause();
        }
        else if (choice == 5)
        {
            string bookNo;
            askLine("要删除的书号：", bookNo);
            cout << "确认删除？(y/N)：";
            string ok;
            readLine(ok);
            if (ok != "y" && ok != "Y")
                continue;

            if (dao::deleteBook(db, bookNo))
                cout << "[成功] 已删除（有订单/缺书引用时会失败并提示）\n";
            else
                printError(db, "删除图书");
            pause();
        }
        else if (choice == 6)
        {
            string bookNo, name;
            askLine("书号：", bookNo);
            cout << "1 加作者  2 加关键字：";
            int kind = 0;
            askInt("", kind);
            askLine("名称：", name);

            bool ok = (kind == 1) ? dao::addAuthorToBook(db, bookNo, name)
                                  : dao::addKeywordToBook(db, bookNo, name);
            if (ok)
                cout << "[成功] 已添加\n";
            else
                printError(db, "添加（一书最多4位作者、10个关键字）");
            pause();
        }
        else if (choice == 7)
        {
            string bookNo, name;
            askLine("书号：", bookNo);
            cout << "1 移除作者  2 移除关键字：";
            int kind = 0;
            askInt("", kind);
            askLine("名称：", name);

            bool ok = (kind == 1) ? dao::removeAuthorFromBook(db, bookNo, name)
                                  : dao::removeKeywordFromBook(db, bookNo, name);
            if (ok)
                cout << "[成功] 已移除\n";
            else
                printError(db, "移除");
            pause();
        }
        else if (choice == 8)
        {
            string kw;
            askLine("输入关键字（空=全部有货书目）：", kw);

            vector<BookRow> books;
            if (dao::listAvailableBooks(db, kw, books))
                printBooks(books);
            else
                printError(db, "查询可售书目");
            pause();
        }
    }
}

/* ------------------------------------------------------------------ 库存 */

static void menuStock(Database& db)
{
    while (true)
    {
        system("cls");
        cout << "===== 库存管理 =====\n"
             << "1. 图书入库（p_stock_in，自动解决该书缺书）\n"
             << "2. 低库存预警\n"
             << "3. 全库检查最低存书量（p_check_min_stock）\n"
             << "0. 返回\n";

        int choice = 0;
        if (!askInt("请选择：", choice))
            return;
        if (choice == 0)
            return;

        if (choice == 1)
        {
            string bookNo;
            int qty = 0;
            askLine("书号：", bookNo);
            askInt("入库数量：", qty);

            long long stock = 0;
            if (dao::stockIn(db, bookNo, qty, stock))
                cout << "[成功] 入库 " << qty << "，当前库存 " << stock << "\n";
            else
                printError(db, "入库");
            pause();
        }
        else if (choice == 2)
        {
            vector<LowStockRow> rows;
            if (!dao::listLowStock(db, rows))
            {
                printError(db, "查询低库存");
                pause();
                continue;
            }

            if (rows.empty())
                cout << "（没有低于下限的图书）\n";
            else
                for (const auto& r : rows)
                    cout << r.bookNo << " | " << r.title
                         << " | 库存 " << r.stock << " / 下限 " << r.minStock
                         << " | 建议补 " << r.needQty << "\n";
            pause();
        }
        else if (choice == 3)
        {
            if (dao::checkMinStock(db))
                cout << "[成功] 已检查，新产生的缺书可在缺书模块查看\n";
            else
                printError(db, "检查最低存书量");
            pause();
        }
    }
}

/* ------------------------------------------------------------------ 缺书 */

static void menuShortage(Database& db)
{
    while (true)
    {
        system("cls");
        cout << "===== 缺书登记 =====\n"
             << "1. 查看待处理缺书\n"
             << "2. 登记缺书\n"
             << "0. 返回\n";

        int choice = 0;
        if (!askInt("请选择：", choice))
            return;
        if (choice == 0)
            return;

        if (choice == 1)
        {
            vector<ShortageRow> rows;
            if (!dao::listShortage(db, rows))
            {
                printError(db, "查询缺书");
                pause();
                continue;
            }

            if (rows.empty())
                cout << "（没有未解决的缺书）\n";
            else
                for (const auto& r : rows)
                    cout << "#" << r.id << " | " << r.bookNo << " | " << r.bookTitle
                         << " | 缺 " << r.quantity << " 本 | 来源 " << r.source
                         << " | " << r.status << "\n";
            pause();
        }
        else if (choice == 2)
        {
            string bookNo, customer;
            int qty = 0, supplierId = 0;
            askLine("书号：", bookNo);
            askInt("缺书数量：", qty);
            askInt("指定供应商编号（0=不指定）：", supplierId);
            askLine("顾客编号（可空）：", customer);

            if (dao::addShortage(db, bookNo, qty, supplierId, customer))
                cout << "[成功] 已登记（同一本书未解决前不能重复登记）\n";
            else
                printError(db, "登记缺书");
            pause();
        }
    }
}

/* ------------------------------------------------------------------ 采购 */

static void menuPurchase(Database& db)
{
    while (true)
    {
        system("cls");
        cout << "===== 采购管理 =====\n"
             << "1. 生成采购单（p_generate_purchase）\n"
             << "2. 采购到货（p_receive_purchase）\n"
             << "3. 采购单列表\n"
             << "4. 查看采购单明细\n"
             << "0. 返回\n";

        int choice = 0;
        if (!askInt("请选择：", choice))
            return;
        if (choice == 0)
            return;

        if (choice == 1)
        {
            int supplierId = 0;
            askInt("供应商编号：", supplierId);

            string poNo;
            if (dao::generatePurchase(db, supplierId, poNo))
                cout << "[成功] 已生成采购单 " << poNo << "\n";
            else
                printError(db, "生成采购单（没有可采缺书时会报错，这是 v2 的预期行为）");
            pause();
        }
        else if (choice == 2)
        {
            string poNo, msg;
            askLine("采购单号：", poNo);

            if (dao::receivePurchase(db, poNo, msg))
                cout << "[成功] " << msg << "\n";
            else
                printError(db, "到货处理");
            pause();
        }
        else if (choice == 3)
        {
            vector<PurchaseOrderRow> rows;
            if (!dao::listPurchaseOrders(db, rows))
            {
                printError(db, "查询采购单");
                pause();
                continue;
            }
            for (const auto& r : rows)
                cout << r.poNo << " | " << r.supplierName << " | " << r.orderDate
                     << " | " << r.status << " | " << r.totalAmount << "\n";
            pause();
        }
        else if (choice == 4)
        {
            string poNo;
            askLine("采购单号：", poNo);

            vector<PurchaseItemRow> rows;
            if (!dao::listPurchaseItems(db, poNo, rows))
            {
                printError(db, "查询采购明细");
                pause();
                continue;
            }
            for (const auto& r : rows)
                cout << r.bookNo << " | " << r.title << " | " << r.quantity
                     << " 本 × " << r.purchasePrice << " = " << r.amount << "\n";
            pause();
        }
    }
}

/* ---------------------------------------------------------------- 供应商 */

static void menuSupplier(Database& db)
{
    while (true)
    {
        system("cls");
        cout << "===== 供应商管理 =====\n"
             << "1. 供应商列表\n"
             << "2. 新增供应商\n"
             << "3. 修改供应商\n"
             << "4. 删除供应商\n"
             << "5. 查看某本书的供货关系\n"
             << "6. 设置供货价 / 到货周期\n"
             << "0. 返回\n";

        int choice = 0;
        if (!askInt("请选择：", choice))
            return;
        if (choice == 0)
            return;

        if (choice == 1)
        {
            vector<SupplierRow> rows;
            if (!dao::listSuppliers(db, rows))
            {
                printError(db, "查询供应商");
                pause();
                continue;
            }
            for (const auto& s : rows)
                cout << s.id << " | " << s.name << " | " << s.contact
                     << " | " << s.phone << " | " << s.address << "\n";
            pause();
        }
        else if (choice == 2)
        {
            SupplierRow s;
            askLine("供应商名称：", s.name);
            askLine("联系人：", s.contact);
            askLine("电话：", s.phone);
            askLine("邮箱：", s.email);
            askLine("地址：", s.address);

            int id = 0;
            if (dao::addSupplier(db, s, id))
                cout << "[成功] 新供应商编号 " << id << "\n";
            else
                printError(db, "新增供应商");
            pause();
        }
        else if (choice == 3)
        {
            SupplierRow s;
            askInt("供应商编号：", s.id);
            askLine("名称：", s.name);
            askLine("联系人：", s.contact);
            askLine("电话：", s.phone);
            askLine("邮箱：", s.email);
            askLine("地址：", s.address);

            if (dao::updateSupplier(db, s))
                cout << "[成功] 已修改\n";
            else
                printError(db, "修改供应商");
            pause();
        }
        else if (choice == 4)
        {
            int id = 0;
            askInt("供应商编号：", id);
            if (dao::deleteSupplier(db, id))
                cout << "[成功] 已删除（有采购单/供货关系时会失败）\n";
            else
                printError(db, "删除供应商");
            pause();
        }
        else if (choice == 5)
        {
            string bookNo;
            askLine("书号：", bookNo);

            vector<SupplyRow> rows;
            if (!dao::listBookSupplies(db, bookNo, rows))
            {
                printError(db, "查询供货关系");
                pause();
                continue;
            }
            for (const auto& r : rows)
                cout << "供应商 " << r.supplierId << " | 供货价 " << r.supplyPrice
                     << " | 到货 " << r.leadDays << " 天\n";
            pause();
        }
        else if (choice == 6)
        {
            string bookNo;
            int supplierId = 0, leadDays = 7;
            double price = 0;
            askLine("书号：", bookNo);
            askInt("供应商编号：", supplierId);
            askDouble("供货价：", price);
            askInt("到货周期（天）：", leadDays);

            if (dao::upsertBookSupply(db, bookNo, supplierId, price, leadDays))
                cout << "[成功] 已保存供货关系\n";
            else
                printError(db, "保存供货关系");
            pause();
        }
    }
}

/* ------------------------------------------------------------------ 主程序 */

int main(int argc, char** argv)
{
    initConsole();

    auto cfg = loadConfig();
    if (cfg.empty())
    {
        cout << "未找到 config.ini，请在程序目录下创建：\n"
             << "dsn=Bookshop_ODBC\n"
             << "user=root\n"
             << "password=你的密码\n"
             << "database=bookshop\n";
        system("pause");
        return 1;
    }

    Database db;
    cout << "正在连接 " << cfg["dsn"] << " / " << cfg["database"] << " ...\n";

    if (!db.connect(cfg["dsn"], cfg["user"], cfg["password"], cfg["database"]))
    {
        cout << "[失败] 数据库连接失败：" << db.lastError() << "\n";
        system("pause");
        return 1;
    }

    cout << "[成功] 数据库已连接\n\n";

    if (argc > 1 && string(argv[1]) == "--selftest")
    {
        runSelfTest(db);
        db.disconnect();
        system("pause");
        return 0;
    }

    /* 登录（staff 表，密码 SHA-256 由 MySQL 校验） */
    Staff staff;
    bool logged = false;
    for (int attempt = 0; attempt < 3 && !logged; ++attempt)
    {
        string id, pwd;
        askLine("员工账号：", id);
        askLine("密码：", pwd);

        if (dao::login(db, id, pwd, staff))
        {
            logged = true;
            break;
        }
        cout << "账号或密码错误（演示账号：admin / 123456）\n";
    }

    if (!logged)
    {
        cout << "登录失败，程序退出。\n";
        db.disconnect();
        system("pause");
        return 1;
    }

    cout << "\n欢迎，" << staff.name << "（" << staff.role << "）\n";

    while (true)
    {
        system("cls");
        cout << "===== 网上书店管理系统（A 端）=====\n"
             << "当前用户：" << staff.name << "（" << staff.role << "）\n"
             << "--------------------------------\n"
             << "1. 图书目录管理\n"
             << "2. 库存管理\n"
             << "3. 缺书登记\n"
             << "4. 采购管理\n"
             << "5. 供应商管理\n"
             << "0. 退出\n";

        int choice = 0;
        if (!askInt("请选择：", choice))
            break;

        switch (choice)
        {
        case 1: menuBooks(db); break;
        case 2: menuStock(db); break;
        case 3: menuShortage(db); break;
        case 4: menuPurchase(db); break;
        case 5: menuSupplier(db); break;
        case 0: db.disconnect(); return 0;
        default: break;
        }
    }

    db.disconnect();
    return 0;
}
