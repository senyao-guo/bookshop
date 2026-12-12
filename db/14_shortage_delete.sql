/* ============================================================
   14_shortage_delete.sql
   按需求原文“到货后删除缺书记录”实现（v2.7）

   改动：
     - p_stock_in：入库后不再把缺书置“已解决”，而是删除该书的缺书记录
       （先删 purchase_shortage 关联，避免外键冲突）。
     - p_receive_purchase：到货后同样删除关联缺书记录，而不是置状态。

   说明：
     - 删除的是该书的全部缺书记录（未解决与已解决都清），相当于“到货即销账”；
     - 采购单本身、入库流水、库存数量不受影响；
     - 如需保留历史，请改用原先的“置已解决”版本（本文件会覆盖，注意）。
   ============================================================ */

SET NAMES utf8mb4;
DELIMITER $$

/* ---------- 1. 入库：加库存并删除缺书记录 ---------- */
DROP PROCEDURE IF EXISTS p_stock_in $$
CREATE PROCEDURE p_stock_in(IN p_book_no VARCHAR(20), IN p_qty INT)
BEGIN
    IF p_qty <= 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '入库数量必须大于0';
    END IF;

    UPDATE book SET stock = stock + p_qty WHERE book_no = p_book_no;
    IF ROW_COUNT() = 0 THEN
        SIGNAL SQLSTATE '45000' SET MESSAGE_TEXT = '该图书不存在';
    END IF;

    /* 先断开关联，再删缺书 */
    DELETE ps FROM purchase_shortage ps
      JOIN shortage s ON s.shortage_id = ps.shortage_id
     WHERE s.book_no = p_book_no;

    DELETE FROM shortage WHERE book_no = p_book_no;
END $$

/* ---------- 2. 采购到货：加库存、删缺书记录、采购单置已到货 ---------- */
DROP PROCEDURE IF EXISTS p_receive_purchase $$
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

    /* 删除缺书记录：先删关联表，再删缺书本身 */
    DELETE FROM purchase_shortage WHERE po_no = p_po_no;

    DELETE s FROM shortage s
      JOIN purchase_item pi ON pi.book_no = s.book_no
     WHERE pi.po_no = p_po_no AND s.book_no IS NOT NULL;

    UPDATE purchase_order SET status = '已到货' WHERE po_no = p_po_no;
    COMMIT;

    SET p_msg = '到货入库成功';
END $$

DELIMITER ;

/* ---------- 3. 一次性清理历史“已解决”记录（新模型不再保留已解决状态） ---------- */
DELETE ps FROM purchase_shortage ps
  JOIN shortage s ON s.shortage_id = ps.shortage_id
 WHERE s.status = '已解决';

DELETE FROM shortage WHERE status = '已解决';