# -*- coding: utf-8 -*-
"""纯 Python 参考实现：忠实复刻 ssq_pick.py（numpy 版）的计算，用来核对网页 JS 的结果。"""
import csv
import json
import re

import os
HERE = os.path.dirname(os.path.abspath(__file__))
# CSV 默认路径沿用原来的，换机器时用环境变量 SSQ_CSV 指定
SRC = os.environ.get("SSQ_CSV", r"C:\Users\cui\Downloads\双色球历史开奖记录.csv")

W_RED_D = [0.3218402127149693, -0.17259459846878225, -0.8168465914177818, -2.650201126733598,
           -1.9406420791170398, 0.7813309987600768, 0.03377056713492157, -2.377343422708647]
W_BLUE_E = [-1.219049491938136, 0.4162497972115523, -0.3307523595147146, 0.12196953126864707,
            0.9989302544799303, -1.2431075960977869, -0.009658863691412273, -0.9349996840192714]
WINDOWS = (5, 10, 20, 50, 100, 500)


def build_features(X, i, k):
    cum = [[0] * k for _ in range(i + 1)]
    for t in range(i):
        row, prev = cum[t + 1], cum[t]
        for j in range(k):
            row[j] = prev[j] + X[t][j]

    feats = []
    for w in WINDOWS:
        a = max(0, i - w)
        feats.append([(cum[i][j] - cum[a][j]) / min(w, i) for j in range(k)])

    om = []
    for j in range(k):
        last = -1
        for t in range(i):
            if X[t][j]:
                last = t
        om.append(i - 1 - last if last >= 0 else i)
    feats.append([float(v) for v in om])
    feats.append([float(v) for v in X[i - 1]])
    return feats


def score(feats, w, k):
    return [sum(feats[f][j] * w[f] for f in range(len(w))) for j in range(k)]


def main():
    rows = []
    with open(SRC, encoding="utf-8-sig", newline="") as f:
        for r in csv.DictReader(f):
            rows.append((r["期号"].strip(),
                         [int(r[f"红球{i}"]) for i in range(1, 7)],
                         int(r["蓝球"])))
    rows.sort(key=lambda x: x[0])
    n = len(rows)

    XR = [[0] * 33 for _ in range(n)]
    XB = [[0] * 16 for _ in range(n)]
    for t, (_, reds, blue) in enumerate(rows):
        for v in reds:
            XR[t][v - 1] = 1
        XB[t][blue - 1] = 1

    sr = score(build_features(XR, n, 33), W_RED_D, 33)
    # np.argsort(-score, kind="stable")[:6]
    order = sorted(range(33), key=lambda j: (-sr[j], j))
    reds = sorted(j + 1 for j in order[:6])

    sb = score(build_features(XB, n, 16), W_BLUE_E, 16)
    blue = max(range(16), key=lambda j: (sb[j], -j)) + 1

    print("期数:", n, "截止:", rows[-1][0], "-> 预测:", int(rows[-1][0]) + 1)
    print("红球:", " ".join(f"{x:02d}" for x in reds), " 蓝球:", f"{blue:02d}")
    print("红球Top12:", [(j + 1, round(sr[j], 4)) for j in order[:12]])
    print("蓝球排序:", [(j + 1, round(sb[j], 4)) for j in sorted(range(16), key=lambda j: -sb[j])])

    # 导出期望结果，供 node 测试对比
    exp = {"n": n, "issue": rows[-1][0], "reds": reds, "blue": blue,
           "red_scores": [sr[j] for j in range(33)], "blue_scores": [sb[j] for j in range(16)]}
    with open(os.path.join(HERE, "expected.json"), "w", encoding="utf-8") as f:
        json.dump(exp, f, ensure_ascii=False)
    print("expected.json 已写出")


if __name__ == "__main__":
    main()