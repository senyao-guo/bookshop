#include "Database.h"

#include <cstdlib>
#include <cstring>
#include <cwchar>

#ifdef _MSC_VER
#pragma comment(lib, "odbc32.lib")
#endif

using namespace std;

const string ResultSet::empty_;

/* ---------------------------------------------------------------- 编码转换 */

static wstring toWide(const string& s)
{
    if (s.empty())
        return wstring();

    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0)
        return wstring();

    wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

static string toUtf8(const wstring& w)
{
    if (w.empty())
        return string();

    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(),
                                nullptr, 0, nullptr, nullptr);
    if (n <= 0)
        return string();

    string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(),
                        &s[0], n, nullptr, nullptr);
    return s;
}

/* ------------------------------------------------------------------ ResultSet */

void ResultSet::clear()
{
    columns.clear();
    rows.clear();
}

int ResultSet::indexOf(const string& name) const
{
    for (size_t i = 0; i < columns.size(); ++i)
        if (columns[i] == name)
            return (int)i;
    return -1;
}

bool ResultSet::isNull(size_t r, size_t c) const
{
    if (r >= rows.size() || c >= rows[r].size())
        return true;
    return rows[r][c].isNull;
}

const string& ResultSet::text(size_t r, size_t c) const
{
    if (r >= rows.size() || c >= rows[r].size())
        return empty_;
    return rows[r][c].text;
}

const string& ResultSet::text(size_t r, const string& name) const
{
    int c = indexOf(name);
    if (c < 0)
        return empty_;
    return text(r, (size_t)c);
}

long long ResultSet::integer(size_t r, size_t c) const
{
    const string& s = text(r, c);
    return s.empty() ? 0 : std::strtoll(s.c_str(), nullptr, 10);
}

long long ResultSet::integer(size_t r, const string& name) const
{
    int c = indexOf(name);
    return c < 0 ? 0 : integer(r, (size_t)c);
}

double ResultSet::real(size_t r, size_t c) const
{
    const string& s = text(r, c);
    return s.empty() ? 0.0 : atof(s.c_str());
}

double ResultSet::real(size_t r, const string& name) const
{
    int c = indexOf(name);
    return c < 0 ? 0.0 : real(r, (size_t)c);
}

/* -------------------------------------------------------------------- Param */

Param Param::null()
{
    Param p;
    p.type = Null;
    return p;
}

Param Param::text(const string& v)
{
    Param p;
    p.type = Text;
    p.s = v;
    return p;
}

Param Param::integer(long long v)
{
    Param p;
    p.type = Int;
    p.i = v;
    return p;
}

Param Param::real(double v)
{
    Param p;
    p.type = Real;
    p.d = v;
    return p;
}

/* ----------------------------------------------------------------- Database */

Database::Database()
{
}

Database::~Database()
{
    disconnect();
}

bool Database::connect(const string& dsn,
                       const string& user,
                       const string& password,
                       const string& database)
{
    if (isConnected())
        return true;

    SQLRETURN ret = SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &env_);
    if (!SQL_SUCCEEDED(ret))
    {
        lastError_ = "创建 ODBC 环境句柄失败";
        return false;
    }

    SQLSetEnvAttr(env_, SQL_ATTR_ODBC_VERSION, (SQLPOINTER)SQL_OV_ODBC3, 0);

    ret = SQLAllocHandle(SQL_HANDLE_DBC, env_, &dbc_);
    if (!SQL_SUCCEEDED(ret))
    {
        lastError_ = "创建数据库连接句柄失败";
        disconnect();
        return false;
    }

    wstring wdsn = toWide(dsn);
    wstring wuser = toWide(user);
    wstring wpass = toWide(password);

    ret = SQLConnectW(dbc_,
                      (SQLWCHAR*)wdsn.c_str(), SQL_NTS,
                      (SQLWCHAR*)wuser.c_str(), SQL_NTS,
                      (SQLWCHAR*)wpass.c_str(), SQL_NTS);
    if (!SQL_SUCCEEDED(ret))
    {
        setError(SQL_HANDLE_DBC, dbc_);
        disconnect();
        return false;
    }

    /* 统一按 utf8mb4 收发，和库的字符集对应 */
    exec("SET NAMES utf8mb4");

    if (!database.empty())
    {
        if (!exec("USE `" + database + "`"))
        {
            disconnect();
            return false;
        }
    }

    return true;
}

void Database::disconnect()
{
    if (dbc_ != SQL_NULL_HDBC)
    {
        SQLDisconnect(dbc_);
        SQLFreeHandle(SQL_HANDLE_DBC, dbc_);
        dbc_ = SQL_NULL_HDBC;
    }
    if (env_ != SQL_NULL_HENV)
    {
        SQLFreeHandle(SQL_HANDLE_ENV, env_);
        env_ = SQL_NULL_HENV;
    }
}

bool Database::isConnected() const
{
    return dbc_ != SQL_NULL_HDBC;
}

void Database::setError(SQLSMALLINT handleType, SQLHANDLE handle)
{
    SQLWCHAR state[6] = { 0 };
    SQLWCHAR message[1024] = { 0 };
    SQLINTEGER nativeError = 0;
    SQLSMALLINT length = 0;

    lastError_.clear();
    for (SQLSMALLINT i = 1; i <= 4; ++i)
    {
        SQLRETURN r = SQLGetDiagRecW(handleType, handle, i,
                                     state, &nativeError,
                                     message, 1024, &length);
        if (!SQL_SUCCEEDED(r))
            break;

        if (!lastError_.empty())
            lastError_ += " | ";
        lastError_ += "[";
        lastError_ += toUtf8(state);
        lastError_ += "] ";
        lastError_ += toUtf8(message);
    }

    if (lastError_.empty())
        lastError_ = "未知数据库错误";
}

bool Database::runStatement(const string& sql,
                            const vector<Param>* params,
                            ResultSet* rs,
                            bool wantRows)
{
    if (!isConnected())
    {
        lastError_ = "数据库尚未连接";
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;
    SQLRETURN ret = SQLAllocHandle(SQL_HANDLE_STMT, dbc_, &stmt);
    if (!SQL_SUCCEEDED(ret))
    {
        setError(SQL_HANDLE_DBC, dbc_);
        return false;
    }

    SQLSetStmtAttr(stmt, SQL_ATTR_QUERY_TIMEOUT, (SQLPOINTER)60, 0);

    wstring wsql = toWide(sql);

    /* 无参数语句走 SQLExecDirect：START TRANSACTION / COMMIT / SET NAMES / USE
       这类语句不被 MySQL 的预编译协议支持 */
    bool prepared = (params != nullptr && !params->empty());

    if (!prepared)
    {
        ret = SQLExecDirectW(stmt, (SQLWCHAR*)wsql.c_str(), SQL_NTS);
        if (!SQL_SUCCEEDED(ret) && ret != SQL_NO_DATA)
        {
            setError(SQL_HANDLE_STMT, stmt);
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }
    }
    else
    {
        ret = SQLPrepareW(stmt, (SQLWCHAR*)wsql.c_str(), SQL_NTS);
        if (!SQL_SUCCEEDED(ret))
        {
            setError(SQL_HANDLE_STMT, stmt);
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }
    }

    /* 绑定参数；wtexts / inds 必须活到 SQLExecute 返回之后 */
    vector<wstring> wtexts;
    vector<SQLLEN> inds;

    if (prepared)
    {
        size_t n = params->size();
        wtexts.resize(n);
        inds.assign(n, 0);

        for (size_t i = 0; i < n; ++i)
        {
            const Param& p = (*params)[i];
            SQLUSMALLINT idx = (SQLUSMALLINT)(i + 1);

            switch (p.type)
            {
            case Param::Null:
                inds[i] = SQL_NULL_DATA;
                SQLBindParameter(stmt, idx, SQL_PARAM_INPUT, SQL_C_WCHAR, SQL_WVARCHAR,
                                 0, 0, nullptr, 0, &inds[i]);
                break;

            case Param::Int:
                SQLBindParameter(stmt, idx, SQL_PARAM_INPUT, SQL_C_SBIGINT, SQL_BIGINT,
                                 0, 0, (SQLPOINTER)&p.i, 0, &inds[i]);
                break;

            case Param::Real:
                SQLBindParameter(stmt, idx, SQL_PARAM_INPUT, SQL_C_DOUBLE, SQL_DOUBLE,
                                 0, 0, (SQLPOINTER)&p.d, 0, &inds[i]);
                break;

            case Param::Text:
            default:
                wtexts[i] = toWide(p.s);
                inds[i] = (SQLLEN)(wtexts[i].size() * sizeof(wchar_t));
                SQLBindParameter(stmt, idx, SQL_PARAM_INPUT, SQL_C_WCHAR, SQL_WVARCHAR,
                                 (SQLULEN)(wtexts[i].size() + 1), 0,
                                 (SQLPOINTER)wtexts[i].c_str(), inds[i], &inds[i]);
                break;
            }
        }
    }

    if (prepared)
    {
        ret = SQLExecute(stmt);
        if (!SQL_SUCCEEDED(ret) && ret != SQL_NO_DATA)
        {
            setError(SQL_HANDLE_STMT, stmt);
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }
    }

    if (wantRows && rs != nullptr)
    {
        rs->clear();

        SQLSMALLINT colCount = 0;
        SQLNumResultCols(stmt, &colCount);

        for (SQLSMALLINT c = 1; c <= colCount; ++c)
        {
            SQLWCHAR name[256] = { 0 };
            SQLSMALLINT nameLen = 0, dataType = 0, digits = 0, nullable = 0;
            SQLULEN colSize = 0;

            SQLDescribeColW(stmt, (SQLUSMALLINT)c, name, 256, &nameLen,
                            &dataType, &colSize, &digits, &nullable);

            string colName = toUtf8(name);
            if (colName.empty())
                colName = "col" + to_string((int)c);
            rs->columns.push_back(colName);
        }

        while (true)
        {
            ret = SQLFetch(stmt);
            if (ret == SQL_NO_DATA)
                break;
            if (!SQL_SUCCEEDED(ret))
            {
                setError(SQL_HANDLE_STMT, stmt);
                SQLFreeHandle(SQL_HANDLE_STMT, stmt);
                return false;
            }

            vector<DbValue> row;
            row.reserve((size_t)colCount);

            for (SQLSMALLINT c = 1; c <= colCount; ++c)
            {
                DbValue cell;
                wchar_t wbuf[2048];
                wstring wval;
                bool gotValue = false;
                bool nullValue = false;

                while (true)
                {
                    SQLLEN ind = 0;
                    SQLRETURN r = SQLGetData(stmt, (SQLUSMALLINT)c, SQL_C_WCHAR,
                                             wbuf, sizeof(wbuf), &ind);

                    if (r == SQL_NO_DATA)
                        break;
                    if (!SQL_SUCCEEDED(r))
                        break;

                    if (ind == SQL_NULL_DATA)
                    {
                        nullValue = true;
                        break;
                    }

                    gotValue = true;

                    if (ind == SQL_NO_TOTAL || ind >= (SQLLEN)sizeof(wbuf))
                    {
                        wval.append(wbuf, wcslen(wbuf));
                        continue;   /* 还有后续分片 */
                    }

                    wval.append(wbuf, (size_t)ind / sizeof(wchar_t));
                    break;
                }

                if (gotValue && !nullValue)
                {
                    cell.text = toUtf8(wval);
                    cell.isNull = false;
                }
                else
                {
                    cell.isNull = true;
                }
                row.push_back(cell);
            }

            rs->rows.push_back(row);
        }

        affectedRows_ = (long long)rs->rows.size();
    }
    else
    {
        SQLLEN n = 0;
        SQLRowCount(stmt, &n);
        affectedRows_ = (long long)n;
    }

    SQLFreeStmt(stmt, SQL_CLOSE);
    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return true;
}

bool Database::exec(const string& sql)
{
    return runStatement(sql, nullptr, nullptr, false);
}

bool Database::execParams(const string& sql, const vector<Param>& params)
{
    return runStatement(sql, &params, nullptr, false);
}

bool Database::query(const string& sql, ResultSet& rs)
{
    return runStatement(sql, nullptr, &rs, true);
}

bool Database::queryParams(const string& sql, const vector<Param>& params, ResultSet& rs)
{
    return runStatement(sql, &params, &rs, true);
}

bool Database::callProc(const string& procName,
                        const vector<Param>& inParams,
                        string& outValue)
{
    outValue.clear();

    string sql = "CALL " + procName + "(";
    for (size_t i = 0; i < inParams.size(); ++i)
    {
        if (i > 0)
            sql += ", ";
        sql += "?";
    }
    if (!inParams.empty())
        sql += ", ";
    sql += "@out_val)";

    if (!execParams(sql, inParams))
        return false;

    ResultSet rs;
    if (!query("SELECT @out_val", rs))
        return false;

    if (rs.rowCount() > 0)
        outValue = rs.text(0, 0);

    return true;
}
