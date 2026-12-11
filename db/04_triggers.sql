USE bookshop;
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

DROP TRIGGER IF EXISTS trg_order_item_before_upd $$
/* 触发器8：改数量时重算小计（沿用下单时的单价与折扣） */
CREATE TRIGGER trg_order_item_before_upd
BEFORE UPDATE ON order_item
FOR EACH ROW
BEGIN
    SET NEW.amount = ROUND(NEW.unit_price * NEW.quantity * NEW.discount, 2);
END $$

DROP TRIGGER IF EXISTS trg_order_item_after_upd $$
/* 触发器9：改明细后重算订单总额；订单号被改时 OLD/NEW 两边都更新 */
CREATE TRIGGER trg_order_item_after_upd
AFTER UPDATE ON order_item
FOR EACH ROW
BEGIN
    UPDATE orders o
       SET o.total_amount =
           (SELECT IFNULL(SUM(amount), 0) FROM order_item WHERE order_no = o.order_no)
     WHERE o.order_no IN (OLD.order_no, NEW.order_no);
END $$

DROP TRIGGER IF EXISTS trg_order_item_after_del $$
/* 触发器10：删除明细后重算订单总额 */
CREATE TRIGGER trg_order_item_after_del
AFTER DELETE ON order_item
FOR EACH ROW
BEGIN
    UPDATE orders o
       SET o.total_amount =
           (SELECT IFNULL(SUM(amount), 0) FROM order_item WHERE order_no = o.order_no)
     WHERE o.order_no = OLD.order_no;
END $$

DELIMITER ;
