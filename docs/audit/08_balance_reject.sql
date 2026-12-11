USE bookshop_audit;
SET NAMES utf8mb4;

/* I1 一级客户余额不足：应在事务外被拦下，不产生脏数据 */
INSERT INTO customer(customer_id,password,name,balance,credit_level,total_buy)
VALUES('audit4','x','审计客户4',0.00,1,0.00);
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('AUDIT-O7','audit4','测试地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity)
VALUES('AUDIT-O7','9787111111111',1);

CALL p_ship_order('AUDIT-O7', @m7);

SELECT 'I1 余额不足发货' AS step,
       (SELECT balance FROM customer WHERE customer_id='audit4') AS balance,
       (SELECT status FROM orders WHERE order_no='AUDIT-O7') AS status,
       (SELECT COUNT(*) FROM shipment WHERE order_no='AUDIT-O7') AS ship_cnt,
       (SELECT COUNT(*) FROM information_schema.innodb_trx
         WHERE trx_mysql_thread_id=CONNECTION_ID()) AS open_trx;

/* I2 订单状态“已付款”在库里没有任何过程会写入（只作为枚举值存在） */
SELECT 'I2 订单状态分布' AS step, status, COUNT(*) AS cnt
  FROM orders GROUP BY status;
