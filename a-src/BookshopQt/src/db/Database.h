#pragma once

/*
 * Database.h —— ODBC 数据库访问层（v2 契约）
 *
 * 设计要点：
 * 1. 只用 ODBC API，不依赖 Qt / MFC，后续可直接在 Qt 工程里复用。
 * 2. 支持参数绑定（? 占位符），避免拼接 SQL 导致的引号注入。
 * 3. 支持结果集（列名 + 行 + NULL 区分）。
 * 4. 支持存储过程：CALL 过程(?, @out) + SELECT @out，对应 v2 的
 *    p_ship_order / p_generate_purchase / p_receive_purchase / p_cancel_order / p_add_balance。
 * 5. 所有字符串按 UTF-8 收发，控制台用 CP_UTF8 输出即可正常显示中文。
 */

/* windows.h 会定义 min/max 宏，和 Qt/std 冲突，先关掉 */
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <string>
#include <vector>

/* 一个单元格：区分 NULL 与空字符串 */
struct DbValue
{
    bool isNull = true;
    std::string text;
};

/* 查询结果 */
class ResultSet
{
public:
    std::vector<std::string> columns;
    std::vector<std::vector<DbValue>> rows;

    void clear();
    size_t rowCount() const { return rows.size(); }
    size_t colCount() const { return columns.size(); }

    int indexOf(const std::string& name) const;

    bool isNull(size_t r, size_t c) const;
    const std::string& text(size_t r, size_t c) const;
    const std::string& text(size_t r, const std::string& name) const;

    long long integer(size_t r, size_t c) const;
    long long integer(size_t r, const std::string& name) const;
    double real(size_t r, size_t c) const;
    double real(size_t r, const std::string& name) const;

private:
    static const std::string empty_;
};

/* SQL 参数 */
struct Param
{
    enum Type { Null, Text, Int, Real } type = Null;
    std::string s;
    long long i = 0;
    double d = 0.0;

    static Param null();
    static Param text(const std::string& v);
    static Param integer(long long v);
    static Param real(double v);
};

class Database
{
public:
    Database();
    ~Database();

    bool connect(const std::string& dsn,
                 const std::string& user,
                 const std::string& password,
                 const std::string& database);

    void disconnect();
    bool isConnected() const;

    /* 无结果集执行（INSERT/UPDATE/DELETE/CALL 无 OUT 的过程） */
    bool exec(const std::string& sql);
    bool execParams(const std::string& sql, const std::vector<Param>& params);

    /* 查询 */
    bool query(const std::string& sql, ResultSet& rs);
    bool queryParams(const std::string& sql, const std::vector<Param>& params, ResultSet& rs);

    /* 存储过程：in 为 IN 参数，outValue 接收唯一 OUT 参数 */
    bool callProc(const std::string& procName,
                  const std::vector<Param>& inParams,
                  std::string& outValue);

    /* 上一条语句影响行数；INSERT 后自增主键 */
    long long affectedRows() const { return affectedRows_; }

    const std::string& lastError() const { return lastError_; }
    void clearError() { lastError_.clear(); }
    void setLastError(const std::string& msg) { lastError_ = msg; }

private:
    SQLHENV env_ = SQL_NULL_HENV;
    SQLHDBC dbc_ = SQL_NULL_HDBC;
    long long affectedRows_ = 0;
    std::string lastError_;

    void setError(SQLSMALLINT handleType, SQLHANDLE handle);
    bool runStatement(const std::string& sql,
                      const std::vector<Param>* params,
                      ResultSet* rs,
                      bool wantRows);
};
