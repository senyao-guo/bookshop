"""快速冒烟测试：不启动服务器，直接走 Flask test_client。"""
import app as application

app = application.app
app.config.update(TESTING=True)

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
    "/cart",
]
for path in pages:
    r = client.get(path)
    print(f"{r.status_code}  {path}  ({len(r.data)} bytes)")
    assert r.status_code == 200, path

r = client.post("/login", data={"customer_id": "zhangwei", "password": "123456"}, follow_redirects=True)
print(f"{r.status_code}  POST /login -> {len(r.data)} bytes")
assert "张伟" in r.get_data(as_text=True)

for path in ["/orders", "/cart"]:
    r = client.get(path)
    print(f"{r.status_code}  {path}  ({len(r.data)} bytes)")
    assert r.status_code == 200

r = client.get("/order/O202612080002")
print(f"{r.status_code}  /order/O202612080002")
assert r.status_code == 200

# 加购物车 + 下单（会写库，最后自动清理）
client.post("/cart/add", data={"book_no": "9787111111111", "qty": 1})
r = client.get("/cart")
assert "数据库系统概论" in r.get_data(as_text=True)
print("cart add OK")

r = client.post(
    "/checkout",
    data={"address": "北京市海淀区测试地址"},
    follow_redirects=True,
)
text = r.get_data(as_text=True)
print(f"{r.status_code}  POST /checkout")
assert "下单成功" in text, text[:500]
import re
order_no = re.search(r"订单号 (O\d+)", text).group(1)
print("created order:", order_no)

# 清理测试订单
from db import connect
conn = connect()
try:
    with conn.cursor() as cur:
        cur.execute("DELETE FROM order_item WHERE order_no=%s", (order_no,))
        cur.execute("DELETE FROM orders WHERE order_no=%s", (order_no,))
    conn.commit()
finally:
    conn.close()
print("cleaned up", order_no)
print("ALL OK")
