#include "SelfTest.h"

#include <iomanip>
#include <iostream>

using namespace std;

static void dump(Database& db, const string& title, const string& sql,
                 const vector<Param>& params)
{
    ResultSet rs;
    bool ok = params.empty() ? db.query(sql, rs) : db.queryParams(sql, params, rs);

    cout << "--- " << title << "\n";
    cout << "    SQL: " << sql << "\n";

    if (!ok)
    {
        cout << "    [错误] " << db.lastError() << "\n";
        return;
    }

    cout << "    行数: " << rs.rowCount() << "\n";

    for (size_t r = 0; r < rs.rowCount() && r < 5; ++r)
    {
        cout << "    ";
        for (size_t c = 0; c < rs.columns.size(); ++c)
        {
            cout << rs.columns[c] << "=";
            cout << (rs.isNull(r, c) ? string("<NULL>") : rs.text(r, c));
            if (c + 1 < rs.columns.size())
                cout << " | ";
        }
        cout << "\n";
    }
}

int runSelfTest(Database& db)
{
    cout << "===== 自检开始 =====\n";

    dump(db, "staff 总行数", "SELECT COUNT(*) AS n FROM staff", {});
    dump(db, "按账号查（无密码条件）", "SELECT staff_id, staff_name, role, status "
                                    "FROM staff WHERE staff_id = ?",
         { Param::text("admin") });
    dump(db, "账号+状态", "SELECT staff_id FROM staff "
                         "WHERE staff_id = ? AND status = '在职'",
         { Param::text("admin") });
    dump(db, "账号+SHA2 密码（字面量）",
         "SELECT staff_id FROM staff "
         "WHERE staff_id = 'admin' AND password = SHA2('123456', 256)",
         {});
    dump(db, "账号+SHA2 密码（两个参数）",
         "SELECT staff_id FROM staff "
         "WHERE staff_id = ? AND password = SHA2(?, 256)",
         { Param::text("admin"), Param::text("123456") });
    dump(db, "字面量状态与参数混用",
         "SELECT staff_id FROM staff WHERE status = '在职'", {});

    cout << "===== 自检结束 =====\n";
    return 0;
}
