USE bookshop_audit;
SET NAMES utf8mb4;

SELECT 'G1 入库前' AS step,
       (SELECT stock FROM book WHERE book_no='9787111111112') AS stock,
       (SELECT status FROM shortage WHERE book_no='9787111111112') AS shortage_status;

CALL p_stock_in('9787111111112', 5);

SELECT 'G2 入库后' AS step,
       (SELECT stock FROM book WHERE book_no='9787111111112') AS stock,
       (SELECT status FROM shortage WHERE book_no='9787111111112') AS shortage_status;

CALL p_check_min_stock();

SELECT 'G3 库存下限检查后缺书数' AS step,
       (SELECT COUNT(*) FROM shortage WHERE source='库存下限') AS auto_shortage_cnt;

/* G4 不存在的书入库 -> 报错 */
CALL p_stock_in('NOT-EXIST', 1);
