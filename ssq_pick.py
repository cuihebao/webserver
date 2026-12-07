# -*- coding: utf-8 -*-
"""
双色球"下一期"号码生成器：红球用算法 D，蓝球用算法 E，每次运行输出 1 组（6 红 + 1 蓝）。

说明：D 和 E 是从 30 万组随机权重里"事后挑出来"的，历史回测显示其命中率与随机选号
无异（红球平均命中约 1.09 个，蓝球命中率约 6.25%）。结果仅供娱乐，不构成任何中奖保证。

用法：
    python ssq_pick.py 双色球历史开奖记录.csv
    python ssq_pick.py 双色球历史开奖记录.csv --back 1     # 回测：假装最新 1 期还没开，看预测什么
CSV 需要有列：期号、红球1~红球6、蓝球（和你上传的文件格式一致）。
"""
import sys
import argparse
import numpy as np
import pandas as pd

# ---- 权重（特征顺序）：[频率5, 频率10, 频率20, 频率50, 频率100, 频率500, 遗漏期数, 上期是否开出] ----
W_RED_D = [0.3218402127149693, -0.17259459846878225, -0.8168465914177818, -2.650201126733598,
           -1.9406420791170398, 0.7813309987600768, 0.03377056713492157, -2.377343422708647]
W_BLUE_E = [-1.219049491938136, 0.4162497972115523, -0.3307523595147146, 0.12196953126864707,
            0.9989302544799303, -1.2431075960977869, -0.009658863691412273, -0.9349996840192714]
WINDOWS = (5, 10, 20, 50, 100, 500)


def build_features(X, i):
    """X: (期数, 号码数) 的 0/1 开奖矩阵。返回预测第 i 期所需的 (号码数, 8) 特征，只用第 i 期之前的数据。"""
    k = X.shape[1]
    cum = np.vstack([np.zeros((1, k)), np.cumsum(X[:i], axis=0)])
    feats = []
    for w in WINDOWS:
        a = max(0, i - w)
        feats.append((cum[i] - cum[a]) / min(w, i))
    om = np.zeros(k)
    for j in range(k):
        idx = np.where(X[:i, j])[0]
        om[j] = i - 1 - idx[-1] if len(idx) else i
    feats.append(om)
    feats.append(X[i - 1].astype(float))
    return np.stack(feats, axis=1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("csv", nargs="?", default="双色球历史开奖记录.csv")
    ap.add_argument("--back", type=int, default=0, help="回测：去掉最近 N 期再预测（默认 0 = 预测下一期）")
    args = ap.parse_args()

    df = pd.read_csv(args.csv, encoding="utf-8-sig")
    if args.back:
        df = df.iloc[:-args.back].reset_index(drop=True)
    R = df[["红球1", "红球2", "红球3", "红球4", "红球5", "红球6"]].values
    B = df["蓝球"].values
    n = len(df)

    XR = np.zeros((n, 33), dtype=np.int8)
    XB = np.zeros((n, 16), dtype=np.int8)
    for t in range(n):
        XR[t, R[t] - 1] = 1
        XB[t, B[t] - 1] = 1

    red = sorted((np.argsort(-(build_features(XR, n) @ np.array(W_RED_D)), kind="stable")[:6] + 1).tolist())
    blue = int(np.argmax(build_features(XB, n) @ np.array(W_BLUE_E)) + 1)

    nxt = int(df["期号"].iloc[-1]) + 1
    print(f"数据截止第 {df['期号'].iloc[-1]} 期，预测第 {nxt} 期：")
    print("红球: " + " ".join(f"{x:02d}" for x in red) + f"  蓝球: {blue:02d}")
    print("（仅供娱乐，历史回测与随机选号无异）")


if __name__ == "__main__":
    main()
