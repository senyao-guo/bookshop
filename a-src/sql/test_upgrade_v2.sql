SET NAMES utf8mb4;
/* v2 增量升级回归测试（在克隆库 bookshop_v2test 上跑，跑完即删库） */

SELECT '0 BEFORE' AS step,
       (SELECT COUNT(*) FROM book) AS books,
       (SELECT COUNT(*) FROM orders) AS orders,
       (SELECT total_amount FROM orders WHERE order_no='O1001') AS total_O1001,
       (SELECT balance FROM customer WHERE customer_id='C1001') AS balance,
       (SELECT total_buy FROM customer WHERE customer_id='C1001') AS total_buy;

/* ---- 1 正常发货：折扣、金额、余额、累计消费、流水、库存、状态 ---- */
INSERT INTO orders(order_no,customer_id,ship_address,status) VALUES('V-T1','C1001','测试地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES('V-T1','9787115501234',2);
SELECT '1 amount calc' AS step, (SELECT total_amount FROM orders WHERE order_no='V-T1') AS total;
CALL p_ship_order('V-T1', @m1);
SELECT '1 SHIP OK' AS step, @m1 AS msg,
       (SELECT balance FROM customer WHERE customer_id='C1001') AS balance,
       (SELECT total_buy FROM customer WHERE customer_id='C1001') AS total_buy,
       (SELECT status FROM orders WHERE order_no='V-T1') AS status,
       (SELECT stock FROM book WHERE book_no='9787115501234') AS stock,
       (SELECT COUNT(*) FROM balance_log WHERE order_no='V-T1') AS logs;

/* ---- 2 重复发货：必须被拒，且余额/发货单不变 ---- */
CALL p_ship_order('V-T1', @m2);
SELECT '2 REPEAT REJECTED' AS step,
       (SELECT balance FROM customer WHERE customer_id='C1001') AS balance,
       (SELECT COUNT(*) FROM shipment WHERE order_no='V-T1') AS ships;

/* ---- 3 库存不足：不扣款、不生成发货单 ---- */
INSERT INTO book(book_no,title,pub_id,price,stock,min_stock) VALUES('V-B1','库存不足测试书',1,10.00,0,5);
INSERT INTO orders(order_no,customer_id,ship_address,status) VALUES('V-T2','C1001','测试地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES('V-T2','V-B1',1);
CALL p_ship_order('V-T2', @m3);
SELECT '3 STOCK ROLLBACK' AS step,
       (SELECT balance FROM customer WHERE customer_id='C1001') AS balance,
       (SELECT status FROM orders WHERE order_no='V-T2') AS status,
       (SELECT COUNT(*) FROM shipment WHERE order_no='V-T2') AS ships,
       (SELECT status FROM shortage WHERE book_no='V-B1') AS shortage_status;

/* ---- 4 生成采购单：未指定供应商的缺书也能被供应商1采购 ---- */
INSERT INTO shortage(book_no,book_title,quantity,source,supplier_id)
VALUES('9787115501235','MySQL性能优化',5,'直接登记',NULL);
CALL p_generate_purchase(1, @po1);
SELECT '4 PO CREATED' AS step, @po1 AS po_no,
       (SELECT COUNT(*) FROM purchase_item WHERE po_no=@po1) AS items,
       (SELECT total_amount FROM purchase_order WHERE po_no=@po1) AS amount,
       (SELECT COUNT(*) FROM purchase_shortage WHERE po_no=@po1) AS links,
       (SELECT status FROM shortage WHERE book_no='9787115501235') AS shortage_status;

/* ---- 5 采购到货：加库存、解决缺书、状态已到货；重复到货被拒 ---- */
CALL p_receive_purchase(@po1, @r1);
SELECT '5 RECEIVED' AS step, @r1 AS msg,
       (SELECT stock FROM book WHERE book_no='9787115501235') AS stock,
       (SELECT status FROM shortage WHERE book_no='9787115501235') AS shortage_status,
       (SELECT status FROM purchase_order WHERE po_no=@po1) AS po_status;
CALL p_receive_purchase(@po1, @r2);
SELECT '5 REPEAT RECEIVE' AS step,
       (SELECT stock FROM book WHERE book_no='9787115501235') AS stock,
       (SELECT status FROM purchase_order WHERE po_no=@po1) AS po_status;

/* ---- 6 无可采缺书：报错且不生成空采购单 ---- */
CALL p_generate_purchase(1, @po2);
SELECT '6 NO SHORTAGE REJECTED' AS step,
       (SELECT COUNT(*) FROM purchase_order) AS po_count;

/* ---- 7 余额调整 + 流水 ---- */
CALL p_add_balance('C1001', 100.00, '测试充值', @b1);
SELECT '7 BALANCE' AS step, @b1 AS msg,
       (SELECT balance FROM customer WHERE customer_id='C1001') AS balance,
       (SELECT COUNT(*) FROM balance_log WHERE customer_id='C1001') AS logs;

/* ---- 8 库存跌破下限自动登记缺书（触发器） ---- */
UPDATE book SET stock = 1 WHERE book_no='9787302501475';
SELECT '8 LOW STOCK TRIGGER' AS step, book_no, quantity, source, status
  FROM shortage WHERE book_no='9787302501475';

/* ---- 9 同书未解决缺书只允许一条 ---- */
INSERT INTO shortage(book_no,book_title,quantity,source)
VALUES('9787302501475','重复登记测试',1,'直接登记');

/* ---- 10 取消订单 ---- */
INSERT INTO orders(order_no,customer_id,ship_address,status) VALUES('V-T3','C1001','测试地址','待付款');
CALL p_cancel_order('V-T3', @c1);
SELECT '10 CANCEL' AS step, @c1 AS msg,
       (SELECT status FROM orders WHERE order_no='V-T3') AS status;
CALL p_cancel_order('V-T3', @c2);
SELECT '10 CANCEL AGAIN' AS step,
       (SELECT status FROM orders WHERE order_no='V-T3') AS status;

/* ---- 最后：数据仍在 ---- */
SELECT '99 FINAL' AS step,
       (SELECT COUNT(*) FROM book) AS books,
       (SELECT total_amount FROM orders WHERE order_no='O1001') AS total_O1001,
       (SELECT COUNT(*) FROM information_schema.TABLES
         WHERE TABLE_SCHEMA=DATABASE() AND TABLE_TYPE='BASE TABLE') AS tables,
       (SELECT COUNT(*) FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA=DATABASE()) AS triggers;
