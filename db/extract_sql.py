import re
from docx import Document

SRC = r"D:\alldownload\基本要求.docx"
OUT = r"D:\dsh\bookshop\db"

doc = Document(SRC)
paras = [p.text for p in doc.paragraphs]

blocks = {}
cur = None
for t in paras:
    s = t.strip()
    m = re.match(r"^代码\s*(\d+)", s)
    if m:
        cur = int(m.group(1))
        blocks[cur] = []
        continue
    if cur is not None:
        if re.match(r"^（[一二三四五六七八九十]）", s):
            cur = None
            continue
        if s.startswith("代码"):
            continue
        blocks[cur].append(t)

for k in sorted(blocks):
    while blocks[k] and not blocks[k][0].strip():
        blocks[k].pop(0)
    while blocks[k] and not blocks[k][-1].strip():
        blocks[k].pop()

def save(name, nums):
    lines = []
    for n in nums:
        lines.extend(blocks[n])
        lines.append("")
    text = "\n".join(lines).rstrip() + "\n"
    with open(f"{OUT}\\{name}", "w", encoding="utf-8") as f:
        f.write(text)
    print(name, len(text), "chars")

save("01_schema.sql", [1, 2, 3, 4])
save("02_views.sql", [5, 6])
save("03_procedures.sql", [7])
save("04_triggers.sql", [8])
