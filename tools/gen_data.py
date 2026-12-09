# -*- coding: utf-8 -*-
"""把 双色球历史开奖记录.csv 转成 C++ 内嵌的 JSON 数组（供网页前端使用）。"""
import csv
import json
import sys

import os
HERE = os.path.dirname(os.path.abspath(__file__))
# CSV 默认路径沿用原来的，换机器时用环境变量 SSQ_CSV 指定
SRC = os.environ.get("SSQ_CSV", r"C:\Users\cui\Downloads\双色球历史开奖记录.csv")
OUT = os.path.join(HERE, "..", "ssq_data.h")

rows = []
with open(SRC, encoding="utf-8-sig", newline="") as f:
    rd = csv.DictReader(f)
    for r in rd:
        issue = r["期号"].strip()
        date = (r.get("开奖日期") or "").strip()
        reds = [int(r[f"红球{i}"]) for i in range(1, 7)]
        blue = int(r["蓝球"])
        # 基本校验
        assert 1 <= blue <= 16, (issue, blue)
        assert len(set(reds)) == 6 and all(1 <= x <= 33 for x in reds), (issue, reds)
        rows.append([issue, date] + sorted(reds) + [blue])

# 按期号升序
rows.sort(key=lambda x: x[0])
print("rows:", len(rows), "first:", rows[0], "last:", rows[-1])

body = ",\n".join(json.dumps(r, ensure_ascii=False, separators=(",", ":")) for r in rows)

header = """// 自动生成，请勿手改：由 双色球历史开奖记录.csv 转换而来
// 每条记录格式: ["期号","开奖日期",红1,红2,红3,红4,红5,红6,蓝]
#pragma once
static const char *SSQ_DATA_JSON = R"SSQD([%s])SSQD";
""" % body

with open(OUT, "w", encoding="utf-8", newline="\n") as f:
    f.write(header)

print("written:", OUT)