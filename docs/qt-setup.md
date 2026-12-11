# Qt 6.8.3 + MinGW 安装与构建说明

## 安装位置

| 组件 | 路径 | 版本 |
|---|---|---|
| Qt | `D:\Program Files\Qt\6.8.3\mingw_64` | 6.8.3（LTS） |
| MinGW | `D:\Program Files\Qt\Tools\mingw1310_64` | 13.1.0 (posix-seh) |

包含模块：Core / Gui / Widgets / Sql / Svg / Qml / Quick / Tools / Translations，以及
`plugins/sqldrivers/qsqlodbc.dll`（Qt 的 ODBC 驱动，本次连接 MySQL 用的就是它）。

## 构建管理端

双击 `app\build.bat`，或：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File D:\dsh\bookshop\app\build.ps1
```

构建流程：`qmake bookshop.pro` → `mingw32-make -j8` → `windeployqt`（把 Qt DLL 和插件复制到 `app\release`）。

也可以手动执行：

```powershell
$env:PATH = "D:\Program Files\Qt\6.8.3\mingw_64\bin;D:\Program Files\Qt\Tools\mingw1310_64\bin;$env:PATH"
cd D:\dsh\bookshop\app
qmake bookshop.pro
mingw32-make -j8
```

## 运行

先确保 MySQL 已启动、`bookshop` 库已按 `db/01~05` 初始化，然后：

```powershell
D:\dsh\bookshop\app\release\bookshop.exe
```

员工账号：`admin` / `123456`（来自 `staff` 表，密码 SHA-256 校验；另可试 `keeper`、`service`）。

## 数据库连接

`db.cpp` 当前使用**免 DSN 连接串**，方便本地直接跑：

```
DRIVER={MySQL ODBC 26.10 Unicode Driver};SERVER=127.0.0.1;PORT=3306;
DATABASE=bookshop;UID=bookshop;PWD=Bookshop@123;CHARSET=utf8mb4;
```

A 配好 DSN 后，把 `db.cpp` 里的 `setDatabaseName(...)` 换成 `setDatabaseName("bookshop")` 即可。
注意：**DSN 位数必须和 Qt 一致（64 位）**，否则 QODBC 会报“驱动未加载”。

管理员端里 A 的页面（图书/库存/缺书/采购/供应商/基础资料）走 A 的 ODBC DAO（`app/a/src/db`），用 `config.ini` 连接：

```ini
dsn=bookshop_odbc
user=root
password=你的密码
database=bookshop
```

把 `config.ini` 放到 `bookshop.exe` 同目录（`app\release\`），参考 `app\config.example.ini`。`config.ini` 已在 `.gitignore` 里，不会提交密码。B 的客户/订单/发货页仍用 `db.cpp` 的免 DSN 连接串，两套连接指向同一个库。

## 文档截图模式

```powershell
release\bookshop.exe --shot D:\path\prefix
```

会在 600ms 后把登录框和主窗口分别保存为 `prefix_login.png`、`prefix_main.png` 并退出，用于实验报告配图。

## 安装备注（重装时再看）

本次通过 `aqtinstall` 从 USTC 镜像安装。USTC 对 Python requests 有 WAF 拦截（403 / 返回 HTML），
直接 `aqt` 会校验失败，处理方式是：给请求加浏览器 UA、并把归档下载改为调用系统 `curl.exe`。
如果以后需要重装，直接用 Qt 官方在线安装器（选 MinGW 13.1 64-bit 套件）即可，不必复现这套补丁。
