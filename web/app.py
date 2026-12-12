"""网上书店 · 顾客端 Web（Flask + PyMySQL）

运行：python app.py   →  http://127.0.0.1:5077
"""
import hashlib
import os
from functools import wraps

from flask import Flask, flash, redirect, render_template, request, session, url_for

from db import call_proc_msg, create_order, execute, query_all, query_one

app = Flask(__name__)
app.secret_key = os.getenv("BOOKSHOP_SECRET", "bookshop-dev-secret-2026")

STATUS_CLASS = {
    "待付款": "warn",
    "已付款": "info",
    "部分发货": "info",
    "已发货": "ok",
    "已完成": "ok",
    "已取消": "muted",
}


def sha256(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def login_required(fn):
    @wraps(fn)
    def wrapper(*args, **kwargs):
        if not session.get("customer_id"):
            flash("请先登录", "warn")
            return redirect(url_for("login", next=request.path))
        return fn(*args, **kwargs)

    return wrapper


def cart_count_for(customer_id):
    if not customer_id:
        return 0
    try:
        row = query_one(
            "SELECT IFNULL(SUM(quantity), 0) AS cnt FROM cart_item WHERE customer_id=%s",
            (customer_id,),
        )
    except Exception:  # 兼容还没跑 11_cart.sql 的旧库
        return 0
    return int(row["cnt"]) if row else 0


@app.context_processor
def inject_globals():
    customer = None
    if session.get("customer_id"):
        customer = {
            "customer_id": session.get("customer_id"),
            "name": session.get("customer_name", ""),
        }
    return {
        "cart_count": cart_count_for(session.get("customer_id")),
        "current_customer": customer,
        "status_class": STATUS_CLASS,
    }


@app.template_filter("money")
def money(value):
    return f"{float(value or 0):,.2f}"


@app.template_filter("dt")
def dt(value):
    return value.strftime("%Y-%m-%d %H:%M") if value else ""


# ---------------------------------------------------------------- 首页
@app.route("/")
def index():
    books = query_all("SELECT * FROM v_book_info ORDER BY stock DESC, book_no LIMIT 8")
    low = query_all("SELECT * FROM v_low_stock ORDER BY need_qty DESC LIMIT 5")
    return render_template("index.html", books=books, low=low)


# ---------------------------------------------------------------- 书目查询
FIELDS = {
    "title": ("书名", "v.title LIKE %s"),
    "author": ("作者", None),
    "pub": ("出版社", "v.pub_name LIKE %s"),
    "keyword": ("关键字", None),
    "isbn": ("书号", "v.book_no LIKE %s"),
}


@app.route("/books")
def books():
    field = request.args.get("field", "title")
    if field not in FIELDS:
        field = "title"
    q = request.args.get("q", "").strip()

    sql = "SELECT v.* FROM v_book_info v WHERE 1=1"
    args = []
    if q:
        like = f"%{q}%"
        if field == "author":
            sql += (
                " AND EXISTS (SELECT 1 FROM book_author ba JOIN author a ON a.author_id=ba.author_id"
                " WHERE ba.book_no=v.book_no AND a.author_name LIKE %s)"
            )
            args.append(like)
        elif field == "keyword":
            sql += (
                " AND EXISTS (SELECT 1 FROM book_keyword bk JOIN keyword k ON k.keyword_id=bk.keyword_id"
                " WHERE bk.book_no=v.book_no AND k.keyword_name LIKE %s)"
            )
            args.append(like)
        else:
            sql += " AND " + FIELDS[field][1]
            args.append(like)
    sql += " ORDER BY v.book_no LIMIT 60"
    rows = query_all(sql, tuple(args))
    return render_template("books.html", books=rows, q=q, field=field, fields=FIELDS)


@app.route("/book/<book_no>")
def detail(book_no):
    book = query_one("SELECT * FROM v_book_info WHERE book_no=%s", (book_no,))
    if not book:
        flash("图书不存在", "warn")
        return redirect(url_for("books"))
    keywords = query_all(
        "SELECT k.keyword_name FROM book_keyword bk JOIN keyword k ON k.keyword_id=bk.keyword_id"
        " WHERE bk.book_no=%s ORDER BY bk.keyword_order",
        (book_no,),
    )
    suppliers = query_all(
        "SELECT s.supplier_name, s.contact, s.phone FROM book_supplier bs"
        " JOIN supplier s ON s.supplier_id=bs.supplier_id WHERE bs.book_no=%s",
        (book_no,),
    )
    extra = query_one(
        "SELECT publish_date, catalog, location_code FROM book WHERE book_no=%s", (book_no,)
    )
    return render_template(
        "detail.html", book=book, keywords=keywords, suppliers=suppliers, extra=extra
    )


# ---------------------------------------------------------------- 购物车
@app.route("/cart")
@login_required
def cart():
    rows = query_all(
        "SELECT c.book_no, c.quantity, v.title, v.price, v.stock "
        "  FROM cart_item c JOIN v_book_info v ON v.book_no = c.book_no "
        " WHERE c.customer_id = %s ORDER BY c.added_at, c.book_no",
        (session["customer_id"],),
    )
    items, total = [], 0.0
    for row in rows:
        qty = int(row["quantity"])
        subtotal = float(row["price"]) * qty
        total += subtotal
        item = dict(row)
        item["qty"] = qty
        item["subtotal"] = subtotal
        items.append(item)
    customer = query_one(
        "SELECT address FROM customer WHERE customer_id=%s", (session["customer_id"],)
    )
    return render_template("cart.html", items=items, total=total, customer=customer)


@app.route("/cart/add", methods=["POST"])
def cart_add():
    book_no = request.form.get("book_no", "")
    if not session.get("customer_id"):
        flash("请先登录", "warn")
        return redirect(url_for("login", next=url_for("detail", book_no=book_no)))

    try:
        qty = max(1, min(int(request.form.get("qty", 1)), 99))
    except ValueError:
        qty = 1
    if not query_one("SELECT 1 FROM book WHERE book_no=%s", (book_no,)):
        flash("图书不存在", "warn")
        return redirect(url_for("books"))

    execute(
        "INSERT INTO cart_item(customer_id, book_no, quantity) VALUES (%s, %s, %s) "
        "ON DUPLICATE KEY UPDATE quantity = LEAST(quantity + %s, 99)",
        (session["customer_id"], book_no, qty, qty),
    )
    flash("已加入购物车", "ok")
    return redirect(url_for("cart"))


@app.route("/cart/update", methods=["POST"])
@login_required
def cart_update():
    customer_id = session["customer_id"]
    rows = query_all(
        "SELECT book_no FROM cart_item WHERE customer_id=%s", (customer_id,)
    )
    for row in rows:
        book_no = row["book_no"]
        try:
            qty = int(request.form.get(f"qty_{book_no}", 1))
        except ValueError:
            continue
        if qty <= 0:
            execute(
                "DELETE FROM cart_item WHERE customer_id=%s AND book_no=%s",
                (customer_id, book_no),
            )
        else:
            execute(
                "UPDATE cart_item SET quantity=%s WHERE customer_id=%s AND book_no=%s",
                (min(qty, 99), customer_id, book_no),
            )
    return redirect(url_for("cart"))


@app.route("/cart/remove/<book_no>")
@login_required
def cart_remove(book_no):
    execute(
        "DELETE FROM cart_item WHERE customer_id=%s AND book_no=%s",
        (session["customer_id"], book_no),
    )
    return redirect(url_for("cart"))


# ---------------------------------------------------------------- 下单
@app.route("/checkout", methods=["POST"])
@login_required
def checkout():
    customer_id = session["customer_id"]
    rows = query_all(
        "SELECT book_no, quantity FROM cart_item WHERE customer_id=%s ORDER BY added_at, book_no",
        (customer_id,),
    )
    if not rows:
        flash("购物车是空的", "warn")
        return redirect(url_for("cart"))
    address = request.form.get("address", "").strip()
    if not address:
        flash("请填写收货地址", "warn")
        return redirect(url_for("cart"))
    try:
        order_no = create_order(
            customer_id, address, [(r["book_no"], r["quantity"]) for r in rows]
        )
    except Exception as exc:  # noqa: BLE001
        app.logger.exception("create order failed")
        flash(f"下单失败：{exc}", "warn")
        return redirect(url_for("cart"))

    try:
        call_proc_msg("CALL p_pay_order(%s, @msg)", (order_no,))
    except Exception as exc:  # noqa: BLE001
        # 支付失败：撤掉刚创建的订单，购物车保留
        execute("DELETE FROM order_item WHERE order_no=%s", (order_no,))
        execute("DELETE FROM orders WHERE order_no=%s", (order_no,))
        app.logger.exception("pay order failed")
        flash(f"支付失败：{exc}", "warn")
        return redirect(url_for("cart"))

    execute("DELETE FROM cart_item WHERE customer_id=%s", (customer_id,))
    flash(f"下单并付款成功，订单号 {order_no}", "ok")
    return redirect(url_for("order_detail", order_no=order_no))


# ---------------------------------------------------------------- 客户
@app.route("/login", methods=["GET", "POST"])
def login():
    if request.method == "POST":
        cid = request.form.get("customer_id", "").strip()
        pwd = request.form.get("password", "")
        row = query_one(
            "SELECT customer_id, name, password FROM customer WHERE customer_id=%s", (cid,)
        )
        if row and row["password"] == sha256(pwd):
            session["customer_id"] = row["customer_id"]
            session["customer_name"] = row["name"]
            session.pop("cart", None)
            flash(f"欢迎回来，{row['name']}", "ok")
            nxt = request.form.get("next") or request.args.get("next") or url_for("index")
            if not nxt.startswith("/"):
                nxt = url_for("index")
            return redirect(nxt)
        flash("账号或密码错误", "warn")
    return render_template("login.html")


@app.route("/register", methods=["GET", "POST"])
def register():
    if request.method == "POST":
        cid = request.form.get("customer_id", "").strip()
        name = request.form.get("name", "").strip()
        pwd = request.form.get("password", "")
        pwd2 = request.form.get("password2", "")
        address = request.form.get("address", "").strip()
        phone = request.form.get("phone", "").strip()
        email = request.form.get("email", "").strip()

        if not (3 <= len(cid) <= 20) or not cid.isalnum():
            flash("网上 ID 需为 3-20 位字母或数字", "warn")
        elif not name:
            flash("请填写姓名", "warn")
        elif len(pwd) < 6:
            flash("密码至少 6 位", "warn")
        elif pwd != pwd2:
            flash("两次密码不一致", "warn")
        elif query_one("SELECT 1 FROM customer WHERE customer_id=%s", (cid,)):
            flash("该网上 ID 已存在", "warn")
        else:
            execute(
                "INSERT INTO customer(customer_id,password,name,address,phone,email,balance,credit_level)"
                " VALUES (%s,%s,%s,%s,%s,%s,0,1)",
                (cid, sha256(pwd), name, address, phone, email),
            )
            flash("注册成功，请登录", "ok")
            return redirect(url_for("login"))
    return render_template("register.html")


@app.route("/logout")
def logout():
    session.clear()
    flash("已退出登录", "ok")
    return redirect(url_for("index"))


# ---------------------------------------------------------------- 个人资料
@app.route("/profile", methods=["GET", "POST"])
@login_required
def profile():
    customer_id = session["customer_id"]
    customer = query_one("SELECT * FROM customer WHERE customer_id=%s", (customer_id,))

    if request.method == "POST":
        name = request.form.get("name", "").strip()
        address = request.form.get("address", "").strip()
        phone = request.form.get("phone", "").strip()
        email = request.form.get("email", "").strip()
        old_password = request.form.get("old_password", "")
        new_password = request.form.get("new_password", "")
        confirm_password = request.form.get("confirm_password", "")

        if not name:
            flash("姓名不能为空", "warn")
        elif new_password and len(new_password) < 6:
            flash("新密码至少 6 位", "warn")
        elif new_password and new_password != confirm_password:
            flash("两次新密码不一致", "warn")
        elif new_password and customer["password"] != sha256(old_password):
            flash("当前密码错误", "warn")
        else:
            if new_password:
                execute(
                    "UPDATE customer SET name=%s,address=%s,phone=%s,email=%s,password=%s"
                    " WHERE customer_id=%s",
                    (name, address, phone, email, sha256(new_password), customer_id),
                )
            else:
                execute(
                    "UPDATE customer SET name=%s,address=%s,phone=%s,email=%s WHERE customer_id=%s",
                    (name, address, phone, email, customer_id),
                )
            session["customer_name"] = name
            flash("个人资料已更新", "ok")
            return redirect(url_for("profile"))

    return render_template("profile.html", customer=customer)


# ---------------------------------------------------------------- 充值
@app.route("/recharge", methods=["GET", "POST"])
@login_required
def recharge():
    customer = query_one(
        "SELECT balance FROM customer WHERE customer_id=%s", (session["customer_id"],)
    )
    if request.method == "POST":
        try:
            amount = float(request.form.get("amount", "0"))
        except ValueError:
            amount = 0.0
        if amount <= 0:
            flash("充值金额必须大于 0", "warn")
        elif amount > 100000:
            flash("单次充值不能超过 100000 元", "warn")
        else:
            try:
                msg = call_proc_msg(
                    "CALL p_add_balance(%s, %s, %s, @msg)",
                    (session["customer_id"], amount, "在线充值"),
                )
            except Exception as exc:  # noqa: BLE001
                app.logger.exception("recharge failed")
                flash(f"充值失败：{exc}", "warn")
            else:
                flash(msg or "充值成功", "ok")
                return redirect(url_for("profile"))
    return render_template("recharge.html", customer=customer)


# ---------------------------------------------------------------- 订单
@app.route("/orders")
@login_required
def orders():
    rows = query_all(
        "SELECT o.order_no, o.order_date, o.status, o.total_amount,"
        " (SELECT COUNT(*) FROM order_item oi WHERE oi.order_no=o.order_no) AS item_count"
        " FROM orders o WHERE o.customer_id=%s ORDER BY o.order_date DESC",
        (session["customer_id"],),
    )
    return render_template("orders.html", orders=rows)


@app.route("/order/<order_no>")
@login_required
def order_detail(order_no):
    order = query_one(
        "SELECT o.*, c.name AS customer_name FROM orders o JOIN customer c ON c.customer_id=o.customer_id"
        " WHERE o.order_no=%s",
        (order_no,),
    )
    if not order or order["customer_id"] != session["customer_id"]:
        flash("订单不存在", "warn")
        return redirect(url_for("orders"))
    items = query_all(
        "SELECT oi.*, b.title FROM order_item oi JOIN book b ON b.book_no=oi.book_no"
        " WHERE oi.order_no=%s",
        (order_no,),
    )
    shipments = query_all(
        "SELECT * FROM shipment WHERE order_no=%s ORDER BY ship_date", (order_no,)
    )
    for ship in shipments:
        ship["items"] = query_all(
            "SELECT si.quantity, b.title FROM shipment_item si JOIN book b ON b.book_no=si.book_no"
            " WHERE si.ship_no=%s",
            (ship["ship_no"],),
        )
    return render_template("order_detail.html", order=order, items=items, shipments=shipments)


@app.route("/order/<order_no>/cancel", methods=["POST"])
@login_required
def cancel_order(order_no):
    order = query_one(
        "SELECT customer_id, status, paid_amount FROM orders WHERE order_no=%s", (order_no,)
    )
    if not order or order["customer_id"] != session["customer_id"]:
        flash("订单不存在", "warn")
        return redirect(url_for("orders"))
    if order["status"] not in ("待付款", "已付款"):
        flash("订单当前状态不能取消", "warn")
        return redirect(url_for("order_detail", order_no=order_no))

    try:
        msg = call_proc_msg("CALL p_cancel_order(%s, @msg)", (order_no,))
    except Exception as exc:  # noqa: BLE001
        app.logger.exception("cancel order failed")
        flash(f"取消失败：{exc}", "warn")
    else:
        refund = float(order["paid_amount"] or 0)
        if refund > 0:
            flash(f"{msg or '订单已取消'}，退款 ¥{refund:.2f} 已退回余额", "ok")
        else:
            flash(msg or "订单已取消", "ok")
    return redirect(url_for("order_detail", order_no=order_no))


# ---------------------------------------------------------------- 缺书登记
@app.route("/shortage", methods=["GET", "POST"])
def shortage():
    if request.method == "POST":
        book_no = request.form.get("book_no", "").strip() or None
        title = request.form.get("book_title", "").strip()
        pub = request.form.get("pub_name", "").strip()
        try:
            qty = int(request.form.get("quantity", 1))
        except ValueError:
            qty = 0
        supplier_id = request.form.get("supplier_id") or None

        if qty <= 0:
            flash("数量必须大于 0", "warn")
        elif not book_no and not title:
            flash("请填写书号或书名", "warn")
        elif book_no and query_one(
            "SELECT 1 FROM shortage WHERE book_no=%s AND status<>'已解决'", (book_no,)
        ):
            flash("这本书已有待处理的缺书记录，无需重复登记", "warn")
        else:
            execute(
                "INSERT INTO shortage(book_no, book_title, pub_name, supplier_id, quantity, source, customer_id)"
                " VALUES (%s,%s,%s,%s,%s,'顾客请求',%s)",
                (book_no, title or None, pub or None, supplier_id, qty, session.get("customer_id")),
            )
            flash("缺书登记成功，我们会尽快答复", "ok")
            return redirect(url_for("shortage"))

    rows = query_all(
        "SELECT s.shortage_id, s.book_no, s.book_title, s.quantity, s.reg_date, s.source, s.status,"
        " sup.supplier_name FROM shortage s LEFT JOIN supplier sup ON sup.supplier_id=s.supplier_id"
        " ORDER BY s.reg_date DESC, s.shortage_id DESC LIMIT 20"
    )
    suppliers = query_all("SELECT supplier_id, supplier_name FROM supplier ORDER BY supplier_id")
    if request.method == "POST":
        prefill = {
            "book_no": request.form.get("book_no", ""),
            "title": request.form.get("book_title", ""),
            "pub_name": request.form.get("pub_name", ""),
        }
    else:
        prefill = {
            "book_no": request.args.get("book_no", "").strip(),
            "title": request.args.get("title", "").strip(),
            "pub_name": request.args.get("pub_name", "").strip(),
        }
    return render_template("shortage.html", rows=rows, suppliers=suppliers, prefill=prefill)


if __name__ == "__main__":
    app.run(host="127.0.0.1", port=5077, debug=True)
