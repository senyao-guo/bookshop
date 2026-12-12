"""生成《数据库 v2 修改报告》docx。"""
from docx import Document
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

OUT = r"D:\dsh\bookshop\docs\db-fix-report.docx"
GREEN = RGBColor(0x1F, 0x4D, 0x3A)
CLAY = RGBColor(0xB4, 0x55, 0x2F)
GRAY = RGBColor(0x66, 0x60, 0x57)


def set_font(style, size=10.5, bold=False, color=None, name="Microsoft YaHei"):
    style.font.name = name
    style.font.size = Pt(size)
    style.font.bold = bold
    if color is not None:
        style.font.color.rgb = color
    style.element.rPr.rFonts.set(qn("w:eastAsia"), name)


def shade(cell, hex_color):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), hex_color)
    tcPr.append(shd)


def add_table(doc, headers, rows, widths=None, font_size=9.5):
    table = doc.add_table(rows=1, cols=len(headers))
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    trPr = table.rows[0]._tr.get_or_add_trPr()
    tblHeader = OxmlElement("w:tblHeader")
    tblHeader.set(qn("w:val"), "true")
    trPr.append(tblHeader)
    hdr = table.rows[0].cells
    for i, text in enumerate(headers):
        hdr[i].text = ""
        p = hdr[i].paragraphs[0]
        run = p.add_run(text)
        run.font.bold = True
        run.font.size = Pt(font_size)
        run.font.name = "Microsoft YaHei"
        run._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")
        shade(hdr[i], "E8EFE9")
    for row in rows:
        new_row = table.add_row()
        trPr = new_row._tr.get_or_add_trPr()
        cantSplit = OxmlElement("w:cantSplit")
        trPr.append(cantSplit)
        cells = new_row.cells
        for i, text in enumerate(row):
            cells[i].text = ""
            p = cells[i].paragraphs[0]
            run = p.add_run(str(text))
            run.font.size = Pt(font_size)
            run.font.name = "Microsoft YaHei"
            run._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")
    if widths:
        for row in table.rows:
            for i, w in enumerate(widths):
                row.cells[i].width = Cm(w)
    doc.add_paragraph()
    return table


def para(doc, text="", size=10.5, bold=False, color=None, space_after=6):
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(space_after)
    p.paragraph_format.line_spacing = 1.35
    run = p.add_run(text)
    run.font.size = Pt(size)
    run.font.bold = bold
    run.font.name = "Microsoft YaHei"
    run._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")
    if color is not None:
        run.font.color.rgb = color
    return p


def bullet(doc, text):
    p = doc.add_paragraph(style="List Bullet")
    p.paragraph_format.space_after = Pt(3)
    p.paragraph_format.line_spacing = 1.3
    run = p.add_run(text)
    run.font.size = Pt(10.5)
    run.font.name = "Microsoft YaHei"
    run._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")


doc = Document()
section = doc.sections[0]
section.top_margin = Cm(2.2)
section.bottom_margin = Cm(2.2)
section.left_margin = Cm(2.4)
section.right_margin = Cm(2.4)

set_font(doc.styles["Normal"], 10.5)
for name, size in (("Heading 1", 16), ("Heading 2", 13), ("Title", 24)):
    set_font(doc.styles[name], size, True, GREEN)

# ---------------- 封面 ----------------
t = doc.add_paragraph()
t.alignment = WD_ALIGN_PARAGRAPH.LEFT
run = t.add_run("网上书店管理系统")
run.font.size = Pt(26)
run.font.bold = True
run.font.color.rgb = GREEN
run.font.name = "Microsoft YaHei"
run._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")

sub = doc.add_paragraph()
run = sub.add_run("数据库 v2 修改报告")
run.font.size = Pt(18)
run.font.bold = True
run.font.color.rgb = CLAY
run.font.name = "Microsoft YaHei"
run._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")

meta = doc.add_paragraph()
run = meta.add_run("《数据库系统原理》课程设计 · 实验 15 / 17\n2026-12-08 · 郭森垚")
run.font.size = Pt(10.5)
run.font.color.rgb = GRAY
run.font.name = "Microsoft YaHei"
run._element.rPr.rFonts.set(qn("w:eastAsia"), "Microsoft YaHei")

doc.add_paragraph()
para(doc, "修改对象：A 提供的数据库 v1（18 张表、5 个视图、5 个存储过程、6 个触发器）。", size=10.5)
para(doc, "修改目标：修复审计发现的 4 个 P0、9 个 P1 问题；保持原有表结构、接口签名和前端兼容。", size=10.5)
para(doc, "修改结果：23 张表、8 个视图、21 个存储过程、13 个触发器；回归用例全部通过。", size=10.5, bold=True, color=GREEN)

doc.add_page_break()

# ---------------- 1 总览 ----------------
doc.add_heading("一、修改原则与总览", level=1)
para(doc, "原有 18 张表的字段、主键、外键、CHECK 约束一律不改名、不删除；所有改动遵循以下原则：")
bullet(doc, "只新增，不破坏：新增 5 张表、1 个生成列；原表其他列保持不变。")
bullet(doc, "接口尽量不变：p_ship_order、p_generate_purchase 的参数数量与顺序保持原样，Qt 现有调用方式不受影响。")
bullet(doc, "业务规则下沉：状态校验、库存预检、事务回滚、余额流水、累计消费全部放进数据库。")
bullet(doc, "可回归：每个修复点都有对应的验证脚本与输出，见 db/tests/verify_v2.sql。")

add_table(
    doc,
    ["类别", "v1", "v2", "说明"],
    [
        ["基础表", "18", "23", "新增 staff、balance_log、purchase_shortage、cart_item、stock_log"],
        ["表结构", "—", "shortage +1 生成列", "active_book_no + 唯一索引，硬约束缺书不重复"],
        ["视图", "5", "8", "新增可售书目、发货明细、采购明细；书目视图补关键字"],
        ["存储过程", "5", "21", "新增到货、余额调整、取消订单、下单支付、分次发货；重写发货与采购；A 补 11 个增删改过程"],
        ["触发器", "6", "13", "库存下限缺书、3 个金额同步、库存流水、作者/关键字 UPDATE 防绕过"],
        ["种子数据", "无信用等级", "5 级 + 3 员工", "注册不再外键失败"],
    ],
    widths=[2.6, 3.2, 4.4, 6.4],
)

# ---------------- 2 表结构 ----------------
doc.add_heading("二、表结构变更", level=1)
add_table(
    doc,
    ["对象", "变更", "用途"],
    [
        ["staff", "新增表", "员工账号、角色（管理员/库管/客服），替代硬编码登录"],
        ["balance_log", "新增表", "客户余额变动流水：充值、订单支付、发货扣款、退款、调整"],
        ["purchase_shortage", "新增表", "采购单与缺书记录的关联，到货时定位并删除"],
        ["cart_item", "新增表", "购物车，按客户 + 书号唯一，跨登录保留"],
        ["stock_log", "新增表", "库存流水，book.stock 任何变化自动留痕"],
        ["shortage.active_book_no", "新增生成列 + 唯一索引", "未解决时等于书号、已解决为 NULL；同一书号只能有一条未解决记录"],
        ["其余 17 张表", "不变", "字段、主键、外键、CHECK 均未改动"],
    ],
    widths=[4.2, 4.6, 7.8],
)
para(doc, "说明：生成列由数据库自动维护，应用插入缺书记录时不需要也不应该给它赋值。", size=9.5, color=GRAY)

# ---------------- 3 存储过程 ----------------
doc.add_heading("三、存储过程变更", level=1)
add_table(
    doc,
    ["过程", "变更", "关键改动"],
    [
        ["p_ship_order", "重写", "订单状态白名单、明细非空、防重复发货、发货前全量库存预检、异常回滚、total_buy 累加、余额流水、微秒级单号"],
        ["p_generate_purchase", "重写", "无可采缺书直接报错、支持未指定供应商的缺书、写入关联表、微秒级单号、事务回滚"],
        ["p_receive_purchase", "新增", "校验采购单状态、逐项加库存、按关联（或书号）解决缺书、采购单置已到货"],
        ["p_add_balance", "新增", "书店端调整客户余额并写流水"],
        ["p_cancel_order", "新增", "仅允许取消待付款/已付款订单"],
        ["p_check_min_stock", "增强", "已存在的缺书同步更新数量，不再只跳过"],
        ["p_stock_in", "保留", "通用入库；v2.7 起同时删除该书全部缺书记录"],
        ["p_adjust_credit", "保留", "依赖 total_buy；发货过程已开始维护该字段"],
    ],
    widths=[3.8, 2.2, 10.6],
)
para(doc, "另有 A 提供的 11 个增删改过程（09/10），以及 v2.5 的 p_pay_order、v2.6 的 p_ship_partial，过程总数 21。", size=9.5, color=GRAY)
para(doc, "接口兼容：p_ship_order(p_order_no, OUT p_msg)、p_generate_purchase(p_supplier_id, OUT p_po_no) 的签名未变。"
          "Qt 端仍用“CALL 过程(?, @out) + SELECT @out”两条语句调用。", size=9.5, color=GRAY)

# ---------------- 4 触发器/视图 ----------------
doc.add_heading("四、触发器与视图", level=1)
bullet(doc, "原有 6 个触发器保留：作者上限 4、关键字上限 10、订单明细计价、库存不足登记缺书、发货前校验、发货扣库存。")
bullet(doc, "v2 新增 trg_book_low_stock：库存跌破最低存书量时自动登记缺书；已有未解决记录则取较大数量，避免重复。")
bullet(doc, "金额同步补丁 3 个（A 提供，已合并进 db/04_triggers.sql）：trg_order_item_before_upd（改数量后重算小计）、trg_order_item_after_upd（重算 OLD/NEW 订单总额）、trg_order_item_after_del（删明细后重算总额）。")
para(doc, "说明：13 个触发器中，10 个在 db/04_triggers.sql，3 个（库存流水 + 作者/关键字 UPDATE 防绕过）在 db/13_db_enhance.sql，运行库与脚本一致。", size=9.5, color=GRAY)
bullet(doc, "v_book_info 增加 keywords 列；新增 v_available_book、v_shipment_detail、v_purchase_detail。")
bullet(doc, "新增列均追加在视图末尾，原有列顺序不变，Web 与 Qt 的现有查询保持兼容。")

# ---------------- 5 种子 ----------------
doc.add_heading("五、种子数据", level=1)
add_table(
    doc,
    ["数据", "内容"],
    [
        ["credit_level", "一级 0.90 不能透支；二级 0.85 不能透支；三级 0.85 限额 1000（暂定）；四级 0.80 限额 3000（暂定）；五级 0.75 不限"],
        ["staff", "admin / keeper / service，密码均为 123456 的 SHA-256"],
        ["原有演示数据", "12 本书、4 个客户、2 张订单、缺书与采购单，保持原样"],
    ],
    widths=[3.6, 12.4],
)
# ---------------- 6 修复对照 ----------------
doc.add_heading("六、P0 / P1 修复对照", level=1)
add_table(
    doc,
    ["编号", "原问题", "v2 处理", "验证结果"],
    [
        ["P0-1", "重复发货，库存重复扣减", "状态白名单 + 已付校验 + 订单行锁", "第二次调用报错，余额/库存/单据均不变"],
        ["P0-2", "部分失败留下脏数据、事务悬挂", "发货前全量库存预检 + EXIT HANDLER ROLLBACK", "库存不足时余额不变、无发货单、会话事务数 0"],
        ["P0-3", "已取消/空订单可发货", "状态校验 + 明细非空校验", "两类订单均被拒绝，状态不变"],
        ["P0-4", "信用等级无种子，注册外键失败", "补 5 条信用等级", "客户可正常插入"],
        ["P1-1", "单号按秒生成，同秒冲突", "单号改为微秒级（20 位）", "同一秒连续两单发货成功，两张发货单"],
        ["P1-2", "缺少到货处理，采购状态死值", "新增 p_receive_purchase + 关联表", "库存增加、采购单已到货、缺书记录删除"],
        ["P1-3", "total_buy 不更新，调级误伤", "发货时累加 total_buy", "发货后 total_buy=44.25"],
        ["P1-4", "未指定供应商的缺书无法采购", "按 book_supplier 供货关系匹配", "112 号书（供应商 NULL）进入采购单"],
        ["P1-5", "无缺书也生成空采购单", "无可采记录时报错", "供应商 4 返回“没有可采购的缺书记录”"],
        ["P1-6", "缺书去重仅靠逻辑", "生成列 + 唯一索引", "重复插入报 1062"],
        ["P1-7", "无员工表，登录硬编码", "新增 staff + 3 个演示账号", "员工表可查，待 Qt 接入"],
        ["P1-8", "余额变动无流水", "balance_log + 发货/充值写入", "发货 3 条 + 充值 1 条 = 4 条"],
        ["P1-9", "OUT 参数 Qt 不能直接绑定", "签名不变，契约明确 CALL + SELECT 用法", "Qt DAO 可按约定调用"],
    ],
    widths=[1.6, 5.4, 5.4, 5.0],
)

# ---------------- 7 验证 ----------------
doc.add_heading("七、回归验证", level=1)
para(doc, "验证脚本：db/tests/verify_v2.sql；在全新初始化的 bookshop 库上执行，输出见 docs/audit/outputs/verify_v2.out.txt。")
add_table(
    doc,
    ["用例", "预期", "实际结果"],
    [
        ["对象数量", "23 表 / 8 视图 / 21 过程 / 13 触发器", "一致；credit_level=5，staff=3"],
        ["正常发货", "扣款、扣库存、写流水、累计消费", "余额 955.75；total_buy 44.25；库存 19；流水 1 条；状态已发货"],
        ["重复发货", "报错且无变化", "提示“订单当前状态不允许发货”；余额/库存/单据不变；事务数 0"],
        ["库存不足", "整单回滚", "余额 1000 不变；无发货单；库存不变；事务数 0"],
        ["取消订单发货", "拒绝", "提示状态不允许，状态仍为已取消"],
        ["空订单发货", "拒绝", "提示订单没有明细"],
        ["同秒两单发货", "两张不同发货单", "两单均成功，ship_cnt=2"],
        ["采购生成", "包含 113 与未指定供应商的 112", "po1 两项、关联 2 条；po2 一项"],
        ["采购到货", "加库存、状态已到货、缺书记录删除", "stock113=10、stock112=8；两书缺书记录均为 0 条"],
        ["重复到货", "拒绝", "提示采购单状态不允许到货处理"],
        ["无缺书采购", "拒绝", "提示没有可采购的缺书记录"],
        ["余额调整", "余额变化 + 流水", "余额 997.25；流水 4 条"],
        ["库存下限", "自动生成缺书", "book14 缺书 4 本，来源“库存下限”"],
        ["缺书重复插入", "唯一约束拦截", "ERROR 1062（uk_shortage_active）"],
        ["Qt 登录 / 发货（ODBC 探针）", "staff 登录成功；发货成功；重复发货报错", "LOGIN_OK / SHIP_OK 发货成功 / SHIP_FAIL 订单当前状态不允许发货"],
        ["Qt 采购 / 到货 / 余额（ODBC 探针）", "生成采购单、到货入库、余额调整均成功", "GEN_OK / RECV_OK 到货入库成功 / BAL_OK 余额调整成功"],
        ["金额同步补丁", "改数量、删明细、改订单号后金额与总额同步", "数量 2→3：小计 94.40→141.60，总额 196.80→244.00；删明细后 141.60；改订单号后旧单 0.00、新单 141.60"],
        ["增删改过程（09/10）", "图书新增、作者/关键字整体设置、盘点、供货关系、供应商增删改", "全部成功；v_book_info 作者/关键字正确；TEST0001 已清理"],
        ["购物车跨登录", "退出再登录后购物车内容保留", "cart_item 写入/读取正常；Web 冒烟验证通过"],
        ["下单即付款", "支付扣余额、已付款发货不重复扣款、取消退款", "余额 1000→925，发货后仍 925；取消后回到 925，退款流水 1 条"],
        ["分次发货 + 库存流水", "p_ship_partial 分两次发完；stock_log 记录每次扣减", "1 件时“部分发货”，2 件时“已发货”；库存 20→18→17，流水 2 条"],
        ["到货删缺书", "p_receive_purchase 到货后缺书记录删除", "缺书数 0、采购关联 0，库存正确增加"],
    ],
    widths=[3.2, 6.4, 7.4],
)

# ---------------- 8 兼容性 ----------------
doc.add_heading("八、兼容性与影响", level=1)
bullet(doc, "Qt：已合并 A 的图书/库存/缺书/采购/供应商/基础资料页，并与 B 的客户/订单/发货页共存；登录、发货、采购、到货、余额及 21 个过程均验证通过。")
bullet(doc, "Web：v_book_info 仅新增 keywords 列，select * 与按列名取值均兼容；冒烟测试通过。")
bullet(doc, "Web 的缺书登记仍是直接 INSERT；唯一约束在并发重复时会返回 1062，正常流程有前置查重。")
bullet(doc, "全量重建 01→05 会 DROP DATABASE，数据会清空；13 个触发器分别在 04 和 13 中，按顺序执行 01~14 即可。")
bullet(doc, "依赖 MySQL 8.0.16+（CHECK、生成列、微秒时间）；A 的机器版本需确认。")

# ---------------- 9 未完成 ----------------
doc.add_heading("九、未完成与后续建议", level=1)
bullet(doc, "分次发货过程 p_ship_partial 已实现并通过回归；Qt/Web 界面暂未接入，日常仍以整单发货为主。")
bullet(doc, "订单已支持下单即付款（p_pay_order），但未接真实支付网关；退款走“取消订单”自动退回余额。")
bullet(doc, "到货邮件通知、缺书询价报价未实现；库存流水已落库（stock_log）。")
bullet(doc, "p_adjust_credit 建议在 total_buy 数据稳定后再演示，避免历史数据造成降级。")
bullet(doc, "继续完善分次发货界面、支付流水查询，以及采购明细/余额流水的查询页面。")

# ---------------- 10 文件 ----------------
doc.add_page_break()
doc.add_heading("十、文件清单与执行顺序", level=1)
add_table(
    doc,
    ["文件", "作用"],
    [
        ["db/00_user.sql", "Web 受限账号 bookshop（可选，root 执行）"],
        ["db/01_schema.sql", "22 张核心表（13 再加 stock_log，共 23 张）"],
        ["db/02_views.sql", "8 个视图"],
        ["db/03_procedures.sql", "8 个核心存储过程"],
        ["db/04_triggers.sql", "10 个触发器（含 3 个金额同步补丁）"],
        ["db/05_seed.sql", "信用等级、员工、演示数据"],
        ["db/09_crud_procs.sql", "8 个图书/库存/供应商增删改过程（A）"],
        ["db/10_book_ext_procs.sql", "3 个作者/关键字/供货关系过程（A）"],
        ["db/11_cart.sql", "购物车表（跨登录保留）"],
        ["db/12_pay_order.sql", "下单支付 p_pay_order + 发货/取消退款"],
        ["db/13_db_enhance.sql", "库存流水、分次发货、防 UPDATE 绕过（3 触发器 + 1 过程 + 1 表）"],
        ["db/14_shortage_delete.sql", "到货删除缺书记录（覆盖 p_stock_in / p_receive_purchase）"],
        ["db/tests/verify_v2.sql", "回归验证（含预期报错用例）"],
        ["db/CHANGELOG.md", "版本变更记录"],
        ["docs/db-contract.md", "接口契约 v2.7"],
    ],
    widths=[5.2, 10.8],
)
para(doc, "实际部署采用增量升级：在 v1 库上新建 staff / balance_log / purchase_shortage / cart_item / stock_log 5 张表、给 shortage 加生成列、重建过程/触发器/视图、补种子；3 个金额补丁已合并进 04。01→05 全量重建只用于全新环境。", size=9.5, color=GRAY)
para(doc, "全量重建命令：01 → 02 → 03 → 04 → 05 → 09 → 10 → 11 → 12 → 13 → 14；验证：mysql --force --table bookshop < db/tests/verify_v2.sql。", size=9.5, color=GRAY)

doc.core_properties.title = "数据库 v2 修改报告"
doc.core_properties.author = "郭森垚"
doc.save(OUT)
print("saved", OUT)
