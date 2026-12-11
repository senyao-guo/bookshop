USE bookshop;
DELIMITER $$

DROP PROCEDURE IF EXISTS p_stock_in $$
/* 过程1：到货入库（通用），同时把该书的未解决缺书记录置为已解决 */
CREATE PROCEDURE p_stock_in(IN p_book_no VARCHAR(20), IN p_qty INT)
BEGIN
    IF p_qty <= 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '入库数量必须大于0';
    END IF;

    UPDATE book SET stock = stock + p_qty WHERE book_no = p_book_no;
    IF ROW_COUNT() = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '该图书不存在';
    END IF;

    UPDATE shortage SET status = '已解决'
     WHERE book_no = p_book_no AND status <> '已解决';
END $$

DROP PROCEDURE IF EXISTS p_generate_purchase $$
/* 过程2：按供应商的待处理缺书生成采购单
   - 未指定供应商的缺书，只要该供应商能供这本书，也可纳入
   - 没有可采记录时报错，不再生成空采购单
   - 采购单与缺书记录通过 purchase_shortage 建立关联
*/
CREATE PROCEDURE p_generate_purchase(IN p_supplier_id INT, OUT p_po_no VARCHAR(20))
BEGIN
    DECLARE v_cnt INT DEFAULT 0;
    DECLARE v_total DECIMAL(10,2) DEFAULT 0;
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    IF NOT EXISTS (SELECT 1 FROM supplier WHERE supplier_id = p_supplier_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '供应商不存在';
    END IF;

    SELECT COUNT(*) INTO v_cnt
      FROM shortage s
      JOIN book_supplier bs
        ON bs.book_no = s.book_no AND bs.supplier_id = p_supplier_id
     WHERE s.status = '待处理'
       AND s.book_no IS NOT NULL
       AND (s.supplier_id = p_supplier_id OR s.supplier_id IS NULL);

    IF v_cnt = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '没有可采购的缺书记录';
    END IF;

    START TRANSACTION;
    SET p_po_no = CONCAT('PO', DATE_FORMAT(NOW(6), '%y%m%d%H%i%s%f'));

    INSERT INTO purchase_order(po_no, supplier_id, order_date, status, total_amount)
    VALUES (p_po_no, p_supplier_id, CURDATE(), '已下单', 0);

    INSERT INTO purchase_item(po_no, book_no, quantity, purchase_price)
    SELECT p_po_no, s.book_no, SUM(s.quantity), MIN(IFNULL(bs.supply_price, 0))
      FROM shortage s
      JOIN book_supplier bs
        ON bs.book_no = s.book_no AND bs.supplier_id = p_supplier_id
     WHERE s.status = '待处理'
       AND s.book_no IS NOT NULL
       AND (s.supplier_id = p_supplier_id OR s.supplier_id IS NULL)
     GROUP BY s.book_no;

    INSERT INTO purchase_shortage(po_no, shortage_id)
    SELECT p_po_no, s.shortage_id
      FROM shortage s
      JOIN book_supplier bs
        ON bs.book_no = s.book_no AND bs.supplier_id = p_supplier_id
     WHERE s.status = '待处理'
       AND s.book_no IS NOT NULL
       AND (s.supplier_id = p_supplier_id OR s.supplier_id IS NULL);

    UPDATE shortage s
      JOIN purchase_shortage ps ON ps.shortage_id = s.shortage_id
       SET s.status = '已下采购单'
     WHERE ps.po_no = p_po_no;

    SELECT IFNULL(SUM(quantity * purchase_price), 0) INTO v_total
      FROM purchase_item WHERE po_no = p_po_no;
    UPDATE purchase_order SET total_amount = v_total WHERE po_no = p_po_no;

    COMMIT;
END $$

DROP PROCEDURE IF EXISTS p_receive_purchase $$
/* 过程3：采购到货处理
   - 校验采购单状态
   - 逐项增加库存
   - 解决关联的缺书记录（有 purchase_shortage 关联按关联解决，否则按书号兜底）
   - 采购单置为已到货
*/
CREATE PROCEDURE p_receive_purchase(IN p_po_no VARCHAR(20), OUT p_msg VARCHAR(40))
BEGIN
    DECLARE v_status VARCHAR(10);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    START TRANSACTION;
    SELECT status INTO v_status FROM purchase_order WHERE po_no = p_po_no FOR UPDATE;
    IF v_status IS NULL THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '采购单不存在';
    END IF;
    IF v_status <> '已下单' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '采购单状态不允许到货处理';
    END IF;

    UPDATE book b
      JOIN purchase_item pi ON pi.book_no = b.book_no
       SET b.stock = b.stock + pi.quantity
     WHERE pi.po_no = p_po_no;

    IF EXISTS (SELECT 1 FROM purchase_shortage WHERE po_no = p_po_no) THEN
        UPDATE shortage s
          JOIN purchase_shortage ps ON ps.shortage_id = s.shortage_id
           SET s.status = '已解决'
         WHERE ps.po_no = p_po_no AND s.status <> '已解决';
    ELSE
        UPDATE shortage s
          JOIN purchase_item pi ON pi.book_no = s.book_no
           SET s.status = '已解决'
         WHERE pi.po_no = p_po_no AND s.status <> '已解决' AND s.book_no IS NOT NULL;
    END IF;

    UPDATE purchase_order SET status = '已到货' WHERE po_no = p_po_no;
    COMMIT;

    SET p_msg = '到货入库成功';
END $$

DROP PROCEDURE IF EXISTS p_ship_order $$
/* 过程4：发货（整单一次发完）
   - 校验订单存在、状态允许、有明细、未重复发货
   - 校验全部明细库存，再扣款/扣库存，避免“扣了钱没发货”
   - 全程事务 + 异常回滚
   - 扣款写入 balance_log，累计购书额写入 customer.total_buy
*/
CREATE PROCEDURE p_ship_order(IN p_order_no VARCHAR(20), OUT p_msg VARCHAR(40))
BEGIN
    DECLARE v_cust VARCHAR(20);
    DECLARE v_total DECIMAL(10,2);
    DECLARE v_paid DECIMAL(10,2);
    DECLARE v_status VARCHAR(10);
    DECLARE v_bal DECIMAL(10,2);
    DECLARE v_level TINYINT;
    DECLARE v_over TINYINT(1);
    DECLARE v_limit DECIMAL(10,2);
    DECLARE v_need DECIMAL(10,2);
    DECLARE v_ship VARCHAR(20);
    DECLARE v_items INT DEFAULT 0;
    DECLARE v_bad INT DEFAULT 0;

    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    START TRANSACTION;

    SELECT customer_id, total_amount, paid_amount, status
      INTO v_cust, v_total, v_paid, v_status
      FROM orders WHERE order_no = p_order_no FOR UPDATE;

    IF v_cust IS NULL THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单不存在';
    END IF;
    IF v_status NOT IN ('待付款', '已付款') THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单当前状态不允许发货';
    END IF;

    SELECT COUNT(*) INTO v_items FROM order_item WHERE order_no = p_order_no;
    IF v_items = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单没有明细，不能发货';
    END IF;

    SET v_need = IFNULL(v_total, 0) - IFNULL(v_paid, 0);
    IF v_need <= 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单已付款或已发货，请勿重复操作';
    END IF;

    /* 先校验全部明细库存，避免扣款后才发现缺货 */
    SELECT COUNT(*) INTO v_bad
      FROM order_item oi
      JOIN book b ON b.book_no = oi.book_no
     WHERE oi.order_no = p_order_no AND b.stock < oi.quantity;
    IF v_bad > 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '库存不足，不能发货';
    END IF;

    SELECT balance, credit_level INTO v_bal, v_level
      FROM customer WHERE customer_id = v_cust FOR UPDATE;
    SELECT can_overdraft, overdraft_limit INTO v_over, v_limit
      FROM credit_level WHERE level = v_level;

    IF v_bal + CASE WHEN v_over = 1 AND v_limit IS NULL THEN 99999999
                    WHEN v_over = 1 THEN v_limit
                    ELSE 0 END < v_need THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '余额或信用额度不足，不能发货';
    END IF;

    SET v_ship = CONCAT('SH', DATE_FORMAT(NOW(6), '%y%m%d%H%i%s%f'));

    UPDATE customer
       SET balance = balance - v_need,
           total_buy = total_buy + v_need
     WHERE customer_id = v_cust;

    UPDATE orders
       SET paid_amount = total_amount, status = '已发货'
     WHERE order_no = p_order_no;

    INSERT INTO shipment(ship_no, order_no, ship_date, amount, status)
    VALUES (v_ship, p_order_no, NOW(), v_need, '已发货');

    INSERT INTO shipment_item(ship_no, book_no, quantity)
    SELECT v_ship, book_no, quantity FROM order_item WHERE order_no = p_order_no;

    INSERT INTO balance_log(customer_id, change_amount, balance_after, type, order_no)
    VALUES (v_cust, -v_need, v_bal - v_need, '发货扣款', p_order_no);

    COMMIT;
    SET p_msg = '发货成功';
END $$

DROP PROCEDURE IF EXISTS p_check_min_stock $$
/* 过程5：库存下限检查（批量补齐历史数据；日常由 trg_book_low_stock 自动触发） */
CREATE PROCEDURE p_check_min_stock()
BEGIN
    UPDATE shortage s
      JOIN book b ON b.book_no = s.book_no
       SET s.quantity = GREATEST(s.quantity, b.min_stock - b.stock)
     WHERE b.stock < b.min_stock AND s.status <> '已解决';

    INSERT INTO shortage(book_no, book_title, pub_name, quantity, source)
    SELECT b.book_no, b.title, p.pub_name, b.min_stock - b.stock, '库存下限'
      FROM book b
      JOIN publisher p ON p.pub_id = b.pub_id
     WHERE b.stock < b.min_stock
       AND NOT EXISTS (SELECT 1 FROM shortage s
                        WHERE s.book_no = b.book_no
                          AND s.status <> '已解决');
END $$

DROP PROCEDURE IF EXISTS p_adjust_credit $$
/* 过程6：每月初按累计购书金额调整信用等级（可选功能） */
CREATE PROCEDURE p_adjust_credit()
BEGIN
    UPDATE customer
       SET credit_level = CASE WHEN total_buy >= 5000 THEN 5
                               WHEN total_buy >= 2000 THEN 4
                               WHEN total_buy >= 800  THEN 3
                               WHEN total_buy >= 300  THEN 2
                               ELSE 1 END;
END $$

DROP PROCEDURE IF EXISTS p_add_balance $$
/* 过程7：书店端调整客户余额（充值/退款/调整），并写流水 */
CREATE PROCEDURE p_add_balance(IN p_customer_id VARCHAR(20),
                               IN p_amount DECIMAL(10,2),
                               IN p_memo VARCHAR(60),
                               OUT p_msg VARCHAR(40))
BEGIN
    DECLARE v_bal DECIMAL(10,2);
    DECLARE v_type VARCHAR(10);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    IF p_amount = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '变动金额不能为0';
    END IF;

    START TRANSACTION;
    SELECT balance INTO v_bal FROM customer WHERE customer_id = p_customer_id FOR UPDATE;
    IF v_bal IS NULL THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '客户不存在';
    END IF;

    SET v_type = IF(p_amount > 0, '充值', '调整');

    UPDATE customer SET balance = balance + p_amount WHERE customer_id = p_customer_id;

    INSERT INTO balance_log(customer_id, change_amount, balance_after, type, memo)
    VALUES (p_customer_id, p_amount, v_bal + p_amount, v_type, p_memo);

    COMMIT;
    SET p_msg = '余额调整成功';
END $$

DROP PROCEDURE IF EXISTS p_cancel_order $$
/* 过程8：取消未发货订单 */
CREATE PROCEDURE p_cancel_order(IN p_order_no VARCHAR(20), OUT p_msg VARCHAR(40))
BEGIN
    DECLARE v_status VARCHAR(10);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    START TRANSACTION;
    SELECT status INTO v_status FROM orders WHERE order_no = p_order_no FOR UPDATE;
    IF v_status IS NULL THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单不存在';
    END IF;
    IF v_status NOT IN ('待付款', '已付款') THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单当前状态不允许取消';
    END IF;

    UPDATE orders SET status = '已取消' WHERE order_no = p_order_no;
    COMMIT;
    SET p_msg = '订单已取消';
END $$

DELIMITER ;
