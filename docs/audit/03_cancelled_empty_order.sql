USE bookshop_audit;
SET NAMES utf8mb4;

/* D1 已取消的订单仍可发货 */
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('AUDIT-O3','audit1','审计测试地址','已取消');
INSERT INTO order_item(order_no,book_no,quantity)
VALUES('AUDIT-O3','9787111111114',1);
CALL p_ship_order('AUDIT-O3', @m3);
DO SLEEP(1.2);

/* D2 空订单也能发货 */
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('AUDIT-O4','audit1','审计测试地址','待付款');
CALL p_ship_order('AUDIT-O4', @m4);

SELECT 'D 取消订单/空订单发货' AS step, @m3 AS msg3, @m4 AS msg4,
       (SELECT status FROM orders WHERE order_no='AUDIT-O3') AS o3_status,
       (SELECT status FROM orders WHERE order_no='AUDIT-O4') AS o4_status,
       (SELECT COUNT(*) FROM shipment WHERE order_no='AUDIT-O4') AS o4_ship_cnt,
       (SELECT amount FROM shipment WHERE order_no='AUDIT-O4') AS o4_amount;
