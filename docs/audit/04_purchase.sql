USE bookshop_audit;
SET NAMES utf8mb4;

SELECT 'E0 采购前缺书' AS step, shortage_id, book_no, quantity, supplier_id, status
  FROM shortage ORDER BY shortage_id;

/* E1 供应商1 生成采购单：只应包含 book113 */
CALL p_generate_purchase(1, @po1);
DO SLEEP(1.2);

SELECT 'E1 供应商1的采购单' AS step, @po1 AS po_no,
       (SELECT COUNT(*) FROM purchase_item WHERE po_no=@po1) AS item_cnt,
       (SELECT GROUP_CONCAT(book_no) FROM purchase_item WHERE po_no=@po1) AS books,
       (SELECT total_amount FROM purchase_order WHERE po_no=@po1) AS total;

/* E2 没有缺书的供应商4 仍会生成 0 元采购单 */
CALL p_generate_purchase(4, @po2);
DO SLEEP(1.2);

SELECT 'E2 空采购单' AS step, @po2 AS po_no,
       (SELECT COUNT(*) FROM purchase_item WHERE po_no=@po2) AS item_cnt,
       (SELECT total_amount FROM purchase_order WHERE po_no=@po2) AS total;

/* E3 同一秒内连续生成采购单 -> 单号冲突 */
CALL p_generate_purchase(4, @po3);
CALL p_generate_purchase(4, @po4);

SELECT 'E3 采购后缺书状态' AS step, shortage_id, book_no, supplier_id, status
  FROM shortage ORDER BY shortage_id;
