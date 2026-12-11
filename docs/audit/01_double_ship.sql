USE bookshop_audit;
SET NAMES utf8mb4;

/* 准备：5 级客户，余额 10000 */
INSERT INTO customer(customer_id,password,name,balance,credit_level,total_buy)
VALUES('audit1','x','审计客户1',10000.00,5,0.00);

INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('AUDIT-O1','audit1','审计测试地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity)
VALUES('AUDIT-O1','9787111111111',1);

SELECT 'A1 初始' AS step,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock,
       (SELECT balance FROM customer WHERE customer_id='audit1') AS balance;

CALL p_ship_order('AUDIT-O1', @msg);

SELECT 'A2 第一次发货后' AS step, @msg AS msg,
       (SELECT status FROM orders WHERE order_no='AUDIT-O1') AS order_status,
       (SELECT paid_amount FROM orders WHERE order_no='AUDIT-O1') AS paid,
       (SELECT balance FROM customer WHERE customer_id='audit1') AS balance,
       (SELECT total_buy FROM customer WHERE customer_id='audit1') AS total_buy,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock,
       (SELECT COUNT(*) FROM shipment WHERE order_no='AUDIT-O1') AS ship_cnt;

CALL p_ship_order('AUDIT-O1', @msg2);

SELECT 'A3 第二次发货（重复调用）' AS step, @msg2 AS msg,
       (SELECT balance FROM customer WHERE customer_id='audit1') AS balance,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock,
       (SELECT COUNT(*) FROM shipment WHERE order_no='AUDIT-O1') AS ship_cnt,
       (SELECT COUNT(*) FROM shipment_item si
          JOIN shipment s ON s.ship_no=si.ship_no
         WHERE s.order_no='AUDIT-O1') AS ship_item_cnt,
       (SELECT SUM(amount) FROM shipment WHERE order_no='AUDIT-O1') AS ship_amount_sum;
