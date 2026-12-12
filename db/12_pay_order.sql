/* v2.5：下单即付款，以及配套的发货/取消逻辑
   执行顺序：在 03_procedures.sql 之后执行（会覆盖 p_ship_order / p_cancel_order）
   执行时用 -D bookshop 指定库，脚本本身不写 USE，避免误写正式库。
*/

/* 余额流水增加“订单支付”类型 */
ALTER TABLE balance_log
    MODIFY COLUMN type ENUM('充值','订单支付','发货扣款','退款','调整')
    NOT NULL COMMENT '变动类型';

DELIMITER $$

DROP PROCEDURE IF EXISTS p_pay_order $$
CREATE PROCEDURE p_pay_order(IN p_order_no VARCHAR(20), OUT p_msg VARCHAR(40))
BEGIN
    DECLARE v_cust VARCHAR(20);
    DECLARE v_total DECIMAL(10,2);
    DECLARE v_paid DECIMAL(10,2);
    DECLARE v_status VARCHAR(10);
    DECLARE v_bal DECIMAL(10,2);
    DECLARE v_level TINYINT;
    DECLARE v_over TINYINT(1);
    DECLARE v_limit DECIMAL(10,2);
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
    IF v_status <> '待付款' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单当前状态不允许支付';
    END IF;
    IF IFNULL(v_paid, 0) >= IFNULL(v_total, 0) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单已支付，请勿重复付款';
    END IF;

    SELECT COUNT(*) INTO v_items FROM order_item WHERE order_no = p_order_no;
    IF v_items = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单没有明细，不能支付';
    END IF;

    SELECT COUNT(*) INTO v_bad
      FROM order_item oi
      JOIN book b ON b.book_no = oi.book_no
     WHERE oi.order_no = p_order_no AND b.stock < oi.quantity;
    IF v_bad > 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '库存不足，不能支付';
    END IF;

    SELECT balance, credit_level INTO v_bal, v_level
      FROM customer WHERE customer_id = v_cust FOR UPDATE;
    SELECT can_overdraft, overdraft_limit INTO v_over, v_limit
      FROM credit_level WHERE level = v_level;

    IF v_bal + CASE WHEN v_over = 1 AND v_limit IS NULL THEN 99999999
                    WHEN v_over = 1 THEN v_limit
                    ELSE 0 END < v_total THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '余额或信用额度不足，不能支付';
    END IF;

    UPDATE customer
       SET balance = balance - v_total,
           total_buy = total_buy + v_total
     WHERE customer_id = v_cust;

    UPDATE orders
       SET paid_amount = total_amount, status = '已付款'
     WHERE order_no = p_order_no;

    INSERT INTO balance_log(customer_id, change_amount, balance_after, type, order_no, memo)
    VALUES (v_cust, -v_total, v_bal - v_total, '订单支付', p_order_no, '下单支付');

    COMMIT;
    SET p_msg = '支付成功';
END $$

DROP PROCEDURE IF EXISTS p_ship_order $$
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
    IF v_need < 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单金额异常';
    END IF;
    /* 已付款订单 v_need = 0，允许直接发货；待付款订单仍走发货扣款 */
    IF v_need = 0 AND v_status <> '已付款' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单已付款或已发货，请勿重复操作';
    END IF;

    SELECT COUNT(*) INTO v_bad
      FROM order_item oi
      JOIN book b ON b.book_no = oi.book_no
     WHERE oi.order_no = p_order_no AND b.stock < oi.quantity;
    IF v_bad > 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '库存不足，不能发货';
    END IF;

    IF v_need > 0 THEN
        SELECT balance, credit_level INTO v_bal, v_level
          FROM customer WHERE customer_id = v_cust FOR UPDATE;
        SELECT can_overdraft, overdraft_limit INTO v_over, v_limit
          FROM credit_level WHERE level = v_level;
        IF v_bal + CASE WHEN v_over = 1 AND v_limit IS NULL THEN 99999999
                        WHEN v_over = 1 THEN v_limit
                        ELSE 0 END < v_need THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '余额或信用额度不足，不能发货';
        END IF;

        UPDATE customer
           SET balance = balance - v_need,
               total_buy = total_buy + v_need
         WHERE customer_id = v_cust;

        INSERT INTO balance_log(customer_id, change_amount, balance_after, type, order_no)
        VALUES (v_cust, -v_need, v_bal - v_need, '发货扣款', p_order_no);
    END IF;

    SET v_ship = CONCAT('SH', DATE_FORMAT(NOW(6), '%y%m%d%H%i%s%f'));

    UPDATE orders
       SET paid_amount = total_amount, status = '已发货'
     WHERE order_no = p_order_no;

    INSERT INTO shipment(ship_no, order_no, ship_date, amount, status)
    VALUES (v_ship, p_order_no, NOW(), v_total, '已发货');

    INSERT INTO shipment_item(ship_no, book_no, quantity)
    SELECT v_ship, book_no, quantity FROM order_item WHERE order_no = p_order_no;

    COMMIT;
    SET p_msg = '发货成功';
END $$

DROP PROCEDURE IF EXISTS p_cancel_order $$
CREATE PROCEDURE p_cancel_order(IN p_order_no VARCHAR(20), OUT p_msg VARCHAR(40))
BEGIN
    DECLARE v_cust VARCHAR(20);
    DECLARE v_paid DECIMAL(10,2);
    DECLARE v_status VARCHAR(10);
    DECLARE v_bal DECIMAL(10,2);
    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    START TRANSACTION;

    SELECT customer_id, paid_amount, status
      INTO v_cust, v_paid, v_status
      FROM orders WHERE order_no = p_order_no FOR UPDATE;

    IF v_cust IS NULL THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单不存在';
    END IF;
    IF v_status NOT IN ('待付款', '已付款') THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单当前状态不允许取消';
    END IF;

    IF IFNULL(v_paid, 0) > 0 THEN
        SELECT balance INTO v_bal FROM customer WHERE customer_id = v_cust FOR UPDATE;

        UPDATE customer
           SET balance = balance + v_paid,
               total_buy = GREATEST(total_buy - v_paid, 0)
         WHERE customer_id = v_cust;

        INSERT INTO balance_log(customer_id, change_amount, balance_after, type, order_no, memo)
        VALUES (v_cust, v_paid, v_bal + v_paid, '退款', p_order_no, '取消订单退款');
    END IF;

    UPDATE orders
       SET status = '已取消', paid_amount = 0
     WHERE order_no = p_order_no;

    COMMIT;
    SET p_msg = '订单已取消';
END $$

DELIMITER ;
