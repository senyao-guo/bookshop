"""快速冒烟测试：不启动服务器，直接走 Flask test_client。"""
import app as application
from db import execute

app = application.app
app.config.update(TESTING=True)

execute("DELETE FROM cart_item WHERE customer_id='zhangwei'")

client = app.test_client()
pages = [
    "/",
    "/books",
    "/books?field=keyword&q=数据库",
    "/books?field=author&q=王珊",
    "/book/9787111111111",
    "/login",
    "/register",
    "/shortage",
]
for path in pages:
    r = client.get(path)
    print(f"{r.status_code}  {path}  ({len(r.data)} bytes)")
    assert r.status_code == 200, path

# 未登录：购物车不可访问，也不能加购
r = client.get("/cart")
print(f"{r.status_code}  GET /cart (guest)")
assert r.status_code == 302 and "/login" in r.headers["Location"]
r = client.post("/cart/add", data={"book_no": "9787111111111", "qty": 1})
print(f"{r.status_code}  POST /cart/add (guest)")
assert r.status_code == 302 and "/login" in r.headers["Location"]

# 详情页数量改为 number 输入，且上限是库存而不是 10
r = client.get("/book/9787111111111")
detail = r.get_data(as_text=True)
assert 'type="number"' in detail and 'name="qty"' in detail and 'max="20"' in detail

r = client.post("/login", data={"customer_id": "zhangwei", "password": "123456"}, follow_redirects=True)
print(f"{r.status_code}  POST /login -> {len(r.data)} bytes")
assert "张伟" in r.get_data(as_text=True)

for path in ["/orders", "/cart"]:
    r = client.get(path)
    print(f"{r.status_code}  {path}  ({len(r.data)} bytes)")
    assert r.status_code == 200

# 登录后购物车从空开始
assert "购物车还是空的" in client.get("/cart").get_data(as_text=True)

r = client.get("/order/O202612080002")
print(f"{r.status_code}  /order/O202612080002")
assert r.status_code == 200

# 加购物车 + 下单（会写库，最后自动清理）
client.post("/cart/add", data={"book_no": "9787111111111", "qty": 1})
r = client.get("/cart")
assert "数据库系统概论" in r.get_data(as_text=True)
print("cart add OK")

# 退出再登录，购物车应保留（购物车已落库）
client.get("/logout")
r = client.post(
    "/login", data={"customer_id": "zhangwei", "password": "123456"}, follow_redirects=True
)
assert "数据库系统概论" in client.get("/cart").get_data(as_text=True)
print("cart persists across login OK")

r = client.post(
    "/checkout",
    data={"address": "北京市海淀区测试地址"},
    follow_redirects=True,
)
text = r.get_data(as_text=True)
print(f"{r.status_code}  POST /checkout")
assert "下单并付款成功" in text, text[:500]
import re
order_no = re.search(r"订单号 (O\d+)", text).group(1)
print("created order:", order_no)

# 清理测试订单：先取消退款，再删流水/明细/订单
from db import call_proc_msg, connect
try:
    call_proc_msg("CALL p_cancel_order(%s, @msg)", (order_no,))
except Exception:  # noqa: BLE001
    pass
conn = connect()
try:
    with conn.cursor() as cur:
        cur.execute("DELETE FROM balance_log WHERE order_no=%s", (order_no,))
        cur.execute("DELETE FROM order_item WHERE order_no=%s", (order_no,))
        cur.execute("DELETE FROM orders WHERE order_no=%s", (order_no,))
    conn.commit()
finally:
    conn.close()
print("cleaned up", order_no)
print("ALL OK")
