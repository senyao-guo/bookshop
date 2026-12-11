/* ============================================================
   bookshop v2 增量升级脚本（不删库、不删数据）
   ------------------------------------------------------------
   适用：已有 v1 结构的 bookshop，保留现有书目/客户/订单/发货数据
   执行：mysql --default-character-set=utf8mb4 -uroot -p 库名 < 07_upgrade_v2.sql
   说明：本脚本等价于 db.zip 的 01+02+03+04，
         但把“DROP DATABASE 重建”换成 ALTER / CREATE IF NOT EXISTS，
         并且保留 v1 已有的 3 个金额同步触发器。
   ============================================================ */
SET NAMES utf8mb4;

/* ---------- 1. 新增 3 张表（只新增，不动老表） ---------- */

CREATE TABLE IF NOT EXISTS staff (
    staff_id   VARCHAR(20) PRIMARY KEY COMMENT '员工账号',
    staff_name VARCHAR(40) NOT NULL COMMENT '姓名',
    password   VARCHAR(64) NOT NULL COMMENT '登录密码（SHA-256）',
    role       ENUM('管理员','库管','客服') NOT NULL DEFAULT '管理员' COMMENT '角色',
    status     ENUM('在职','离职') NOT NULL DEFAULT '在职' COMMENT '在职状态',
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '创建时间'
) ENGINE = InnoDB COMMENT = '员工账号';

CREATE TABLE IF NOT EXISTS balance_log (
    log_id         BIGINT AUTO_INCREMENT PRIMARY KEY COMMENT '流水号',
    customer_id    VARCHAR(20) NOT NULL COMMENT '客户',
    change_amount  DECIMAL(10,2) NOT NULL COMMENT '变动金额（正=入账，负=扣款）',
    balance_after  DECIMAL(10,2) NOT NULL COMMENT '变动后余额',
    type           ENUM('充值','发货扣款','退款','调整') NOT NULL COMMENT '变动类型',
    order_no       VARCHAR(20) NULL COMMENT '关联订单（发货扣款时）',
    operator       VARCHAR(20) NULL COMMENT '操作员（书店端操作时）',
    memo           VARCHAR(60) NULL COMMENT '备注',
    created_at     DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP COMMENT '发生时间',
    KEY idx_blog_cust (customer_id),
    KEY idx_blog_order (order_no),
    KEY idx_blog_time (created_at),
    CONSTRAINT fk_blog_cust  FOREIGN KEY (customer_id) REFERENCES customer(customer_id),
    CONSTRAINT fk_blog_order FOREIGN KEY (order_no)    REFERENCES orders(order_no)
) ENGINE = InnoDB COMMENT = '客户余额流水';

CREATE TABLE IF NOT EXISTS purchase_shortage (
    po_no       VARCHAR(20) NOT NULL COMMENT '采购单号',
    shortage_id INT NOT NULL COMMENT '缺书登记号',
    PRIMARY KEY (po_no, shortage_id),
    CONSTRAINT fk_ps_po     FOREIGN KEY (po_no)       REFERENCES purchase_order(po_no),
    CONSTRAINT fk_ps_short  FOREIGN KEY (shortage_id) REFERENCES shortage(shortage_id)
) ENGINE = InnoDB COMMENT = '采购单与缺书记录的关联';

/* ---------- 2. shortage 增加生成列 + 唯一索引（同书只留一条未解决） ---------- */
ALTER TABLE shortage
    ADD COLUMN active_book_no VARCHAR(20)
        GENERATED ALWAYS AS (IF(status <> '已解决', book_no, NULL)) STORED
        COMMENT '未解决书号（唯一约束用）',
    ADD UNIQUE KEY uk_shortage_active (active_book_no);

/* ---------- 3. 视图（全部 CREATE OR REPLACE，原有 5 个顺序不变） ---------- */
/* 视图1：书目综合查询（含出版社、丛书、作者、关键字、库存状态） */
CREATE OR REPLACE VIEW v_book_info AS
SELECT b.book_no,
       b.title,
       p.pub_name,
       b.price,
       b.stock,
       b.min_stock,
       CASE WHEN b.stock < b.min_stock THEN '需补货' ELSE '正常' END AS stock_flag,
       IFNULL(sr.series_name, '—') AS series_name,
       (SELECT GROUP_CONCAT(a.author_name ORDER BY ba.author_order SEPARATOR '/')
          FROM book_author ba
          JOIN author a ON a.author_id = ba.author_id
         WHERE ba.book_no = b.book_no) AS authors,
       (SELECT GROUP_CONCAT(k.keyword_name ORDER BY bk.keyword_order SEPARATOR ',')
          FROM book_keyword bk
          JOIN keyword k ON k.keyword_id = bk.keyword_id
         WHERE bk.book_no = b.book_no) AS keywords
  FROM book b
  JOIN publisher p ON p.pub_id = b.pub_id
  LEFT JOIN series sr ON sr.series_id = b.series_id;

/* 视图2：可售书目（有库存） */
CREATE OR REPLACE VIEW v_available_book AS
SELECT * FROM v_book_info WHERE stock > 0;

/* 视图3：低于最低存书量的图书（缺书预警） */
CREATE OR REPLACE VIEW v_low_stock AS
SELECT book_no, title, stock, min_stock, min_stock - stock AS need_qty
  FROM book
 WHERE stock < min_stock;

/* 视图4：待处理缺书清单 */
CREATE OR REPLACE VIEW v_shortage_list AS
SELECT s.shortage_id, s.book_no, s.book_title,
       sup.supplier_name, s.quantity, s.reg_date, s.source, s.status
  FROM shortage s
  LEFT JOIN supplier sup ON sup.supplier_id = s.supplier_id
 WHERE s.status <> '已解决';

/* 视图5：订单明细（订单、客户、书目、折扣、小计） */
CREATE OR REPLACE VIEW v_order_detail AS
SELECT o.order_no, o.order_date,
       c.customer_id, c.name AS customer_name,
       oi.book_no, b.title, oi.quantity,
       oi.unit_price, oi.discount, oi.amount,
       o.status
  FROM orders o
  JOIN customer c   ON c.customer_id = o.customer_id
  JOIN order_item oi ON oi.order_no   = o.order_no
  JOIN book b       ON b.book_no      = oi.book_no;

/* 视图6：客户档案与购书汇总（信用等级、折扣、订单数、累计金额） */
CREATE OR REPLACE VIEW v_customer_summary AS
SELECT c.customer_id, c.name, c.balance,
       l.level AS credit_level, l.discount,
       COUNT(DISTINCT o.order_no)          AS order_count,
       IFNULL(SUM(o.total_amount), 0)      AS order_amount,
       c.total_buy
  FROM customer c
  JOIN credit_level l ON l.level = c.credit_level
  LEFT JOIN orders o  ON o.customer_id = c.customer_id
 GROUP BY c.customer_id, c.name, c.balance, l.level, l.discount, c.total_buy;

/* 视图7：发货明细（客户可直接查） */
CREATE OR REPLACE VIEW v_shipment_detail AS
SELECT sh.ship_no, sh.order_no, sh.ship_date, sh.express_no, sh.status, sh.amount,
       c.customer_id, c.name AS customer_name,
       si.book_no, b.title, si.quantity
  FROM shipment sh
  JOIN orders o      ON o.order_no = sh.order_no
  JOIN customer c    ON c.customer_id = o.customer_id
  JOIN shipment_item si ON si.ship_no = sh.ship_no
  JOIN book b        ON b.book_no = si.book_no;

/* 视图8：采购明细（含供应商与金额） */
CREATE OR REPLACE VIEW v_purchase_detail AS
SELECT po.po_no, po.order_date, po.status, po.total_amount,
       s.supplier_name,
       pi.book_no, b.title, pi.quantity, pi.purchase_price,
       ROUND(pi.quantity * pi.purchase_price, 2) AS amount
  FROM purchase_order po
  JOIN supplier s     ON s.supplier_id = po.supplier_id
  JOIN purchase_item pi ON pi.po_no = po.po_no
  JOIN book b         ON b.book_no = pi.book_no;

/* ---------- 4. 存储过程（8 个，签名不变） ---------- */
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

/* ---------- 5. 触发器（v2 的 7 个） ---------- */
DELIMITER $$

DROP TRIGGER IF EXISTS trg_book_author_limit $$
/* 触发器1：一本书的作者最多 4 位 */
CREATE TRIGGER trg_book_author_limit
BEFORE INSERT ON book_author
FOR EACH ROW
BEGIN
    DECLARE n INT;
    SELECT COUNT(*) INTO n FROM book_author WHERE book_no = NEW.book_no;
    IF n >= 4 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '一本书最多只能有4位作者';
    END IF;
END $$

DROP TRIGGER IF EXISTS trg_book_keyword_limit $$
/* 触发器2：一本书的关键字最多 10 个 */
CREATE TRIGGER trg_book_keyword_limit
BEFORE INSERT ON book_keyword
FOR EACH ROW
BEGIN
    DECLARE n INT;
    SELECT COUNT(*) INTO n FROM book_keyword WHERE book_no = NEW.book_no;
    IF n >= 10 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '一本书最多只能有10个关键字';
    END IF;
END $$

DROP TRIGGER IF EXISTS trg_order_item_before $$
/* 触发器3：写入订单明细时按客户信用等级取折扣并计算小计 */
CREATE TRIGGER trg_order_item_before
BEFORE INSERT ON order_item
FOR EACH ROW
BEGIN
    DECLARE v_price DECIMAL(8,2);
    DECLARE v_disc  DECIMAL(4,2);
    IF NOT EXISTS (SELECT 1 FROM book WHERE book_no = NEW.book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '该书目不在供书目录中';
    END IF;
    SELECT price INTO v_price FROM book WHERE book_no = NEW.book_no;
    SELECT l.discount INTO v_disc
      FROM orders o
      JOIN customer c     ON c.customer_id = o.customer_id
      JOIN credit_level l ON l.level = c.credit_level
     WHERE o.order_no = NEW.order_no;
    SET NEW.unit_price = v_price;
    SET NEW.discount   = v_disc;
    SET NEW.amount     = ROUND(v_price * NEW.quantity * v_disc, 2);
END $$

DROP TRIGGER IF EXISTS trg_order_item_after $$
/* 触发器4：库存不足时自动登记缺书（同书不重复），并汇总订单金额 */
CREATE TRIGGER trg_order_item_after
AFTER INSERT ON order_item
FOR EACH ROW
BEGIN
    DECLARE v_stock INT;
    DECLARE v_title VARCHAR(120);
    DECLARE v_pub   VARCHAR(60);
    SELECT stock INTO v_stock FROM book WHERE book_no = NEW.book_no;
    IF v_stock < NEW.quantity
       AND NOT EXISTS (SELECT 1 FROM shortage s
                        WHERE s.book_no = NEW.book_no AND s.status <> '已解决') THEN
        SELECT b.title, p.pub_name INTO v_title, v_pub
          FROM book b JOIN publisher p ON p.pub_id = b.pub_id
         WHERE b.book_no = NEW.book_no;
        INSERT INTO shortage(book_no, book_title, pub_name, quantity, source, customer_id)
        VALUES (NEW.book_no, v_title, v_pub, NEW.quantity - v_stock, '顾客请求',
                (SELECT customer_id FROM orders WHERE order_no = NEW.order_no));
    END IF;
    UPDATE orders
       SET total_amount = (SELECT IFNULL(SUM(amount), 0) FROM order_item
                            WHERE order_no = NEW.order_no)
     WHERE order_no = NEW.order_no;
END $$

DROP TRIGGER IF EXISTS trg_shipment_item_before $$
/* 触发器5：发货前检查库存，不得超发 */
CREATE TRIGGER trg_shipment_item_before
BEFORE INSERT ON shipment_item
FOR EACH ROW
BEGIN
    DECLARE v_stock INT;
    SELECT stock INTO v_stock FROM book WHERE book_no = NEW.book_no;
    IF v_stock < NEW.quantity THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '库存不足，不能发货';
    END IF;
END $$

DROP TRIGGER IF EXISTS trg_shipment_item_after $$
/* 触发器6：发货明细写入后扣减库存 */
CREATE TRIGGER trg_shipment_item_after
AFTER INSERT ON shipment_item
FOR EACH ROW
BEGIN
    UPDATE book SET stock = stock - NEW.quantity WHERE book_no = NEW.book_no;
END $$

DROP TRIGGER IF EXISTS trg_book_low_stock $$
/* 触发器7：库存跌破最低存书量时自动登记缺书（不重复，数量取最大） */
CREATE TRIGGER trg_book_low_stock
AFTER UPDATE ON book
FOR EACH ROW
BEGIN
    IF NEW.stock < NEW.min_stock AND NEW.stock <> OLD.stock THEN
        IF EXISTS (SELECT 1 FROM shortage s
                    WHERE s.book_no = NEW.book_no AND s.status <> '已解决') THEN
            UPDATE shortage
               SET quantity = GREATEST(quantity, NEW.min_stock - NEW.stock)
             WHERE book_no = NEW.book_no AND status <> '已解决';
        ELSE
            INSERT INTO shortage(book_no, book_title, pub_name, quantity, source)
            SELECT NEW.book_no, NEW.title, p.pub_name,
                   NEW.min_stock - NEW.stock, '库存下限'
              FROM publisher p
             WHERE p.pub_id = NEW.pub_id;
        END IF;
    END IF;
END $$

DELIMITER ;
/* ---------- 6. 员工账号种子（幂等，重复执行不报错） ---------- */
INSERT IGNORE INTO staff (staff_id, staff_name, password, role) VALUES
 ('admin',   '系统管理员', SHA2('123456', 256), '管理员'),
 ('keeper',  '库管员',     SHA2('123456', 256), '库管'),
 ('service', '客服专员',   SHA2('123456', 256), '客服');

/* ---------- 7. 金额同步补丁触发器（v1 已有，保留；v2 重建时会缺失） ---------- */
DROP TRIGGER IF EXISTS trg_order_item_before_upd;
DELIMITER $$
CREATE TRIGGER trg_order_item_before_upd
BEFORE UPDATE ON order_item
FOR EACH ROW
BEGIN
    SET NEW.amount = ROUND(NEW.unit_price * NEW.quantity * NEW.discount, 2);
END$$
DELIMITER ;

DROP TRIGGER IF EXISTS trg_order_item_after_upd;
DELIMITER $$
CREATE TRIGGER trg_order_item_after_upd
AFTER UPDATE ON order_item
FOR EACH ROW
BEGIN
    UPDATE orders o
       SET o.total_amount =
           (SELECT IFNULL(SUM(amount), 0) FROM order_item WHERE order_no = o.order_no)
     WHERE o.order_no IN (OLD.order_no, NEW.order_no);
END$$
DELIMITER ;

DROP TRIGGER IF EXISTS trg_order_item_after_del;
DELIMITER $$
CREATE TRIGGER trg_order_item_after_del
AFTER DELETE ON order_item
FOR EACH ROW
BEGIN
    UPDATE orders o
       SET o.total_amount =
           (SELECT IFNULL(SUM(amount), 0) FROM order_item WHERE order_no = o.order_no)
     WHERE o.order_no = OLD.order_no;
END$$
DELIMITER ;

/* ---------- 8. 升级自检 ---------- */
SELECT 'tables' AS obj,
       (SELECT COUNT(*) FROM information_schema.TABLES
         WHERE TABLE_SCHEMA = DATABASE() AND TABLE_TYPE = 'BASE TABLE') AS cnt
UNION ALL
SELECT 'views',
       (SELECT COUNT(*) FROM information_schema.VIEWS WHERE TABLE_SCHEMA = DATABASE())
UNION ALL
SELECT 'procedures',
       (SELECT COUNT(*) FROM information_schema.ROUTINES
         WHERE ROUTINE_SCHEMA = DATABASE() AND ROUTINE_TYPE = 'PROCEDURE')
UNION ALL
SELECT 'triggers',
       (SELECT COUNT(*) FROM information_schema.TRIGGERS WHERE TRIGGER_SCHEMA = DATABASE())
UNION ALL
SELECT 'staff',
       (SELECT COUNT(*) FROM staff);
