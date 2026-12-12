# 网上书店管理系统（数据库系统原理课程设计）

两人小组项目：Qt Widgets C/S 管理端 + Flask Web 顾客端 + MySQL 8.0。

## 目录

```
bookshop/
├─ db/                  数据库脚本（A 维护）
│  ├─ 01_schema.sql     建库建表（22 张核心表；13 再加 stock_log）
│  ├─ 02_views.sql      视图（8 个）
│  ├─ 03_procedures.sql 核心存储过程（8 个）
│  ├─ 04_triggers.sql   触发器（10 个）
│  ├─ 05_seed.sql       演示数据（信用等级、员工、书目、订单等）
│  ├─ 09_crud_procs.sql 图书/库存/供应商增删改（8 个，A 提供）
│  ├─ 10_book_ext_procs.sql 作者/关键字/供货关系（3 个，A 提供）
│  ├─ 11_cart.sql       购物车表（跨登录保留）
│  ├─ 12_pay_order.sql  下单即付款（p_pay_order + 发货/取消退款）
│  ├─ 13_db_enhance.sql 库存流水、分次发货、防 UPDATE 绕过
│  ├─ 14_shortage_delete.sql 到货删除缺书记录（覆盖入库/到货过程）
│  ├─ CHANGELOG.md      v1 → v2.7 变更记录
│  ├─ tests/verify_v2.sql  v2 回归验证
│  └─ extract_sql.py    从需求 docx 抽取 SQL 的辅助脚本
├─ docs/
│  ├─ db-contract.md    前后端接口契约（冻结）
│  ├─ qt-setup.md       Qt 安装与构建说明
│  └─ screenshots/      页面截图
├─ app/                 Qt Widgets 管理端
│  ├─ bookshop.pro      工程文件
│  ├─ main.cpp          入口 + 全局样式
│  ├─ logindialog.*     登录框
│  ├─ mainwindow.*      主窗口与各业务页
│  ├─ a/src/            A 的 ODBC 访问层（Database/Dao）与业务页
│  ├─ db.*              B 的 QtSql 连接（登录/客户/订单/发货）
│  ├─ build.ps1         一键构建
│  └─ build.bat         双击构建
└─ web/                 Flask 顾客端
   ├─ app.py            路由
   ├─ db.py             数据访问层（SQL 集中在此）
   ├─ templates/
   ├─ static/style.css
   ├─ smoke_test.py     冒烟测试
   └─ .venv/            Python 虚拟环境
```

## 数据库初始化（MySQL 8.0.13+）

```powershell
mysql -uroot -p < db/01_schema.sql
mysql -uroot -p < db/00_user.sql
mysql -uroot -p bookshop < db/02_views.sql
mysql -uroot -p bookshop < db/03_procedures.sql
mysql -uroot -p bookshop < db/04_triggers.sql
mysql -uroot -p bookshop < db/05_seed.sql
mysql -uroot -p bookshop < db/09_crud_procs.sql
mysql -uroot -p bookshop < db/10_book_ext_procs.sql
mysql -uroot -p bookshop < db/11_cart.sql
mysql -uroot -p bookshop < db/12_pay_order.sql
mysql -uroot -p bookshop < db/13_db_enhance.sql
mysql -uroot -p bookshop < db/14_shortage_delete.sql
```

> `01_schema.sql` 开头会 `DROP DATABASE bookshop`，**已有数据请先备份**。v2.7 共 23 张表、8 视图、21 过程、13 触发器。
> 09/10 必须在 03 之后执行；11~14 不带 `USE`，必须像上面这样显式指定 `bookshop` 库，**不要**在别的库上试跑。

Web 端使用独立数据库账号 `bookshop`（密码 `Bookshop@123`，仅 `bookshop.*` 权限），不要用 root 连接应用。账号可用 `db/00_user.sql` 创建；正式环境用环境变量 `BOOKSHOP_DB_PASSWORD` 覆盖密码。

员工演示账号（`staff` 表，密码均为 `123456`）：`admin`（管理员）、`keeper`（库管）、`service`（客服）。Qt 已接入：staff 登录、订单发货、采购生成与到货、余额调整；供应商页只读。

## 运行 Web 顾客端

```powershell
cd web
.\.venv\Scripts\python.exe -m flask --app app run --host 127.0.0.1 --port 5077 --no-reload
```

打开 <http://127.0.0.1:5077>。

演示账号（密码均为 `123456`）：`zhangwei`、`lina`、`wangfang`、`liuqiang`。

下单即付款：提交订单后调用 `p_pay_order` 从余额扣款，订单直接转为“已付款”；已付款订单取消时自动退款。

数据库连接可用环境变量覆盖：`BOOKSHOP_DB_HOST`、`BOOKSHOP_DB_PORT`、`BOOKSHOP_DB_USER`、`BOOKSHOP_DB_PASSWORD`、`BOOKSHOP_DB_NAME`。

## 运行 Qt 管理端

环境：Qt 6.8.3（`D:\Program Files\Qt\6.8.3\mingw_64`）、MinGW 13.1（`D:\Program Files\Qt\Tools\mingw1310_64`）。

```powershell
# 构建（首次约 1 分钟）
powershell -NoProfile -ExecutionPolicy Bypass -File D:\dsh\bookshop\app\build.ps1

# 运行
D:\dsh\bookshop\app\release\bookshop.exe
```

首次运行前，在 `app\release\` 放一个 `config.ini`（参考 `app\config.example.ini`），A 的 ODBC DAO 用它连接数据库；密码不要提交到仓库。

员工账号：`admin` / `keeper` / `service`，密码均为 `123456`（来自 `staff` 表）。
模块：图书（增删改/作者/关键字）、库存（入库/盘点）、缺书、采购、供应商（增删改/供货关系）、基础资料（出版社/丛书），以及客户（资料/信用/余额）、订单（详情/取消/发货）、发货（运单号）。
详见 `docs/qt-setup.md`。

## 冒烟测试

```powershell
cd web
.\.venv\Scripts\python.exe smoke_test.py
```

## 数据库回归验证

在全新初始化的库上执行（脚本内含预期报错用例，需加 `--force`）：

```powershell
mysql -uroot -p --force --table bookshop < db/tests/verify_v2.sql
```

覆盖：重复发货拦截、库存不足回滚、取消/空订单拦截、同秒单号、采购生成与到货、余额流水、缺书自动登记、缺书唯一约束。

## 约定

- 前端只查视图（`v_book_info` 等），不直接拼 SQL 访问基础表；
- 金额、折扣、库存扣减一律走数据库过程/触发器；
- 接口契约与变更流程见 `docs/db-contract.md`。
