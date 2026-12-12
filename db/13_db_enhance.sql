/* ============================================================
   13_db_enhance.sql
   补齐 A 端剩余三项（v2.6）

   D10  作者/关键字上限防 UPDATE 绕过
        原触发器只拦 INSERT，把 book_author.book_no 用 UPDATE 改到另一本书
        可以绕过“最多 4 位作者 / 10 个关键字”。

   D11  库存流水
        新增 stock_log 表 + book 的 AFTER UPDATE 触发器，
        任何库存变化（入库、盘点、采购到货、发货扣减）都会留痕。

   D12  分次发货
        新增 p_ship_partial(订单号, JSON 明细, OUT msg)，
        支持一张订单分多次发货，状态自动在“部分发货/已发货”之间切换。
        与整单发货过程 p_ship_order 兼容：剩余数量按已发记录计算。

   说明：本脚本与 B 的 11/12 不冲突，只新增对象，不修改已有过程。
   ============================================================ */

SET NAMES utf8mb4;
DELIMITER $$

/* ---------------- D10-1 作者上限（UPDATE） ---------------- */
DROP TRIGGER IF EXISTS trg_book_author_limit_upd $$
CREATE TRIGGER trg_book_author_limit_upd
BEFORE UPDATE ON book_author
FOR EACH ROW
BEGIN
    DECLARE n INT;

    IF NEW.book_no <> OLD.book_no THEN
        SELECT COUNT(*) INTO n
          FROM book_author
         WHERE book_no = NEW.book_no
           AND author_id <> OLD.author_id;

        IF n >= 4 THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '一本书最多只能有4位作者';
        END IF;
    END IF;
END $$

/* ---------------- D10-2 关键字上限（UPDATE） ---------------- */
DROP TRIGGER IF EXISTS trg_book_keyword_limit_upd $$
CREATE TRIGGER trg_book_keyword_limit_upd
BEFORE UPDATE ON book_keyword
FOR EACH ROW
BEGIN
    DECLARE n INT;

    IF NEW.book_no <> OLD.book_no THEN
        SELECT COUNT(*) INTO n
          FROM book_keyword
         WHERE book_no = NEW.book_no
           AND keyword_id <> OLD.keyword_id;

        IF n >= 10 THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '一本书最多只能有10个关键字';
        END IF;
    END IF;
END $$

/* ---------------- D11 库存流水 ---------------- */
CREATE TABLE IF NOT EXISTS stock_log (
    log_id       BIGINT AUTO_INCREMENT PRIMARY KEY COMMENT '流水号',
    book_no      VARCHAR(20) NOT NULL COMMENT '书号',
    change_qty   INT NOT NULL COMMENT '变动数量（正=入库，负=出库）',
    stock_before INT NOT NULL COMMENT '变动前库存',
    stock_after  INT NOT NULL COMMENT '变动后库存',
    type         ENUM('入库','出库','调整') NOT NULL DEFAULT '调整' COMMENT '变动类型',
    ref_no       VARCHAR(20) NULL COMMENT '关联单据号（订单/采购单）',
    operator     VARCHAR(20) NULL COMMENT '操作员',
    created_at   DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '发生时间',
    KEY idx_stock_book (book_no),
    KEY idx_stock_time (created_at),
    CONSTRAINT fk_stock_book FOREIGN KEY (book_no) REFERENCES book(book_no)
        ON DELETE CASCADE
) ENGINE = InnoDB COMMENT = '库存流水';

DROP TRIGGER IF EXISTS trg_book_stock_log $$
CREATE TRIGGER trg_book_stock_log
AFTER UPDATE ON book
FOR EACH ROW
BEGIN
    IF NEW.stock <> OLD.stock THEN
        INSERT INTO stock_log(book_no, change_qty, stock_before, stock_after, type)
        VALUES (NEW.book_no,
                NEW.stock - OLD.stock,
                OLD.stock,
                NEW.stock,
                CASE WHEN NEW.stock > OLD.stock THEN '入库' ELSE '出库' END);
    END IF;
END $$

/* ---------------- D12 分次发货 ---------------- */
DROP PROCEDURE IF EXISTS p_ship_partial $$
CREATE PROCEDURE p_ship_partial(
    IN  p_order_no VARCHAR(20),
    IN  p_json     TEXT,
    OUT p_msg      VARCHAR(80))
BEGIN
    DECLARE v_cust    VARCHAR(20);
    DECLARE v_status  VARCHAR(10);
    DECLARE v_bal     DECIMAL(10,2);
    DECLARE v_level   TINYINT;
    DECLARE v_over    TINYINT;
    DECLARE v_limit   DECIMAL(10,2);
    DECLARE v_paid    DECIMAL(10,2);
    DECLARE v_total   DECIMAL(10,2);
    DECLARE v_n       INT;
    DECLARE v_i       INT DEFAULT 0;
    DECLARE v_book    VARCHAR(20);
    DECLARE v_qty     INT;
    DECLARE v_ordered INT;
    DECLARE v_shipped INT;
    DECLARE v_stock   INT;
    DECLARE v_need    DECIMAL(10,2) DEFAULT 0;
    DECLARE v_ship    VARCHAR(20);
    DECLARE v_ordered_all INT;
    DECLARE v_shipped_all INT;

    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    IF p_json IS NULL OR JSON_VALID(p_json) = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '发货明细要写成 JSON，如 [{"book_no":"9787","quantity":1}]';
    END IF;

    START TRANSACTION;

    SELECT customer_id, status, paid_amount, total_amount
      INTO v_cust, v_status, v_paid, v_total
      FROM orders WHERE order_no = p_order_no FOR UPDATE;

    IF v_cust IS NULL THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单不存在';
    END IF;
    IF v_status NOT IN ('待付款', '已付款', '部分发货') THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '订单当前状态不允许发货';
    END IF;

    SET v_n = JSON_LENGTH(p_json);
    IF v_n = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '发货明细不能为空';
    END IF;

    /* 第一遍：校验数量、剩余可发、库存 */
    WHILE v_i < v_n DO
        SET v_book = JSON_UNQUOTE(JSON_EXTRACT(p_json, CONCAT('$[', v_i, '].book_no')));
        SET v_qty  = IFNULL(JSON_EXTRACT(p_json, CONCAT('$[', v_i, '].quantity')), 0);

        IF v_qty <= 0 THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '发货数量必须大于 0';
        END IF;

        SELECT quantity INTO v_ordered
          FROM order_item WHERE order_no = p_order_no AND book_no = v_book;
        IF v_ordered IS NULL THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '该订单里没有这本书';
        END IF;

        SELECT IFNULL(SUM(si.quantity), 0) INTO v_shipped
          FROM shipment_item si JOIN shipment s ON s.ship_no = si.ship_no
         WHERE s.order_no = p_order_no AND si.book_no = v_book;

        IF v_shipped + v_qty > v_ordered THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '发货数量超过订单数量';
        END IF;

        SELECT stock INTO v_stock FROM book WHERE book_no = v_book;
        IF v_stock < v_qty THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '库存不足，不能发货';
        END IF;

        SET v_need = v_need + v_qty *
            (SELECT unit_price * discount FROM order_item
              WHERE order_no = p_order_no AND book_no = v_book);

        SET v_i = v_i + 1;
    END WHILE;

    /* 未付清的部分按本次发货金额扣款 */
    SET v_need = LEAST(v_need, IFNULL(v_total, 0) - IFNULL(v_paid, 0));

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

        UPDATE customer SET balance = balance - v_need WHERE customer_id = v_cust;
        INSERT INTO balance_log(customer_id, change_amount, balance_after, type, order_no)
        VALUES (v_cust, -v_need, v_bal - v_need, '发货扣款', p_order_no);
    END IF;

    SET v_ship = CONCAT('SH', DATE_FORMAT(NOW(6), '%y%m%d%H%i%s%f'));

    INSERT INTO shipment(ship_no, order_no, ship_date, amount, status)
    VALUES (v_ship, p_order_no, NOW(), 0, '已发货');

    /* 第二遍：写发货明细，库存由 trg_shipment_item_after 扣减 */
    SET v_i = 0;
    WHILE v_i < v_n DO
        SET v_book = JSON_UNQUOTE(JSON_EXTRACT(p_json, CONCAT('$[', v_i, '].book_no')));
        SET v_qty  = JSON_EXTRACT(p_json, CONCAT('$[', v_i, '].quantity'));

        INSERT INTO shipment_item(ship_no, book_no, quantity)
        VALUES (v_ship, v_book, v_qty);

        SET v_i = v_i + 1;
    END WHILE;

    UPDATE shipment s
       SET s.amount = (SELECT IFNULL(SUM(si.quantity * oi.unit_price * oi.discount), 0)
                         FROM shipment_item si
                         JOIN order_item oi
                           ON oi.order_no = s.order_no AND oi.book_no = si.book_no
                        WHERE si.ship_no = s.ship_no)
     WHERE s.ship_no = v_ship;

    SELECT SUM(quantity) INTO v_ordered_all FROM order_item WHERE order_no = p_order_no;
    SELECT IFNULL(SUM(si.quantity), 0) INTO v_shipped_all
      FROM shipment_item si JOIN shipment s ON s.ship_no = si.ship_no
     WHERE s.order_no = p_order_no;

    UPDATE orders
       SET paid_amount = IFNULL(paid_amount, 0) + v_need,
           status = CASE WHEN v_shipped_all >= v_ordered_all THEN '已发货'
                         ELSE '部分发货' END
     WHERE order_no = p_order_no;

    COMMIT;
    SET p_msg = IF(v_shipped_all >= v_ordered_all, '已全部发货', '部分发货成功');
END $$

DELIMITER ;
