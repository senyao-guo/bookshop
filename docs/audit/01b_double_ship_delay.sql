USE bookshop_audit;
SET NAMES utf8mb4;

INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('AUDIT-O1B','audit1','审计测试地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity)
VALUES('AUDIT-O1B','9787111111111',2);

CALL p_ship_order('AUDIT-O1B', @m1);
DO SLEEP(1.2);
CALL p_ship_order('AUDIT-O1B', @m2);

SELECT 'B 重复发货（间隔>1秒）' AS step, @m1 AS msg1, @m2 AS msg2,
       (SELECT status FROM orders WHERE order_no='AUDIT-O1B') AS order_status,
       (SELECT paid_amount FROM orders WHERE order_no='AUDIT-O1B') AS paid,
       (SELECT total_amount FROM orders WHERE order_no='AUDIT-O1B') AS total,
       (SELECT balance FROM customer WHERE customer_id='audit1') AS balance,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock,
       (SELECT COUNT(*) FROM shipment WHERE order_no='AUDIT-O1B') AS ship_cnt,
       (SELECT SUM(amount) FROM shipment WHERE order_no='AUDIT-O1B') AS ship_amount_sum;
