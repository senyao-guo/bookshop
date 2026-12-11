/* ============================================================
   10_book_ext_procs.sql
   补齐图书作者/关键字的整体设置，以及单条供货关系的删除（v2.3）

   解决的问题：
     1. p_book_add / p_book_update 没有作者、关键字参数，新书加不了作者，
        已有书也改不了；这里用“整体替换”语义补两个过程。
     2. p_supply_upsert 只能加/改，p_supplier_delete 会删掉该供应商的全部
        供货关系；缺一个“只删某本书的某个供应商”。

   参数约定：
     - 作者/关键字用 JSON 数组字符串，例如 '["王珊","萨师煊"]'；
     - 传 '[]' 表示清空；
     - 顺序即数组顺序，写入 author_order / keyword_order（从 1 开始）。
   ============================================================ */

SET NAMES utf8mb4;
DELIMITER $$

/* ---------- 1. 设置一本书的作者（整体替换，最多 4 位） ---------- */
DROP PROCEDURE IF EXISTS p_book_authors_set $$
CREATE PROCEDURE p_book_authors_set(
    IN  p_book_no VARCHAR(20),
    IN  p_json    TEXT,
    OUT p_msg     VARCHAR(80))
BEGIN
    DECLARE v_n    INT;
    DECLARE v_i    INT DEFAULT 0;
    DECLARE v_name VARCHAR(40);
    DECLARE v_aid  INT;

    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    IF NOT EXISTS (SELECT 1 FROM book WHERE book_no = p_book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书号不存在';
    END IF;
    IF p_json IS NULL OR JSON_VALID(p_json) = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '作者列表要写成 JSON 数组，如 ["王珊","萨师煊"]';
    END IF;

    SET v_n = JSON_LENGTH(p_json);
    IF v_n > 4 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '一本书最多 4 位作者';
    END IF;

    START TRANSACTION;
    DELETE FROM book_author WHERE book_no = p_book_no;

    WHILE v_i < v_n DO
        SET v_name = TRIM(JSON_UNQUOTE(JSON_EXTRACT(p_json, CONCAT('$[', v_i, ']'))));
        IF v_name IS NULL OR v_name = '' THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '作者姓名不能为空';
        END IF;

        SET v_aid = NULL;
        SELECT author_id INTO v_aid FROM author WHERE author_name = v_name LIMIT 1;
        IF v_aid IS NULL THEN
            INSERT INTO author(author_name) VALUES (v_name);
            SET v_aid = LAST_INSERT_ID();
        END IF;

        INSERT INTO book_author(book_no, author_id, author_order)
        VALUES (p_book_no, v_aid, v_i + 1);

        SET v_i = v_i + 1;
    END WHILE;

    COMMIT;
    SET p_msg = '作者已更新';
END $$

/* ---------- 2. 设置一本书的关键字（整体替换，最多 10 个） ---------- */
DROP PROCEDURE IF EXISTS p_book_keywords_set $$
CREATE PROCEDURE p_book_keywords_set(
    IN  p_book_no VARCHAR(20),
    IN  p_json    TEXT,
    OUT p_msg     VARCHAR(80))
BEGIN
    DECLARE v_n    INT;
    DECLARE v_i    INT DEFAULT 0;
    DECLARE v_name VARCHAR(30);
    DECLARE v_kid  INT;

    DECLARE EXIT HANDLER FOR SQLEXCEPTION
    BEGIN
        ROLLBACK;
        RESIGNAL;
    END;

    IF NOT EXISTS (SELECT 1 FROM book WHERE book_no = p_book_no) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '书号不存在';
    END IF;
    IF p_json IS NULL OR JSON_VALID(p_json) = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '关键字列表要写成 JSON 数组，如 ["数据库","教材"]';
    END IF;

    SET v_n = JSON_LENGTH(p_json);
    IF v_n > 10 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '一本书最多 10 个关键字';
    END IF;

    START TRANSACTION;
    DELETE FROM book_keyword WHERE book_no = p_book_no;

    WHILE v_i < v_n DO
        SET v_name = TRIM(JSON_UNQUOTE(JSON_EXTRACT(p_json, CONCAT('$[', v_i, ']'))));
        IF v_name IS NULL OR v_name = '' THEN
            SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '关键字不能为空';
        END IF;

        SET v_kid = NULL;
        SELECT keyword_id INTO v_kid FROM keyword WHERE keyword_name = v_name LIMIT 1;
        IF v_kid IS NULL THEN
            INSERT INTO keyword(keyword_name) VALUES (v_name);
            SET v_kid = LAST_INSERT_ID();
        END IF;

        INSERT INTO book_keyword(book_no, keyword_id, keyword_order)
        VALUES (p_book_no, v_kid, v_i + 1);

        SET v_i = v_i + 1;
    END WHILE;

    COMMIT;
    SET p_msg = '关键字已更新';
END $$

/* ---------- 3. 删除某本书的某个供应商供货关系 ---------- */
DROP PROCEDURE IF EXISTS p_supply_delete $$
CREATE PROCEDURE p_supply_delete(
    IN  p_book_no     VARCHAR(20),
    IN  p_supplier_id INT,
    OUT p_msg         VARCHAR(80))
BEGIN
    IF NOT EXISTS (SELECT 1 FROM book_supplier
                    WHERE book_no = p_book_no AND supplier_id = p_supplier_id) THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '这条供货关系不存在';
    END IF;

    DELETE FROM book_supplier
     WHERE book_no = p_book_no AND supplier_id = p_supplier_id;

    SET p_msg = '供货关系已删除';
END $$

DELIMITER ;
