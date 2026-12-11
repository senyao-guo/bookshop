# 数据库接口契约 v2.0（2026-12-08）

> v2 在原 18 张表的基础上新增 3 张表、1 个生成列，重写了存储过程；表结构变更见
> `docs/db-fix-report.docx`。前端仍只依赖本文件的视图列、过程签名和枚举值。

## 1. 前端可依赖的视图（列名与顺序视为稳定）

| 视图 | 列 |
|---|---|
| `v_book_info` | book_no, title, pub_name, price, stock, min_stock, stock_flag, series_name, authors, **keywords** |
| `v_available_book` | 同 `v_book_info`，仅 `stock > 0` |
| `v_low_stock` | book_no, title, stock, min_stock, need_qty |
| `v_shortage_list` | shortage_id, book_no, book_title, supplier_name, quantity, reg_date, source, status |
| `v_order_detail` | order_no, order_date, customer_id, customer_name, book_no, title, quantity, unit_price, discount, amount, status |
| `v_customer_summary` | customer_id, name, balance, credit_level, discount, order_count, order_amount, total_buy |
| `v_shipment_detail` | ship_no, order_no, ship_date, express_no, status, amount, customer_id, customer_name, book_no, title, quantity |
| `v_purchase_detail` | po_no, order_date, status, total_amount, supplier_name, book_no, title, quantity, purchase_price, amount |

## 2. 存储过程签名

| 过程 | 入参 | 出参 | 说明 |
|---|---|---|---|
| `p_stock_in` | p_book_no, p_qty | — | 通用入库，解决该书未解决缺书 |
| `p_generate_purchase` | p_supplier_id | **OUT p_po_no** | 生成采购单；无可采缺书时报错；支持无供应商缺书（按供货关系匹配） |
| `p_receive_purchase` | p_po_no | **OUT p_msg** | 到货：加库存、解决缺书、采购单置已到货 |
| `p_ship_order` | p_order_no | **OUT p_msg** | 整单发货：校验状态/库存/额度，扣款扣库存，写余额流水 |
| `p_check_min_stock` | — | — | 批量补齐库存下限缺书（日常由触发器自动处理） |
| `p_adjust_credit` | — | — | 月初按累计购书额调整等级 |
| `p_add_balance` | p_customer_id, p_amount, p_memo | **OUT p_msg** | 书店端调整余额并写流水 |
| `p_cancel_order` | p_order_no | **OUT p_msg** | 取消未发货订单 |

**Qt 调用约定**：`QSqlQuery` 不能直接绑定 OUT 参数，DAO 必须用用户变量：

```sql
CALL p_ship_order(?, @msg);   -- 第一个 ? 绑定订单号
SELECT @msg;                  -- 同一连接
```

## 3. 枚举值（前端直接绑定显示）

- `orders.status`：待付款 / 已付款 / 部分发货 / 已发货 / 已完成 / 已取消（当前只使用待付款、已发货、已取消）
- `shortage.status`：待处理 / 已下采购单 / 已解决
- `shortage.source`：直接登记 / 库存下限 / 顾客请求
- `purchase_order.status`：已下单 / 已到货 / 已取消（已使用已下单、已到货）
- `shipment.status`：已发货 / 已签收
- `staff.role`：管理员 / 库管 / 客服
- `balance_log.type`：充值 / 发货扣款 / 退款 / 调整

## 4. 全局约定

- 密码：`SHA-256` 小写十六进制（Qt 用 `QCryptographicHash`，Web 用 `hashlib.sha256`）。
- 金额：单位元，`DECIMAL(10,2)`；前端显示两位小数，不用 float 参与计算。
- 信用等级：折扣与透支规则一律从 `credit_level` 表读取，**前端不得硬编码**。
- SQL：全部参数化；写操作优先调存储过程。
- `shortage` 同一书号只允许一条未解决记录（生成列 + 唯一索引硬约束）。

## 5. 数据库对象规模（v2）

- 基础表 21 张：原 18 张 + `staff`、`balance_log`、`purchase_shortage`
- 视图 8 个、存储过程 8 个、触发器 10 个（含 3 个金额同步补丁）
- 种子：`credit_level` 5 条、`staff` 3 条（admin / keeper / service，密码 123456）

## 6. 变更流程

1. 表结构只允许**新增列/新增表**，不改名、不删列；
2. 视图/存储过程签名变更：提前说明，并同步修改本文件版本号；
3. 前端只依赖本文件第 1–4 节，不依赖基础表结构；
4. 每次数据库变更后，重跑 `db/01~05`，并在 `db/CHANGELOG.md` 记一行。
