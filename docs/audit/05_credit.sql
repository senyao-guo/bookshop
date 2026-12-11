USE bookshop_audit;
SET NAMES utf8mb4;

/* F1 累计购书额从不更新（audit1 已经发过货，total_buy 仍为 0） */
SELECT 'F1 发货后 total_buy' AS step, customer_id, total_buy, credit_level
  FROM customer WHERE customer_id IN ('audit1','audit2');

/* F2 月初自动调级：total_buy=0 的客户全部被降为 1 级 */
INSERT INTO customer(customer_id,password,name,balance,credit_level,total_buy)
VALUES('audit3','x','审计客户3',0.00,5,0.00);

CALL p_adjust_credit();

SELECT 'F2 调级后' AS step, customer_id, total_buy, credit_level
  FROM customer ORDER BY customer_id;
