/* ============================================================
   04b_triggers_amount_sync.sql
   order_item 金额同步触发器（v2 的 04_triggers.sql 里没有这三个）

   背景：
     原库只有 INSERT 触发器 trg_order_item_before / trg_order_item_after，
     所以改数量或删明细后金额不会变：
        UPDATE order_item SET quantity=quantity+1;  -- 小计金额不变（错）
        DELETE FROM order_item;                     -- 订单总额不变（错）
     本文件补 3 个触发器，覆盖 UPDATE / DELETE。

   执行位置：
     Navicat：打开 bookshop 连接 → 新建查询 → 全选执行
     命令行：mysql -uroot -p bookshop < 04b_triggers_amount_sync.sql

   执行顺序要求：
     如果是全新重建（01→05），必须在 04_triggers.sql 之后再执行本文件；
     如果是在现有库上执行，直接跑即可（幂等，重复执行不报错）。
   ============================================================ */

USE bookshop;

/* ---------- 1. 改数量时重算小计 ---------- */
DROP TRIGGER IF EXISTS trg_order_item_before_upd;
DELIMITER $$

CREATE TRIGGER trg_order_item_before_upd
BEFORE UPDATE ON order_item
FOR EACH ROW
BEGIN
    /* 用下单时保存的 unit_price 和 discount，避免改数量时价格被重取 */
    SET NEW.amount = ROUND(NEW.unit_price * NEW.quantity * NEW.discount, 2);
END$$

DELIMITER ;

/* ---------- 2. 改明细后重算订单总额 ---------- */
/* OLD/NEW 都算上：万一订单号被改了，两边订单的总额都要更新 */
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

/* ---------- 3. 删明细后重算订单总额 ---------- */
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

/* ---------- 4. 执行后自检：应看到 10 个触发器 ---------- */
SELECT TRIGGER_NAME, ACTION_TIMING, EVENT_MANIPULATION, EVENT_OBJECT_TABLE
  FROM information_schema.TRIGGERS
 WHERE TRIGGER_SCHEMA = 'bookshop'
 ORDER BY EVENT_OBJECT_TABLE, ACTION_TIMING, TRIGGER_NAME;

/* ============================================================
   5. 验证脚本（在事务里跑完会 ROLLBACK，不改真实数据）
      把 'O1001' 和 '9787115501234' 换成你库里真实存在的订单号和书号
   ============================================================ */
/*
USE bookshop;

START TRANSACTION;

-- 初始
SELECT order_no, book_no, quantity, unit_price, discount, amount FROM order_item WHERE order_no='O1001';
SELECT order_no, total_amount FROM orders WHERE order_no='O1001';

-- 改数量：小计和订单总额都应跟着变
UPDATE order_item SET quantity = quantity + 1 WHERE order_no='O1001' AND book_no='9787115501234';
SELECT quantity, amount FROM order_item WHERE order_no='O1001';   -- 预期 amount 变大
SELECT total_amount FROM orders WHERE order_no='O1001';           -- 预期同步变大

-- 删明细：订单总额应变 0
DELETE FROM order_item WHERE order_no='O1001';
SELECT total_amount FROM orders WHERE order_no='O1001';           -- 预期 0.00

ROLLBACK;

-- 回滚后应恢复原值
SELECT quantity, amount FROM order_item WHERE order_no='O1001';
SELECT total_amount FROM orders WHERE order_no='O1001';
*/
