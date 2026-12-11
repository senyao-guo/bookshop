/* ============================================================
   09_crud_procs.sql
   图书 / 库存 / 供应商的增删改存储过程（v2.2 新增）

   为什么加：
     原先把图书、供应商的增删改写在 C++ DAO 里（直接 INSERT/UPDATE/DELETE），
     数据库侧没有可调用接口，Web 端要做同样的界面就只能自己拼 SQL，
     两端规则容易走偏。这里把写操作也下沉成存储过程，C++ 与 Web 共用。

   约定：
     - 所有过程失败都用 SIGNAL SQLSTATE '45000'，MESSAGE_TEXT 是可直接展示的中文；
     - p_msg / p_new_id 为 OUT 参数；
     - 调用方式：CALL p_book_add(?,?,..., @msg); SELECT @msg;
   ============================================================ */

SET NAMES utf8mb4;
DELIMITER $$

/* ---------- 1. 新增图书 ---------- */
DROP PROCEDURE IF EXISTS p_book_add $$
CREATE PROCEDURE p_book_add(
    IN  p_book_no      VARCHAR(20),
    IN  p_title        VARCHAR(120),
    IN  p_pub_id       INT,
    IN  p_price        DECIMAL(8,2),
    IN  p_stock        INT,
    IN  p_min_stock    INT,
    IN  p_series_id    INT,
    IN  p_volume_no    INT,
    IN  p_location     VARCHAR(20),
    IN  p_publish_date DATE,
    OUT p_msg          VARCHAR(80))
BEGIN
    IF p_book_no IS NULL OR TRIM(p_book_no) = '' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书号不能为空';
    END IF;
    IF p_title IS NULL OR TRIM(p_title) = '' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书名不能为空';
    END IF;
    IF EXISTS (SELECT 1 FROM book WHERE book_no = p_book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书号已存在';
    END IF;
    IF NOT EXISTS (SELECT 1 FROM publisher WHERE pub_id = p_pub_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '出版社不存在';
    END IF;
    IF p_price < 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '定价不能为负数';
    END IF;
    IF IFNULL(p_stock, 0) < 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '库存不能为负数';
    END IF;
    IF p_series_id IS NOT NULL
       AND NOT EXISTS (SELECT 1 FROM series WHERE series_id = p_series_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '丛书不存在';
    END IF;

    INSERT INTO book(book_no, title, pub_id, price, stock, min_stock,
                     series_id, volume_no, location_code, publish_date)
    VALUES (p_book_no, p_title, p_pub_id, p_price, IFNULL(p_stock, 0),
            IFNULL(p_min_stock, 5), p_series_id, p_volume_no, p_location, p_publish_date);

    SET p_msg = '新增图书成功';
END $$

/* ---------- 2. 修改图书（库存不在这里改，见 p_stock_adjust / p_stock_in） ---------- */
DROP PROCEDURE IF EXISTS p_book_update $$
CREATE PROCEDURE p_book_update(
    IN  p_book_no      VARCHAR(20),
    IN  p_title        VARCHAR(120),
    IN  p_pub_id       INT,
    IN  p_price        DECIMAL(8,2),
    IN  p_min_stock    INT,
    IN  p_series_id    INT,
    IN  p_volume_no    INT,
    IN  p_location     VARCHAR(20),
    IN  p_publish_date DATE,
    OUT p_msg          VARCHAR(80))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM book WHERE book_no = p_book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书号不存在';
    END IF;
    IF p_title IS NULL OR TRIM(p_title) = '' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书名不能为空';
    END IF;
    IF NOT EXISTS (SELECT 1 FROM publisher WHERE pub_id = p_pub_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '出版社不存在';
    END IF;
    IF p_price < 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '定价不能为负数';
    END IF;
    IF p_series_id IS NOT NULL
       AND NOT EXISTS (SELECT 1 FROM series WHERE series_id = p_series_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '丛书不存在';
    END IF;

    UPDATE book
       SET title        = p_title,
           pub_id       = p_pub_id,
           price        = p_price,
           min_stock    = IFNULL(p_min_stock, 5),
           series_id    = p_series_id,
           volume_no    = p_volume_no,
           location_code = p_location,
           publish_date = p_publish_date
     WHERE book_no = p_book_no;

    SET p_msg = '修改图书成功';
END $$

/* ---------- 3. 删除图书（有单据引用时拒绝，避免外键报错看不懂） ---------- */
DROP PROCEDURE IF EXISTS p_book_delete $$
CREATE PROCEDURE p_book_delete(IN p_book_no VARCHAR(20), OUT p_msg VARCHAR(80))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM book WHERE book_no = p_book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书号不存在';
    END IF;
    IF EXISTS (SELECT 1 FROM order_item    WHERE book_no = p_book_no)
       OR EXISTS (SELECT 1 FROM shipment_item WHERE book_no = p_book_no)
       OR EXISTS (SELECT 1 FROM purchase_item WHERE book_no = p_book_no)
       OR EXISTS (SELECT 1 FROM shortage      WHERE book_no = p_book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '该书已有订单/发货/采购/缺书记录，不能删除';
    END IF;

    /* 作者、关键字、供货关系属于从属数据，一并清掉 */
    DELETE FROM book_author   WHERE book_no = p_book_no;
    DELETE FROM book_keyword  WHERE book_no = p_book_no;
    DELETE FROM book_supplier WHERE book_no = p_book_no;
    DELETE FROM book          WHERE book_no = p_book_no;

    SET p_msg = '删除图书成功';
END $$

/* ---------- 4. 库存调整（盘点/改绝对数量；入库请用 p_stock_in） ---------- */
DROP PROCEDURE IF EXISTS p_stock_adjust $$
CREATE PROCEDURE p_stock_adjust(IN p_book_no VARCHAR(20), IN p_new_stock INT, OUT p_msg VARCHAR(80))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM book WHERE book_no = p_book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书号不存在';
    END IF;
    IF p_new_stock IS NULL OR p_new_stock < 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '库存不能为负数';
    END IF;

    UPDATE book SET stock = p_new_stock WHERE book_no = p_book_no;

    SET p_msg = '库存已调整';
END $$

/* ---------- 5. 新增供应商 ---------- */
DROP PROCEDURE IF EXISTS p_supplier_add $$
CREATE PROCEDURE p_supplier_add(
    IN  p_name    VARCHAR(80),
    IN  p_contact VARCHAR(20),
    IN  p_phone   VARCHAR(20),
    IN  p_email   VARCHAR(60),
    IN  p_address VARCHAR(120),
    OUT p_new_id  INT)
BEGIN
    IF p_name IS NULL OR TRIM(p_name) = '' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '供应商名称不能为空';
    END IF;

    INSERT INTO supplier(supplier_name, contact, phone, email, address)
    VALUES (p_name, p_contact, p_phone, p_email, p_address);

    SET p_new_id = LAST_INSERT_ID();
END $$

/* ---------- 6. 修改供应商 ---------- */
DROP PROCEDURE IF EXISTS p_supplier_update $$
CREATE PROCEDURE p_supplier_update(
    IN  p_id      INT,
    IN  p_name    VARCHAR(80),
    IN  p_contact VARCHAR(20),
    IN  p_phone   VARCHAR(20),
    IN  p_email   VARCHAR(60),
    IN  p_address VARCHAR(120),
    OUT p_msg     VARCHAR(80))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM supplier WHERE supplier_id = p_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '供应商不存在';
    END IF;
    IF p_name IS NULL OR TRIM(p_name) = '' THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '供应商名称不能为空';
    END IF;

    UPDATE supplier
       SET supplier_name = p_name,
           contact       = p_contact,
           phone         = p_phone,
           email         = p_email,
           address       = p_address
     WHERE supplier_id = p_id;

    SET p_msg = '修改供应商成功';
END $$

/* ---------- 7. 删除供应商（有采购单/缺书引用时拒绝） ---------- */
DROP PROCEDURE IF EXISTS p_supplier_delete $$
CREATE PROCEDURE p_supplier_delete(IN p_id INT, OUT p_msg VARCHAR(80))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM supplier WHERE supplier_id = p_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '供应商不存在';
    END IF;
    IF EXISTS (SELECT 1 FROM purchase_order WHERE supplier_id = p_id)
       OR EXISTS (SELECT 1 FROM shortage      WHERE supplier_id = p_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '该供应商已有采购单或缺书记录，不能删除';
    END IF;

    DELETE FROM book_supplier WHERE supplier_id = p_id;
    DELETE FROM supplier      WHERE supplier_id = p_id;

    SET p_msg = '删除供应商成功';
END $$

/* ---------- 8. 设置图书供货价与到货周期（有则更新，无则新增） ---------- */
DROP PROCEDURE IF EXISTS p_supply_upsert $$
CREATE PROCEDURE p_supply_upsert(
    IN  p_book_no     VARCHAR(20),
    IN  p_supplier_id INT,
    IN  p_price       DECIMAL(8,2),
    IN  p_lead_days   INT,
    OUT p_msg         VARCHAR(80))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM book WHERE book_no = p_book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书号不存在';
    END IF;
    IF NOT EXISTS (SELECT 1 FROM supplier WHERE supplier_id = p_supplier_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '供应商不存在';
    END IF;
    IF p_price < 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '供货价不能为负数';
    END IF;

    INSERT INTO book_supplier(book_no, supplier_id, supply_price, lead_days)
    VALUES (p_book_no, p_supplier_id, p_price, IFNULL(p_lead_days, 7))
    ON DUPLICATE KEY UPDATE
        supply_price = VALUES(supply_price),
        lead_days    = VALUES(lead_days);

    SET p_msg = '供货关系已保存';
END $$

DELIMITER ;
