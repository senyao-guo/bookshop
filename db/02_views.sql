USE bookshop;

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
