USE bookshop;
SET NAMES utf8mb4;

/* ============================================================
   v2.3 验证脚本（执行顺序：01→05，再 09→10，然后本脚本）
   ============================================================ */

/* 0. 基础对象检查 */
SELECT '0 对象数量' AS step,
       (SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA='bookshop' AND TABLE_TYPE='BASE TABLE') AS tables,
       (SELECT COUNT(*) FROM information_schema.VIEWS WHERE TABLE_SCHEMA='bookshop') AS views,
       (SELECT COUNT(*) FROM information_schema.ROUTINES WHERE ROUTINE_SCHEMA='bookshop' AND ROUTINE_TYPE='PROCEDURE') AS procs,
       (SELECT COUNT(*) FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA='bookshop') AS triggers,
       (SELECT COUNT(*) FROM credit_level) AS credit_levels,
       (SELECT COUNT(*) FROM staff) AS staffs;
/* 期望：23 表 / 8 视图 / 21 过程 / 13 触发器 / 5 等级 / 3 员工 */

/* 1. 正常发货：余额、累计消费、流水、库存、状态 */
INSERT INTO customer(customer_id,password,name,balance,credit_level,total_buy)
VALUES('vtest1','x','验证客户1',1000.00,5,0.00);
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('V-O1','vtest1','验证地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES('V-O1','9787111111111',1);

CALL p_ship_order('V-O1', @m1);

SELECT '1 正常发货' AS step, @m1 AS msg,
       (SELECT balance FROM customer WHERE customer_id='vtest1') AS balance,
       (SELECT total_buy FROM customer WHERE customer_id='vtest1') AS total_buy,
       (SELECT status FROM orders WHERE order_no='V-O1') AS status,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock,
       (SELECT COUNT(*) FROM balance_log WHERE customer_id='vtest1') AS log_cnt;

/* 2. 重复发货必须被拒，且不产生任何变化 */
CALL p_ship_order('V-O1', @m2);

SELECT '2 重复发货被拒' AS step, @m2 AS msg,
       (SELECT balance FROM customer WHERE customer_id='vtest1') AS balance,
       (SELECT total_buy FROM customer WHERE customer_id='vtest1') AS total_buy,
       (SELECT COUNT(*) FROM shipment WHERE order_no='V-O1') AS ship_cnt;
SELECT '2 会话事务数' AS step,
       COUNT(*) AS open_trx
  FROM information_schema.innodb_trx
 WHERE trx_mysql_thread_id=CONNECTION_ID();

/* 3. 库存不足：不扣款、不生成发货单、事务已回滚 */
INSERT INTO customer(customer_id,password,name,balance,credit_level,total_buy)
VALUES('vtest2','x','验证客户2',1000.00,5,0.00);
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('V-O2','vtest2','验证地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES
 ('V-O2','9787111111111',1),
 ('V-O2','9787111111113',1);

CALL p_ship_order('V-O2', @m3);

SELECT '3 库存不足回滚' AS step,
       (SELECT balance FROM customer WHERE customer_id='vtest2') AS balance,
       (SELECT status FROM orders WHERE order_no='V-O2') AS status,
       (SELECT COUNT(*) FROM shipment WHERE order_no='V-O2') AS ship_cnt,
       (SELECT stock FROM book WHERE book_no='9787111111113') AS stock3;
SELECT '3 会话事务数' AS step,
       COUNT(*) AS open_trx
  FROM information_schema.innodb_trx
 WHERE trx_mysql_thread_id=CONNECTION_ID();

/* 4. 已取消订单不能发货 */
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('V-O3','vtest1','验证地址','已取消');
INSERT INTO order_item(order_no,book_no,quantity) VALUES('V-O3','9787111111114',1);
CALL p_ship_order('V-O3', @m4);
SELECT '4 取消订单发货被拒' AS step,
       (SELECT status FROM orders WHERE order_no='V-O3') AS status,
       (SELECT COUNT(*) FROM shipment WHERE order_no='V-O3') AS ship_cnt;

/* 5. 空订单不能发货 */
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('V-O4','vtest1','验证地址','待付款');
CALL p_ship_order('V-O4', @m5);
SELECT '5 空订单发货被拒' AS step,
       (SELECT status FROM orders WHERE order_no='V-O4') AS status,
       (SELECT COUNT(*) FROM shipment WHERE order_no='V-O4') AS ship_cnt;

/* 6. 同一秒连续发货两单：单号不冲突 */
INSERT INTO orders(order_no,customer_id,ship_address,status) VALUES
 ('V-O5','vtest1','验证地址','待付款'),
 ('V-O6','vtest1','验证地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES
 ('V-O5','9787111111114',1),
 ('V-O6','9787111111114',1);
CALL p_ship_order('V-O5', @m6);
CALL p_ship_order('V-O6', @m7);
SELECT '6 同秒两单发货' AS step, @m6 AS msg6, @m7 AS msg7,
       (SELECT COUNT(*) FROM shipment WHERE order_no IN ('V-O5','V-O6')) AS ship_cnt;

/* 7. 采购：无供应商缺书可被采购，单号同秒不冲突，到货后库存/状态正确 */
INSERT INTO shortage(book_no, book_title, quantity, source, supplier_id)
VALUES('9787111111115','算法导论（第3版）',1,'直接登记',2);

CALL p_generate_purchase(1, @po1);   -- 113（指定供应商1）+ 112（未指定，供应商1可供）
CALL p_generate_purchase(2, @po2);   -- 115（指定供应商2），同一秒

SELECT '7.1 生成采购单' AS step, @po1 AS po1, @po2 AS po2,
       (SELECT COUNT(*) FROM purchase_item WHERE po_no=@po1) AS po1_items,
       (SELECT COUNT(*) FROM purchase_item WHERE po_no=@po2) AS po2_items,
       (SELECT COUNT(*) FROM purchase_shortage WHERE po_no=@po1) AS po1_links;

CALL p_receive_purchase(@po1, @r1);

/* v2.7 起，到货会删除该书缺书记录（不再置“已解决”） */
SELECT '7.2 到货处理' AS step, @r1 AS msg,
       (SELECT status FROM purchase_order WHERE po_no=@po1) AS po_status,
       (SELECT stock FROM book WHERE book_no='9787111111113') AS stock113,
       (SELECT stock FROM book WHERE book_no='9787111111112') AS stock112,
       (SELECT COUNT(*) FROM shortage WHERE book_no IN ('9787111111113','9787111111112')) AS shortage_cnt,
       (SELECT COUNT(*) FROM purchase_shortage WHERE po_no=@po1) AS po_links;

CALL p_receive_purchase(@po1, @r2);  -- 重复到货应报错
CALL p_generate_purchase(4, @po4);   -- 已无可采缺书，应报错

/* 8. 余额调整与流水 */
CALL p_add_balance('vtest1', 100.00, '验证充值', @b1);
SELECT '8 余额调整' AS step, @b1 AS msg,
       (SELECT balance FROM customer WHERE customer_id='vtest1') AS balance,
       (SELECT COUNT(*) FROM balance_log WHERE customer_id='vtest1') AS log_cnt;

/* 9. 库存跌破下限自动生成缺书（触发器） */
UPDATE book SET stock = 1 WHERE book_no='9787111111114';
SELECT '9 自动缺书' AS step, shortage_id, book_no, quantity, source, status
  FROM shortage WHERE book_no='9787111111114';

/* 10. 同书未解决缺书只能有一条（唯一索引硬约束） */
INSERT INTO shortage(book_no, book_title, quantity, source)
VALUES('9787111111114','重复登记',1,'直接登记');

/* 11. 金额同步补丁：改数量 / 改订单号 / 删明细 */
INSERT INTO customer(customer_id,password,name,balance,credit_level,total_buy)
VALUES('vtest3','x','验证客户3',1000.00,5,0.00);
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('V-O7','vtest3','验证地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity)
VALUES('V-O7','9787111111111',5);

SELECT '11.1 改数量前' AS step,
       (SELECT amount FROM order_item WHERE order_no='V-O7') AS amount,
       (SELECT total_amount FROM orders WHERE order_no='V-O7') AS total;

UPDATE order_item SET quantity=6 WHERE order_no='V-O7' AND book_no='9787111111111';

SELECT '11.2 改数量后' AS step,
       (SELECT quantity FROM order_item WHERE order_no='V-O7') AS qty,
       (SELECT amount FROM order_item WHERE order_no='V-O7') AS amount,
       (SELECT total_amount FROM orders WHERE order_no='V-O7') AS total;

INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('V-O8','vtest3','验证地址','待付款');
UPDATE order_item SET order_no='V-O8' WHERE order_no='V-O7' AND book_no='9787111111111';

SELECT '11.3 改订单号后' AS step,
       (SELECT total_amount FROM orders WHERE order_no='V-O7') AS old_total,
       (SELECT total_amount FROM orders WHERE order_no='V-O8') AS new_total;

DELETE FROM order_item WHERE order_no='V-O8';

SELECT '11.4 删明细后' AS step,
       (SELECT total_amount FROM orders WHERE order_no='V-O8') AS total;

DELETE FROM orders WHERE order_no IN ('V-O7','V-O8');
DELETE FROM customer WHERE customer_id='vtest3';

/* 12. v2.2 / v2.3 增删改过程 */
CALL p_book_add('TEST0001','验证图书',1,10.00,5,2,NULL,NULL,'T-01','2024-01-01',@msg);
SELECT '12.1 新增图书' AS step, @msg AS msg;

CALL p_book_authors_set('TEST0001','["作者甲","作者乙"]',@msg);
CALL p_book_keywords_set('TEST0001','["验证","数据库"]',@msg);
CALL p_supply_upsert('TEST0001',1,8.00,5,@msg);
SELECT '12.2 作者/关键字/供货' AS step,
       (SELECT authors FROM v_book_info WHERE book_no='TEST0001') AS authors,
       (SELECT keywords FROM v_book_info WHERE book_no='TEST0001') AS keywords,
       (SELECT COUNT(*) FROM book_supplier WHERE book_no='TEST0001') AS supply_cnt;

CALL p_stock_adjust('TEST0001',7,@msg);
SELECT '12.3 盘点' AS step, @msg AS msg,
       (SELECT stock FROM book WHERE book_no='TEST0001') AS stock;

CALL p_supply_delete('TEST0001',1,@msg);
SELECT '12.4 删除供货关系' AS step, @msg AS msg,
       (SELECT COUNT(*) FROM book_supplier WHERE book_no='TEST0001') AS supply_cnt;

CALL p_supplier_add('验证供应商','联系人','13800000000','s@x.com','验证地址',@sid);
CALL p_supplier_update(@sid,'验证供应商2','联系人2','13900000000','s2@x.com','新地址',@msg);
SELECT '12.5 供应商增改' AS step, @sid AS sid, @msg AS msg,
       (SELECT supplier_name FROM supplier WHERE supplier_id=@sid) AS name;
CALL p_supplier_delete(@sid,@msg);
SELECT '12.6 删除供应商' AS step, @msg AS msg;

CALL p_book_delete('TEST0001',@msg);
SELECT '12.7 删除图书' AS step, @msg AS msg,
       (SELECT COUNT(*) FROM book WHERE book_no='TEST0001') AS book_cnt;

/* 13. 购物车表（跨登录保留） */
INSERT INTO cart_item(customer_id, book_no, quantity)
VALUES('zhangwei','9787111111111',2)
ON DUPLICATE KEY UPDATE quantity = 2;
SELECT '13.1 购物车写入' AS step,
       (SELECT quantity FROM cart_item WHERE customer_id='zhangwei' AND book_no='9787111111111') AS qty,
       (SELECT COUNT(*) FROM cart_item WHERE customer_id='zhangwei') AS rows_cnt;
DELETE FROM cart_item WHERE customer_id='zhangwei';
SELECT '13.2 购物车清理' AS step,
       (SELECT COUNT(*) FROM cart_item WHERE customer_id='zhangwei') AS rows_cnt;

/* 14. 下单即付款：支付、发货不重复扣款、取消退款 */
INSERT INTO customer(customer_id,password,name,balance,credit_level,total_buy)
VALUES('paytest2','x','支付验证',1000.00,5,0.00);
INSERT INTO book(book_no,title,pub_id,price,stock,min_stock)
VALUES('PAYTEST2','支付验证书',1,100.00,10,2);

INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('PAY-V1','paytest2','验证地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES('PAY-V1','PAYTEST2',1);
CALL p_pay_order('PAY-V1',@msg);
SELECT '14.1 支付' AS step, @msg AS msg, status, paid_amount, total_amount,
       (SELECT balance FROM customer WHERE customer_id='paytest2') AS balance
  FROM orders WHERE order_no='PAY-V1';

CALL p_ship_order('PAY-V1',@msg2);
SELECT '14.2 已付款发货' AS step, @msg2 AS msg, status,
       (SELECT balance FROM customer WHERE customer_id='paytest2') AS balance,
       (SELECT amount FROM shipment WHERE order_no='PAY-V1') AS ship_amount
  FROM orders WHERE order_no='PAY-V1';

INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('PAY-V2','paytest2','验证地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES('PAY-V2','PAYTEST2',1);
CALL p_pay_order('PAY-V2',@msg3);
CALL p_cancel_order('PAY-V2',@msg4);
SELECT '14.3 取消退款' AS step, @msg3 AS pay_msg, @msg4 AS cancel_msg, status, paid_amount,
       (SELECT balance FROM customer WHERE customer_id='paytest2') AS balance,
       (SELECT COUNT(*) FROM balance_log WHERE order_no='PAY-V2' AND type='退款') AS refund_logs
  FROM orders WHERE order_no='PAY-V2';

/* 清理支付验证数据 */
DELETE FROM shipment_item WHERE ship_no IN (SELECT ship_no FROM shipment WHERE order_no='PAY-V1');
DELETE FROM shipment WHERE order_no='PAY-V1';
DELETE FROM balance_log WHERE customer_id='paytest2';
DELETE FROM order_item WHERE order_no IN ('PAY-V1','PAY-V2');
DELETE FROM orders WHERE order_no IN ('PAY-V1','PAY-V2');
DELETE FROM customer WHERE customer_id='paytest2';
DELETE FROM book WHERE book_no='PAYTEST2';

/* 15. 库存流水 + 分次发货（v2.6） */
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('V-P1','vtest2','分次发货地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES('V-P1','9787111111111',2);

CALL p_ship_partial('V-P1','[{"book_no":"9787111111111","quantity":1}]',@sp1);
SELECT '15.1 部分发货' AS step, @sp1 AS msg,
       (SELECT status FROM orders WHERE order_no='V-P1') AS status,
       (SELECT IFNULL(SUM(quantity),0) FROM shipment_item si JOIN shipment s ON s.ship_no=si.ship_no
         WHERE s.order_no='V-P1') AS shipped,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock,
       (SELECT COUNT(*) FROM stock_log WHERE book_no='9787111111111' AND change_qty=-1) AS log_cnt;

CALL p_ship_partial('V-P1','[{"book_no":"9787111111111","quantity":1}]',@sp2);
SELECT '15.2 全部发完' AS step, @sp2 AS msg,
       (SELECT status FROM orders WHERE order_no='V-P1') AS status,
       (SELECT IFNULL(SUM(quantity),0) FROM shipment_item si JOIN shipment s ON s.ship_no=si.ship_no
         WHERE s.order_no='V-P1') AS shipped,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock;

/* 清理分次发货测试数据 */
DELETE FROM shipment_item WHERE ship_no IN (SELECT ship_no FROM shipment WHERE order_no='V-P1');
DELETE FROM shipment WHERE order_no='V-P1';
DELETE FROM balance_log WHERE order_no='V-P1';
DELETE FROM order_item WHERE order_no='V-P1';
DELETE FROM orders WHERE order_no='V-P1';
