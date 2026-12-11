USE bookshop_audit;
SET NAMES utf8mb4;

/* H1 库存下限自动登记：把 book14 库存改成 1（最低 5） */
UPDATE book SET stock=1 WHERE book_no='9787111111114';
CALL p_check_min_stock();
SELECT 'H1 自动缺书' AS step, shortage_id, book_no, quantity, source, status
  FROM shortage WHERE book_no='9787111111114';

/* H2 同一本书再次缺书：数量不更新（去重后不累计） */
INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('AUDIT-O5','audit1','测试地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity)
VALUES('AUDIT-O5','9787111111112',10);

INSERT INTO orders(order_no,customer_id,ship_address,status)
VALUES('AUDIT-O6','audit1','测试地址','待付款');
INSERT INTO order_item(order_no,book_no,quantity)
VALUES('AUDIT-O6','9787111111112',20);

SELECT 'H2 缺书数量是否累计' AS step, shortage_id, book_no, quantity, source, status
  FROM shortage WHERE book_no='9787111111112';

/* H3 缺书去重只是“逻辑”的：直接 INSERT 可重复 */
INSERT INTO shortage(book_no,book_title,quantity,source,status)
VALUES('9787111111112','重复测试',1,'直接登记','待处理');
SELECT 'H3 直接插入重复缺书' AS step, COUNT(*) AS cnt
  FROM shortage WHERE book_no='9787111111112' AND status<>'已解决';
