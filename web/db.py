"""数据库访问层：所有 SQL 集中在这里，页面代码不拼 SQL。"""
import os

import pymysql
from pymysql.cursors import DictCursor

DB = {
    "host": os.getenv("BOOKSHOP_DB_HOST", "127.0.0.1"),
    "port": int(os.getenv("BOOKSHOP_DB_PORT", "3306")),
    "user": os.getenv("BOOKSHOP_DB_USER", "bookshop"),
    "password": os.getenv("BOOKSHOP_DB_PASSWORD", "Bookshop@123"),
    "database": os.getenv("BOOKSHOP_DB_NAME", "bookshop"),
    "charset": "utf8mb4",
    "cursorclass": DictCursor,
    "autocommit": False,
}


def connect():
    return pymysql.connect(**DB)


def query_all(sql, args=()):
    conn = connect()
    try:
        with conn.cursor() as cur:
            cur.execute(sql, args)
            return cur.fetchall()
    finally:
        conn.close()


def query_one(sql, args=()):
    conn = connect()
    try:
        with conn.cursor() as cur:
            cur.execute(sql, args)
            return cur.fetchone()
    finally:
        conn.close()


def execute(sql, args=()):
    """执行单条写语句，返回自增主键（如有）。"""
    conn = connect()
    try:
        with conn.cursor() as cur:
            cur.execute(sql, args)
        conn.commit()
        return cur.lastrowid
    except Exception:
        conn.rollback()
        raise
    finally:
        conn.close()


def call_proc_msg(call_sql, args=()):
    """调用带 OUT @msg 的存储过程，返回消息（同一连接）。"""
    conn = connect()
    try:
        with conn.cursor() as cur:
            cur.execute(call_sql, args)
            while cur.nextset():
                pass
            cur.execute("SELECT @msg AS msg")
            row = cur.fetchone()
        conn.commit()
        return row["msg"] if row else ""
    except Exception:
        conn.rollback()
        raise
    finally:
        conn.close()


def create_order(customer_id, ship_address, items):
    """items: [(book_no, qty), ...]；金额与折扣由数据库触发器计算。"""
    from datetime import datetime

    conn = connect()
    try:
        with conn.cursor() as cur:
            for _ in range(20):
                order_no = "O" + datetime.now().strftime("%Y%m%d%H%M%S") + f"{__import__('random').randint(0, 9999):04d}"
                cur.execute("SELECT 1 FROM orders WHERE order_no=%s", (order_no,))
                if not cur.fetchone():
                    break
            cur.execute(
                "INSERT INTO orders(order_no, customer_id, ship_address, status) VALUES (%s,%s,%s,'待付款')",
                (order_no, customer_id, ship_address),
            )
            for book_no, qty in items:
                cur.execute(
                    "INSERT INTO order_item(order_no, book_no, quantity) VALUES (%s,%s,%s)",
                    (order_no, book_no, qty),
                )
        conn.commit()
        return order_no
    except Exception:
        conn.rollback()
        raise
    finally:
        conn.close()
