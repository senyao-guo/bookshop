/* ============================================================
   08_demo_data.sql —— 演示数据（在 v2 结构上执行，只跑一次）
   目的：把库里从 3 本测试书扩成可以完整演示“缺书→采购→到货”的数据集
   注意：
     1. 不删除任何现有数据，只做新增和一个空采购单的清理；
     2. 密码统一为 123456 的 SHA-256；
     3. 重复执行会产生重复的作者/关键字关系，请勿重跑；
     4. 本文件**故意不写 USE bookshop**：执行前先选中目标库。
        Navicat：右键 bookshop → 新建查询；
        命令行：mysql -uroot -p bookshop < 08_demo_data.sql
        （曾经因为脚本里写死 USE bookshop，测试克隆库时把数据写进了正式库）
   ============================================================ */

SET NAMES utf8mb4;

/* ---------- 0. 清掉旧版过程留下的空采购单（0 明细的） ---------- */
DELETE FROM purchase_order
 WHERE po_no = 'PO20261202181255'
   AND NOT EXISTS (SELECT 1 FROM purchase_item pi WHERE pi.po_no = purchase_order.po_no);

/* ---------- 1. 出版社（现有：1 清华、2 人邮） ---------- */
INSERT IGNORE INTO publisher (pub_name, contact, phone, email, address) VALUES
 ('机械工业出版社', '王编辑', '010-88379000', 'cmp@example.com',  '北京市西城区百万庄大街22号'),
 ('电子工业出版社', '刘编辑', '010-88254888', 'phei@example.com', '北京市海淀区万寿路173信箱'),
 ('高等教育出版社', '陈编辑', '010-58581000', 'hep@example.com',  '北京市西城区德外大街4号');

/* ---------- 2. 丛书 ---------- */
INSERT IGNORE INTO series (series_name, pub_id, volume_count)
SELECT '计算机科学丛书', pub_id, 12 FROM publisher WHERE pub_name = '机械工业出版社';

INSERT IGNORE INTO series (series_name, pub_id, volume_count)
SELECT '数学经典译丛', pub_id, 6 FROM publisher WHERE pub_name = '高等教育出版社';

/* ---------- 3. 图书（现有 3 本不动，新增 9 本） ---------- */
INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787111544937', '深入理解计算机系统', pub_id, 139.00,  6, 3, NULL, NULL, 'A-05-01', '2016-11-01'
  FROM publisher WHERE pub_name = '机械工业出版社';

INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787111213826', '算法导论（第3版）', pub_id, 128.00,  8, 3, NULL, NULL, 'A-05-02', '2013-01-01'
  FROM publisher WHERE pub_name = '机械工业出版社';

INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787121310928', '数据结构与算法分析', pub_id, 59.00,   2, 5, NULL, NULL, 'A-06-01', '2019-03-01'
  FROM publisher WHERE pub_name = '电子工业出版社';

INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787040396638', '线性代数（第2版）', pub_id, 28.00, 30, 5, series_id, 1, 'B-01-01', '2020-08-01'
  FROM publisher JOIN series USING (pub_id)
 WHERE publisher.pub_name = '高等教育出版社' AND series.series_name = '数学经典译丛'
 LIMIT 1;

INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787040396652', '概率论与数理统计', pub_id, 35.00, 25, 5, series_id, 2, 'B-01-02', '2019-09-01'
  FROM publisher JOIN series USING (pub_id)
 WHERE publisher.pub_name = '高等教育出版社' AND series.series_name = '数学经典译丛'
 LIMIT 1;

INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787115428028', 'C++ Primer（第5版）', pub_id, 99.00, 12, 3, NULL, NULL, 'A-07-01', '2013-09-01'
  FROM publisher WHERE pub_name = '人民邮电出版社';

INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787121356438', '操作系统概念', pub_id, 89.00,  0, 5, NULL, NULL, 'A-06-02', '2018-05-01'
  FROM publisher WHERE pub_name = '电子工业出版社';

INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787302563664', '软件工程导论（第6版）', pub_id, 42.00, 18, 5, NULL, NULL, 'A-08-01', '2013-08-01'
  FROM publisher WHERE pub_name = '清华大学出版社';

INSERT IGNORE INTO book
 (book_no, title, pub_id, price, stock, min_stock, series_id, volume_no, location_code, publish_date)
SELECT '9787111672760', '计算机网络（第7版）', pub_id, 45.00,  3, 5, NULL, NULL, 'A-05-03', '2017-01-01'
  FROM publisher WHERE pub_name = '机械工业出版社';

/* ---------- 4. 作者 ---------- */
INSERT IGNORE INTO author (author_name) VALUES
 ('Randal E. Bryant'), ('David R. O''Hallaron'),
 ('Thomas H. Cormen'), ('Charles E. Leiserson'),
 ('Mark Allen Weiss'),
 ('David G. Luenberger'),
 ('盛骤'), ('谢式千'),
 ('Stanley B. Lippman'),
 ('Abraham Silberschatz'),
 ('张海藩'),
 ('谢希仁');

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787111544937', author_id, 1 FROM author WHERE author_name = 'Randal E. Bryant';
INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787111544937', author_id, 2 FROM author WHERE author_name = 'David R. O''Hallaron';

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787111213826', author_id, 1 FROM author WHERE author_name = 'Thomas H. Cormen';
INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787111213826', author_id, 2 FROM author WHERE author_name = 'Charles E. Leiserson';

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787121310928', author_id, 1 FROM author WHERE author_name = 'Mark Allen Weiss';

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787040396638', author_id, 1 FROM author WHERE author_name = 'David G. Luenberger';

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787040396652', author_id, 1 FROM author WHERE author_name = '盛骤';
INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787040396652', author_id, 2 FROM author WHERE author_name = '谢式千';

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787115428028', author_id, 1 FROM author WHERE author_name = 'Stanley B. Lippman';

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787121356438', author_id, 1 FROM author WHERE author_name = 'Abraham Silberschatz';

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787302563664', author_id, 1 FROM author WHERE author_name = '张海藩';

INSERT IGNORE INTO book_author (book_no, author_id, author_order)
SELECT '9787111672760', author_id, 1 FROM author WHERE author_name = '谢希仁';

/* ---------- 5. 关键字 ---------- */
INSERT IGNORE INTO keyword (keyword_name) VALUES
 ('计算机系统'), ('算法'), ('数据结构'), ('操作系统'),
 ('线性代数'), ('概率论'), ('计算机网络'), ('软件工程'), ('C++'), ('教材');

INSERT IGNORE INTO book_keyword (book_no, keyword_id, keyword_order)
SELECT b.book_no, k.keyword_id, v.ord
  FROM (SELECT '9787111544937' AS bn, '计算机系统' AS kn, 1 AS ord
        UNION ALL SELECT '9787111544937', '教材', 2
        UNION ALL SELECT '9787111213826', '算法', 1
        UNION ALL SELECT '9787111213826', '教材', 2
        UNION ALL SELECT '9787121310928', '数据结构', 1
        UNION ALL SELECT '9787121310928', '算法', 2
        UNION ALL SELECT '9787040396638', '线性代数', 1
        UNION ALL SELECT '9787040396638', '教材', 2
        UNION ALL SELECT '9787040396652', '概率论', 1
        UNION ALL SELECT '9787040396652', '教材', 2
        UNION ALL SELECT '9787115428028', 'C++', 1
        UNION ALL SELECT '9787115428028', '教材', 2
        UNION ALL SELECT '9787121356438', '操作系统', 1
        UNION ALL SELECT '9787302563664', '软件工程', 1
        UNION ALL SELECT '9787111672760', '计算机网络', 1) v
  JOIN book b    ON b.book_no = v.bn
  JOIN keyword k ON k.keyword_name = v.kn;

/* ---------- 6. 供应商与供货关系 ---------- */
INSERT IGNORE INTO supplier (supplier_name, contact, phone, email, address) VALUES
 ('北京新华发行集团', '马经理', '010-63543000', 'xh@example.com', '北京市西城区西长安街'),
 ('上海世纪出版发行', '朱经理', '021-64370000', 'sj@example.com', '上海市黄浦区绍兴路');

INSERT IGNORE INTO book_supplier (book_no, supplier_id, supply_price, lead_days)
SELECT v.bn, s.supplier_id, v.price, v.days
  FROM (SELECT '9787111544937' AS bn, '北京新华发行集团' AS sn, 104.25 AS price, 3 AS days
        UNION ALL SELECT '9787111213826', '北京新华发行集团',  96.00, 3
        UNION ALL SELECT '9787121310928', '上海世纪出版发行',  44.25, 4
        UNION ALL SELECT '9787040396638', '北京新华发行集团',  21.00, 5
        UNION ALL SELECT '9787040396652', '北京新华发行集团',  26.25, 5
        UNION ALL SELECT '9787115428028', '上海世纪出版发行',  74.25, 2
        UNION ALL SELECT '9787121356438', '上海世纪出版发行',  66.75, 4
        UNION ALL SELECT '9787302563664', '北京新华发行集团',  31.50, 3
        UNION ALL SELECT '9787111672760', '北京新华发行集团',  33.75, 3) v
  JOIN supplier s ON s.supplier_name = v.sn;

/* ---------- 7. 客户（密码均为 123456） ---------- */
INSERT IGNORE INTO customer
 (customer_id, password, name, address, phone, email, balance, credit_level, total_buy) VALUES
 ('C1002', SHA2('123456', 256), '张伟', '北京市海淀区中关村大街1号', '13800000001', 'zhangwei@example.com',  500.00, 1, 0.00),
 ('C1003', SHA2('123456', 256), '李娜', '上海市浦东新区世纪大道100号', '13800000002', 'lina@example.com',   2000.00, 4, 2600.00),
 ('C1004', SHA2('123456', 256), '王芳', '广州市天河区体育西路',      '13800000003', 'wangfang@example.com', 1000.00, 5, 5300.00);

/* ---------- 8. 演示订单（金额由触发器算） ---------- */
INSERT IGNORE INTO orders (order_no, customer_id, ship_address, status) VALUES
 ('O20261210001', 'C1002', '北京市海淀区中关村大街1号', '待付款'),
 ('O20261210002', 'C1003', '上海市浦东新区世纪大道100号', '待付款');

INSERT IGNORE INTO order_item (order_no, book_no, quantity) VALUES
 ('O20261210001', '9787111544937', 1),
 ('O20261210001', '9787121310928', 1),
 ('O20261210002', '9787040396638', 2);

/* ---------- 9. 让低库存自动生成缺书（p_check_min_stock） ---------- */
CALL p_check_min_stock();

/* ---------- 10. 自检 ---------- */
SELECT '图书' AS 对象, COUNT(*) AS 数量 FROM book
UNION ALL SELECT '作者',       COUNT(*) FROM author
UNION ALL SELECT '关键字',     COUNT(*) FROM keyword
UNION ALL SELECT '出版社',     COUNT(*) FROM publisher
UNION ALL SELECT '丛书',       COUNT(*) FROM series
UNION ALL SELECT '供应商',     COUNT(*) FROM supplier
UNION ALL SELECT '客户',       COUNT(*) FROM customer
UNION ALL SELECT '订单',       COUNT(*) FROM orders
UNION ALL SELECT '未解决缺书', COUNT(*) FROM shortage WHERE status <> '已解决'
UNION ALL SELECT '采购单',     COUNT(*) FROM purchase_order;
