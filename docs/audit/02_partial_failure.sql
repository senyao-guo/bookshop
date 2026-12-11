USE bookshop_audit;
SET NAMES utf8mb4;

INSERT INTO customer(customer_id,password,name,balance,credit_level,total_buy)
VALUES('audit2','x','审计客户2',10000.00,5,0.00);

INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('AUDIT-O2','audit2','审计测试地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity) VALUES
 ('AUDIT-O2','9787111111111',1),
 ('AUDIT-O2','9787111111113',1);

SELECT 'C1 调用前' AS step,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock1,
       (SELECT stock FROM book WHERE book_no='9787111111113') AS stock3;

CALL p_ship_order('AUDIT-O2', @m);

SELECT 'C2 报错后（同一会话未提交状态）' AS step,
       (SELECT balance FROM customer WHERE customer_id='audit2') AS balance,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock1,
       (SELECT stock FROM book WHERE book_no='9787111111113') AS stock3,
       (SELECT COUNT(*) FROM shipment WHERE order_no='AUDIT-O2') AS ship_cnt,
       (SELECT COUNT(*) FROM shipment_item si
          JOIN shipment s ON s.ship_no=si.ship_no
         WHERE s.order_no='AUDIT-O2') AS ship_item_cnt,
       (SELECT COUNT(*) FROM information_schema.innodb_trx
         WHERE trx_mysql_thread_id=CONNECTION_ID()) AS open_trx;

ROLLBACK;

SELECT 'C3 ROLLBACK 后' AS step,
       (SELECT balance FROM customer WHERE customer_id='audit2') AS balance,
       (SELECT stock FROM book WHERE book_no='9787111111111') AS stock1,
       (SELECT COUNT(*) FROM shipment WHERE order_no='AUDIT-O2') AS ship_cnt;
