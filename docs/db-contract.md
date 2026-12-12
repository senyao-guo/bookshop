# 数据库接口契约 v2.1（A → B）

面向 Web 端（顾客侧）开发，B 只需要照这份文档调用，不需要关心表结构和触发器细节。

- 数据库：`bookshop`，MySQL 8.0.46，`utf8mb4`
- 连接：ODBC/JDBC 均可，账号 `root`（本机），字符集务必 `utf8mb4`
- 版本：v2.7（2026-12-12，库存流水、分次发货、到货删除缺书记录）

## 一、对象总览

| 类别 | 数量 | 说明 |
|---|---:|---|
| 基础表 | 23 | 书目 9 张（含供应商）、客户 2 张、业务 5 张、发货 2 张、新增 5 张（staff / balance_log / purchase_shortage / cart_item / stock_log） |
| 视图 | 8 | Web 端查询优先用视图 |
| 存储过程 | 21 | 写操作必须走过程，不要自己拼 INSERT / UPDATE / DELETE |
| 触发器 | 13 | 金额、折扣、库存、缺书去重、库存流水、作者/关键字 UPDATE 防绕过 |

## 二、视图（Web 端主要查询入口）

| 视图 | 列 | 用途 |
|---|---|---|
| `v_book_info` | book_no, title, pub_name, price, stock, min_stock, stock_flag, series_name, authors, keywords | 书目浏览/搜索，含作者（`/`分隔）和关键字（`,`分隔） |
| `v_available_book` | 同上 | 只含有货的书（`stock > 0`），顾客下单页用 |
| `v_low_stock` | book_no, title, stock, min_stock, need_qty | 补货预警（书店端） |
| `v_shortage_list` | shortage_id, book_no, book_title, supplier_name, quantity, reg_date, source, status | 未解决缺书（书店端） |
| `v_order_detail` | order_no, order_date, customer_id, customer_name, book_no, title, quantity, unit_price, discount, amount, status | 订单明细（一行一个书号） |
| `v_shipment_detail` | ship_no, order_no, ship_date, express_no, status, amount, customer_id, customer_name, book_no, title, quantity | 发货明细，顾客查物流用 |
| `v_customer_summary` | customer_id, name, balance, credit_level, discount, order_count, order_amount, total_buy | 客户档案 + 订单汇总 |
| `v_purchase_detail` | po_no, order_date, status, total_amount, supplier_name, book_no, title, quantity, purchase_price, amount | 采购明细（书店端） |

## 三、存储过程

| 过程 | 签名 | 失败时 |
|---|---|---|
| `p_stock_in` | `(p_book_no VARCHAR(20), p_qty INT)` | 书不存在 / 数量 ≤0 |
| `p_check_min_stock` | `()` | — |
| `p_generate_purchase` | `(p_supplier_id INT, OUT p_po_no VARCHAR(20))` | 供应商不存在 / 没有可采缺书 |
| `p_receive_purchase` | `(p_po_no VARCHAR(20), OUT p_msg VARCHAR(40))` | 单不存在 / 状态不是“已下单” |
| `p_pay_order` | `(p_order_no VARCHAR(20), OUT p_msg VARCHAR(40))` | 订单不存在 / 状态不允许 / 无明细 / 库存不足 / 余额不足 |
| `p_ship_order` | `(p_order_no VARCHAR(20), OUT p_msg VARCHAR(40))` | 订单不存在 / 状态不允许 / 无明细 / 重复发货 / 库存不足 / 余额不足 |
| `p_ship_partial` | `(p_order_no, p_json TEXT, OUT p_msg VARCHAR(80))` | JSON 明细分次发货；超出订单量/库存不足会报错 |
| `p_cancel_order` | `(p_order_no VARCHAR(20), OUT p_msg VARCHAR(40))` | 订单不存在 / 状态不允许；已付款订单自动退款 |
| `p_add_balance` | `(p_customer_id, p_amount, p_memo, OUT p_msg)` | 客户不存在 / 金额为 0 |
| `p_adjust_credit` | `()` | — |
| `p_book_authors_set` | `(book_no, json_array, OUT msg)` | 整体设置作者（≤4，含顺序） |
| `p_book_keywords_set` | `(book_no, json_array, OUT msg)` | 整体设置关键字（≤10） |
| `p_supply_delete` | `(book_no, supplier_id, OUT msg)` | 删除单条供货关系 |

### 3.1 图书、库存、供应商的增删改（v2.2 新增）

管理员端的“图书/供应商 增删改”以前只有 C++ DAO，数据库侧没有接口；现在补成存储过程，两端共用。

| 过程 | 参数 | 说明 |
|---|---|---|
| `p_book_add` | `(book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location, publish_date, OUT msg)` | 校验书号唯一、出版社存在、价格/库存非负、丛书存在 |
| `p_book_update` | `(book_no, title, pub_id, price, min_stock, series_id, volume_no, location, publish_date, OUT msg)` | 不改库存；库存用 `p_stock_in` 或 `p_stock_adjust` |
| `p_book_delete` | `(book_no, OUT msg)` | 有订单/发货/采购/缺书引用时拒绝；作者、关键字、供货关系会一并删除 |
| `p_stock_adjust` | `(book_no, new_stock, OUT msg)` | 盘点用，直接改绝对库存；跌破下限会触发缺书 |
| `p_supplier_add` | `(name, contact, phone, email, address, OUT new_id)` | 返回新供应商编号 |
| `p_supplier_update` | `(id, name, contact, phone, email, address, OUT msg)` | |
| `p_supplier_delete` | `(id, OUT msg)` | 有采购单/缺书引用时拒绝；**会连带删除该供应商的供货关系** |
| `p_supply_upsert` | `(book_no, supplier_id, price, lead_days, OUT msg)` | 有则改、无则加，用于维护供货价与到货周期 |
| `p_book_authors_set` | `(book_no, json_array, OUT msg)` | 整体替换这本书的作者；传 `'[]'` 清空 |
| `p_book_keywords_set` | `(book_no, json_array, OUT msg)` | 整体替换这本书的关键字；传 `'[]'` 清空 |
| `p_supply_delete` | `(book_no, supplier_id, OUT msg)` | 只删这一本书的这一个供应商 |

示例：

```sql
CALL p_book_add('9787000000001','新书',1,59.00,10,5,NULL,NULL,'A-01','2024-01-01', @msg);
SELECT @msg;

CALL p_book_delete('9787000000001', @msg);   -- 有单据引用时返回 45000

-- 作者 / 关键字：传完整列表，整体替换（不是追加）
CALL p_book_authors_set('9787000000001', '["王珊","萨师煊"]', @msg);
CALL p_book_keywords_set('9787000000001', '["数据库","教材"]', @msg);
CALL p_book_authors_set('9787000000001', '[]', @msg);      -- 清空

-- 只删某本书的某个供应商
CALL p_supply_delete('9787000000001', 2, @msg);
```

> **注意**：过程失败（SIGNAL）时 OUT 参数不会更新，里面还是上一次的值。
> 判断成功与否要看有没有抛异常，不要看 `@msg` 是否为空。


### 调用方式（任选其一）

SQL 方式（任何客户端适用）：

```sql
CALL p_ship_order('O20261210001', @msg);
SELECT @msg;
```

JDBC 方式：

```java
try (CallableStatement cs = conn.prepareCall("{CALL p_ship_order(?, ?)}")) {
    cs.setString(1, orderNo);
    cs.registerOutParameter(2, Types.VARCHAR);
    cs.execute();
    String msg = cs.getString(2);   // 成功时是“发货成功”
}
```

> 如果 Connector/J 报 `User does not have access to metadata required to determine stored procedure parameter types`，
> 在连接串加 `?noAccessToProcedureBodies=true`，或改用上面的 `CALL ... + SELECT @msg` 方式。

## 四、写操作的正确姿势

### 1. 下单

只插三列：订单号、书号、数量。单价、折扣、小计、订单总额全部由触发器算，**不要自己算金额、不要自己 UPDATE amount**。

```sql
INSERT INTO orders(order_no, customer_id, ship_address) VALUES ('O20261210003', 'C1002', '地址');
INSERT INTO order_item(order_no, book_no, quantity) VALUES ('O20261210003', '9787115501234', 2);
-- orders.total_amount 自动变成 2 × 69.00 × 该客户折扣
```

库存不足时，`trg_order_item_after` 会自动写一条缺书记录（来源“顾客请求”），同书不会重复登记。

### 2. 发货

```sql
CALL p_ship_order('O20261210003', @msg);
```
过程内部完成：状态校验 → 明细非空 → 防重复 → 库存预检 → 扣余额 → 累加 `total_buy` → 写 `balance_log` → 生成发货单和明细 → 扣库存。
已付款订单（`paid_amount >= total_amount`）发货时跳过扣款，只生成发货单；发货单金额恒为订单总额。
**不要**在应用层再扣一次库存或余额。

### 3. 取消订单

```sql
CALL p_cancel_order('O20261210003', @msg);   -- 只有“待付款/已付款”可取消
```
已付款订单取消时自动把 `paid_amount` 退回余额、写“退款”流水、回退 `total_buy`，应用层不要再手工加钱。

### 3.5 下单支付（v2.5 新增）

```sql
CALL p_pay_order('O20261210003', @msg);
```
下单接口创建订单后立即调用：校验状态/明细/库存/余额 → 扣余额 → 订单转“已付款”、`paid_amount=total_amount` → 写“订单支付”流水。
支付失败时过程抛异常，应用层负责删除刚创建的订单（购物车保留）。

### 4. 充值 / 调整余额

```sql
CALL p_add_balance('C1002', 200.00, '网银充值', @msg);
```
正数为充值，负数为扣款，都会写流水。**不要直接 UPDATE customer.balance**，否则流水对不上。

### 5. 顾客缺书登记

```sql
INSERT INTO shortage(book_no, book_title, quantity, source, customer_id)
VALUES ('9787111111111', '书名', 1, '顾客请求', 'C1002');
```
- `source` 取值：`直接登记` / `库存下限` / `顾客请求`
- **不要给 `active_book_no` 赋值**，它是生成列，写了会报错
- 同一书号已有未解决记录时会返回 **1062**，前端提示“已登记过，请等待到货”即可
- v2.7 起，`p_stock_in` / `p_receive_purchase` 到货后会**删除**该书的缺书记录（不再置“已解决”），因此 Web 列表里记录会直接消失，这是预期行为

### 6. 管理员端的增删改

图书、供应商、供货关系、库存盘点都有过程，**不要直接写 INSERT/UPDATE/DELETE**：

```sql
CALL p_book_add(...);       -- 新增图书
CALL p_book_update(...);    -- 修改图书（不含库存）
CALL p_book_delete(...);    -- 删除图书（校验引用）
CALL p_stock_in(?, ?);      -- 到货入库，增加库存并解决缺书
CALL p_stock_adjust(?, ?);  -- 盘点，改成绝对数量
CALL p_supplier_add(...);   -- 新增供应商
CALL p_supplier_update(...);
CALL p_supplier_delete(...);
CALL p_supply_upsert(...);  -- 供货价与到货周期
```

## 五、错误码

| 现象 | 返回 | 处理建议 |
|---|---|---|
| 业务规则拦截（状态、库存、余额、重复发货、无明细…） | `SQLSTATE 45000`，消息是中文可读文本 | 直接把消息展示给用户 |
| 缺书重复登记 | `1062` + `uk_shortage_active` | 提示已登记 |
| 删除/修改被外键挡住 | `1451` / `1452` | 提示存在关联数据 |

## 六、枚举值（不要自己造词）

| 字段 | 取值 |
|---|---|
| `orders.status` | `待付款` / `已付款` / `部分发货` / `已发货` / `已完成` / `已取消`（后三个中的“部分发货”“已完成”暂未启用） |
| `shipment.status` | `已发货` / `已签收` |
| `purchase_order.status` | `已下单` / `已到货` / `已取消` |
| `shortage.status` | `待处理` / `已下采购单` / `已解决` |
| `shortage.source` | `直接登记` / `库存下限` / `顾客请求` |
| `credit_level.level` | 1～5，折扣见下表 |

| 等级 | 折扣 | 能否透支 | 额度 |
|---|---|---|---|
| 1 | 0.90 | 否 | — |
| 2 | 0.85 | 否 | — |
| 3 | 0.85 | 是 | 1000 |
| 4 | 0.80 | 是 | 3000 |
| 5 | 0.75 | 是 | 不限 |

## 七、B 需要实现的部分

1. 顾客注册：`INSERT INTO customer(customer_id, password, name, ...)`，密码用 `SHA2(?, 256)`，**默认信用等级 1**（`credit_level` 表必须有 1～5）。
2. 顾客登录：`SELECT ... WHERE customer_id=? AND password=SHA2(?,256)`。
3. 书目浏览：`v_book_info` / `v_available_book`，支持书名、书号、作者、关键字模糊查询。
4. 下单：见“四.1”，订单号自己生成（建议 `O` + 时间戳）。
5. 我的订单：`v_order_detail` 按 `customer_id` 过滤；发货信息查 `v_shipment_detail`。
6. 缺书登记：见“四.5”。

## 八、已知限制（联调时别踩）

- 分次发货未实现：一张订单一次发完，“部分发货”状态是保留值。
- 没有独立的支付流水表，支付目前用“充值 + 发货扣款”模拟。
- 库存没有流水表，只有 `book.stock` 当前值。
- 员工登录（`staff`）是书店端用的，顾客不要用这张表。

## 九、变更记录

| 版本 | 日期 | 变更 |
|---|---|---|
| v2.0 | 2026-12-08 | 新增 staff / balance_log / purchase_shortage；重写发货与采购过程；缺书唯一约束 |
| v2.1 | 2026-12-10 | 补 3 个金额同步触发器（UPDATE/DELETE）；演示数据 12 书 / 4 客户 / 3 订单；清理空采购单 |
| v2.2 | 2026-12-10 | 新增 8 个增删改存储过程：p_book_add/update/delete、p_stock_adjust、p_supplier_add/update/delete、p_supply_upsert |
| v2.3 | 2026-12-11 | 新增 p_book_authors_set、p_book_keywords_set（整体替换，JSON 数组）、p_supply_delete（单条供货关系） |
| v2.4 | 2026-12-12 | 新增 cart_item 购物车表，Web 端购物车改为数据库存储、跨登录保留 |
| v2.5 | 2026-12-12 | 新增 p_pay_order（下单即付款）；p_ship_order 对已付款订单不重复扣款；p_cancel_order 自动退款；balance_log 增加“订单支付” |
| v2.6 | 2026-12-12 | 新增 stock_log、p_ship_partial、作者/关键字 UPDATE 防绕过触发器 |
| v2.7 | 2026-12-12 | 到货删除缺书记录（覆盖 p_stock_in / p_receive_purchase） |
