# 数据库变更记录

## v2.7（2026-12-12）

- `p_stock_in` / `p_receive_purchase`：到货后删除该书缺书记录（不再置“已解决”）
- 一次性清理历史“已解决”缺书记录

## v2.6（2026-12-12）

- 新增 `stock_log` 库存流水表，`book.stock` 变化自动留痕
- 新增 `p_ship_partial`：JSON 明细分次发货，状态自动切换“部分发货/已发货”
- 作者/关键字新增 UPDATE 触发器，防止改 `book_no` 绕过 4 作者/10 关键字上限

## v2.5（2026-12-12）

- 新增 `p_pay_order`：下单即付款，扣余额、记“订单支付”流水、订单转“已付款”
- `p_ship_order`：已付款订单发货时不再重复扣款，发货单金额改为订单总额
- `p_cancel_order`：已付款订单取消时自动退款、记“退款”流水、回退累计消费
- `balance_log.type` 增加“订单支付”

## v2.4（2026-12-12）

- 新增 `cart_item` 购物车表（客户 + 书号唯一，跨登录保留）
- 基础表 21 → 22；Web 端购物车从 session 改为数据库存储

## v2.3（2026-12-11）

- 合并 A 的 09_crud_procs.sql（8 个图书/库存/供应商增删改过程）
- 合并 A 的 10_book_ext_procs.sql（作者整体设置、关键字整体设置、单条供货关系删除）
- 存储过程总数 8 → 19；Qt 管理端接入 A 的 BookPage / StockPage / ShortagePage / PurchasePage / SupplierPage / ResourcesPage

## v2.1（2026-12-09）

- 合并 A 的 3 个金额同步触发器：`trg_order_item_before_upd`、`trg_order_item_after_upd`、`trg_order_item_after_del`
- 订单明细改数量、改订单号、删明细后，小计与订单总额自动同步
- 回归脚本更新：触发器总数 10，新增金额同步用例

## v2.0（2026-12-08）

- 新增表：`staff`（员工账号）、`balance_log`（余额流水）、`purchase_shortage`（采购单-缺书关联）
- `shortage` 增加生成列 `active_book_no` + 唯一索引，硬约束“同一书号只保留一条未解决记录”
- 重写 `p_ship_order`：状态校验、库存预检、事务回滚、累计消费、余额流水
- 新增 `p_receive_purchase`（采购到货）、`p_add_balance`（余额调整）、`p_cancel_order`（取消订单）
- 重写 `p_generate_purchase`：单号微秒、无空单、支持未指定供应商的缺书、写入关联表
- 新增触发器 `trg_book_low_stock`：库存跌破下限自动登记缺书
- 视图新增 `v_available_book`、`v_shipment_detail`、`v_purchase_detail`；`v_book_info` 增加 `keywords`
- 种子补 `credit_level` 五级规则、`staff` 三个演示账号
- 验证脚本：`db/tests/verify_v2.sql`

## v1.0

- A 提供的初始版本：18 表、5 视图、5 过程、6 触发器
