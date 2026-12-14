#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <map>
#include <set>
#include <functional>
#include <cctype>
#include <algorithm>
#include <ctime>
#include <fstream>
#include <iterator>
#include <mutex>
#include <vector>
#include <atomic>
#include <deque>
#include <chrono>

#include <netdb.h>
#include <iconv.h>

#include <curl/curl.h>

// 内嵌的双色球历史数据（由 双色球历史开奖记录.csv 生成）
#include "ssq_data.h"

using Handler = std::function<std::string(const std::string &body, int &status)>;

// ============ 路由表 ============
static std::map<std::string, Handler> routes;

void registerRoute(const std::string &key, Handler h)
{
    routes[key] = std::move(h);
}

// ============ 双色球网页 ============
static const char *SSQ_PAGE_HTML = R"PAGE(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>双色球 · 下一期号码推荐</title>
<style>
  *{box-sizing:border-box}
  [hidden]{display:none!important}
  body{
    margin:0;padding:28px 16px 48px;
    font-family:-apple-system,BlinkMacSystemFont,"Segoe UI","PingFang SC","Hiragino Sans GB","Microsoft YaHei",sans-serif;
    color:#111827;
    background:linear-gradient(165deg,#f7f8fc 0%,#eef1f8 55%,#e9edf7 100%);
    min-height:100vh;
    -webkit-font-smoothing:antialiased;
  }
  .page{max-width:720px;margin:0 auto}
  .hero{text-align:center;margin-bottom:22px}
  .tag{
    display:inline-block;font-size:12px;letter-spacing:.12em;font-weight:600;
    color:#d7263d;background:rgba(215,38,61,.09);border:1px solid rgba(215,38,61,.18);
    padding:5px 12px;border-radius:999px;margin-bottom:14px;
  }
  h1{font-size:clamp(23px,5vw,30px);margin:0 0 10px;letter-spacing:-.01em}
  .lede{margin:0 auto;max-width:520px;font-size:14px;line-height:1.7;color:#6b7280}
  .card{
    background:#fff;border-radius:18px;padding:20px;
    box-shadow:0 10px 30px rgba(17,24,39,.07);
    border:1px solid rgba(17,24,39,.04);
    margin-bottom:16px;
  }
  .card h2{font-size:14px;margin:0 0 12px;color:#374151;font-weight:600;letter-spacing:.02em}
  .meta{display:flex;flex-wrap:wrap;gap:8px 18px;font-size:13px;color:#6b7280;align-items:center}
  .dot{width:7px;height:7px;border-radius:50%;background:#22c55e;display:inline-block;margin-right:7px;box-shadow:0 0 0 3px rgba(34,197,94,.15)}
  .dot.loading{background:#f59e0b;box-shadow:0 0 0 3px rgba(245,158,11,.15)}
  .dot.err{background:#ef4444;box-shadow:0 0 0 3px rgba(239,68,68,.15)}
  .mini{
    margin-left:auto;border:0;cursor:pointer;font-size:12px;font-weight:600;
    padding:6px 12px;border-radius:999px;background:#f3f4f6;color:#374151;
  }
  .mini:hover{background:#e8eaee}
  .mini:disabled{opacity:.5;cursor:default}
  .ok{color:#15803d}
  .bad{color:#b45309}

  .result-card{padding:26px 20px 20px;text-align:center;position:relative;overflow:hidden}
  .result-card:before{
    content:"";position:absolute;inset:-60% -20% auto;height:180px;
    background:radial-gradient(closest-side,rgba(215,38,61,.12),transparent);pointer-events:none;
  }
  .result-head{display:flex;justify-content:center;align-items:baseline;gap:10px;flex-wrap:wrap;margin-bottom:20px;position:relative}
  .issue{font-size:15px;font-weight:600;color:#111827}
  .sub{font-size:12px;color:#9ca3af}
  .balls{display:flex;justify-content:center;align-items:center;gap:10px;flex-wrap:wrap;position:relative}
  .ball{
    width:52px;height:52px;border-radius:50%;display:flex;align-items:center;justify-content:center;
    font-size:20px;font-weight:700;color:#fff;font-variant-numeric:tabular-nums;
    animation:pop .45s cubic-bezier(.2,.9,.3,1.4) backwards;
  }
  .ball.red{background:radial-gradient(circle at 32% 26%,#ff7b7b,#d7263d 62%,#a3122a);
    box-shadow:0 6px 14px rgba(215,38,61,.28),inset 0 -3px 6px rgba(0,0,0,.16),inset 0 3px 6px rgba(255,255,255,.35)}
  .ball.blue{background:radial-gradient(circle at 32% 26%,#7db4ff,#2563eb 62%,#1338a8);
    box-shadow:0 6px 14px rgba(37,99,235,.28),inset 0 -3px 6px rgba(0,0,0,.16),inset 0 3px 6px rgba(255,255,255,.35)}
  .sep{width:1px;height:34px;background:#e5e7eb;margin:0 4px}
  @keyframes pop{from{opacity:0;transform:scale(.55) translateY(6px)}to{opacity:1;transform:none}}

  .ops{display:flex;gap:10px;justify-content:center;margin-top:22px;position:relative;flex-wrap:wrap}
  .btn{
    appearance:none;border:0;cursor:pointer;font-size:13px;font-weight:600;
    padding:10px 18px;border-radius:11px;background:#111827;color:#fff;
    transition:transform .12s ease,opacity .2s ease;
  }
  .btn:hover{opacity:.88}
  .btn:active{transform:scale(.97)}
  .btn.ghost{background:#f3f4f6;color:#374151}
  .btn:disabled{opacity:.5;cursor:default}

  .rank{display:flex;flex-wrap:wrap;gap:8px}
  .chip{
    display:flex;align-items:center;gap:7px;padding:5px 11px 5px 5px;border-radius:999px;
    background:#f5f6f8;font-size:12px;color:#6b7280;font-variant-numeric:tabular-nums;
  }
  .chip .n{
    width:26px;height:26px;border-radius:50%;display:flex;align-items:center;justify-content:center;
    font-size:12px;font-weight:700;color:#fff;background:#d7263d;
  }
  .rank.blue .chip .n{background:#2563eb}
  .chip.top{background:rgba(215,38,61,.08)}
  .rank.blue .chip.top{background:rgba(37,99,235,.08)}
  .chip .sc{color:#9ca3af}

  .small{font-size:13px;line-height:1.75;color:#6b7280;margin:0 0 14px}
  .small b{color:#111827;font-weight:600}
  .row{display:flex;gap:10px;flex-wrap:wrap;align-items:center}
  .file{
    position:relative;overflow:hidden;display:inline-flex;align-items:center;
    padding:10px 18px;border-radius:11px;background:#f3f4f6;color:#374151;
    font-size:13px;font-weight:600;cursor:pointer;
  }
  .file input{position:absolute;inset:0;opacity:0;cursor:pointer;font-size:100px}
  .err{color:#dc2626;margin:10px 0 0;font-size:13px}
  .algo{margin:0 0 16px;padding-left:20px;font-size:13px;line-height:1.9;color:#4b5563}
  .algo code{background:#f3f4f6;padding:1px 5px;border-radius:5px;font-size:12px;color:#374151}
  .warn{
    margin:0;font-size:12.5px;line-height:1.8;color:#92400e;
    background:#fffbeb;border:1px solid #fde68a;border-radius:12px;padding:12px 14px;
  }
  .foot{text-align:center;font-size:12px;color:#9ca3af;margin-top:8px}
  @media (max-width:420px){
    .ball{width:44px;height:44px;font-size:17px}
    .card{padding:16px;border-radius:16px}
  }
</style>
</head>
<body>
<div class="page">
  <div class="hero">
    <div class="tag">算法 D / 算法 E</div>
    <h1>双色球 · 下一期号码</h1>
    <p class="lede">用历史开奖数据给 33 个红球和 16 个蓝球逐个打分，取分数最高的 6 红 1 蓝。</p>
  </div>

  <div class="card">
    <div class="meta" id="meta">
      <span><span class="dot loading"></span>正在拉取最新开奖…</span>
    </div>
  </div>

  <div class="card result-card">
    <div class="result-head">
      <span class="issue" id="issue">—</span>
      <span class="sub" id="sub"></span>
    </div>
    <div class="balls" id="balls"></div>
    <div class="ops">
      <button class="btn" id="copyBtn">复制号码</button>
      <button class="btn ghost" id="rankBtn">评分明细</button>
      <button class="btn ghost" onclick="location.href='/search'">网页搜索</button>
    </div>
  </div>

  <div class="card" id="rankCard" hidden>
    <h2>红球评分 · 前 12 位</h2>
    <div class="rank" id="redRank"></div>
    <h2 style="margin-top:20px">蓝球评分 · 全部 16 位</h2>
    <div class="rank blue" id="blueRank"></div>
  </div>

  <div class="card">
    <h2>数据来源</h2>
    <p class="small">
      每次打开页面，服务端都会先向中国福彩网（失败则退到 500 彩票网）拉取最新 10 期开奖结果，
      合并去重后再计算，所以号码总是基于最新的开奖数据。
      当前共 <b id="cnt">0</b> 期，数据截止第 <b id="lastIssue">—</b> 期。
      也可以上传自己的 CSV（表头需包含 <b>期号</b>、<b>红球1</b>~<b>红球6</b>、<b>蓝球</b>），
      上传后只在浏览器里计算，文件不会发到服务器。
    </p>
    <div class="row">
      <label class="file">选择 CSV 文件<input type="file" id="fileInput" accept=".csv,text/csv"></label>
      <button class="btn ghost" id="resetBtn">重载在线数据</button>
    </div>
    <p class="err" id="err"></p>
  </div>

  <div class="card">
    <h2>算法说明</h2>
    <ol class="algo">
      <li>把每期开奖结果转换成 33 位红球 0/1 向量和 16 位蓝球 0/1 向量。</li>
      <li>对每一个号码计算 8 个特征：最近 <code>5 / 10 / 20 / 50 / 100 / 500</code> 期的出现频率、当前遗漏期数、上期是否开出。</li>
      <li>用一组固定权重对 8 个特征加权求和，得到每个号码的分数（红球用权重 D，蓝球用权重 E）。</li>
      <li>红球取分数最高的 6 个，蓝球取分数最高的 1 个。</li>
    </ol>
    <p class="warn">
      ⚠️ 仅供娱乐参考。这组权重是从 30 万组随机权重里事后挑选出来的，原作者回测显示其命中率与随机选号并无差别（红球平均命中约 1.09 个，蓝球命中率约 6.25%）。每期开奖是独立随机事件，任何"规律"都不能提高中奖概率，请理性对待、切勿沉迷。
    </p>
  </div>

  <p class="foot">号码由固定算法生成，同一批数据每次得到的结果相同</p>
</div>

<script>
(function () {
  "use strict";

  /* ===== 权重（特征顺序）：[频率5, 频率10, 频率20, 频率50, 频率100, 频率500, 遗漏期数, 上期是否开出] ===== */
  var W_RED_D = [0.3218402127149693, -0.17259459846878225, -0.8168465914177818, -2.650201126733598,
                 -1.9406420791170398, 0.7813309987600768, 0.03377056713492157, -2.377343422708647];
  var W_BLUE_E = [-1.219049491938136, 0.4162497972115523, -0.3307523595147146, 0.12196953126864707,
                  0.9989302544799303, -1.2431075960977869, -0.009658863691412273, -0.9349996840192714];
  var WINDOWS = [5, 10, 20, 50, 100, 500];

  /*__ENGINE_START__*/
  // X: 每个元素是长度为 k 的 0/1 数组（按期升序）；只用前 i 期数据构造第 i 期的特征
  function buildFeatures(X, i, k) {
    var cum = [new Float64Array(k)];
    for (var t = 0; t < i; t++) {
      var prev = cum[t], cur = new Float64Array(k), row = X[t];
      for (var j = 0; j < k; j++) cur[j] = prev[j] + row[j];
      cum.push(cur);
    }
    var feats = [];
    for (var wi = 0; wi < WINDOWS.length; wi++) {
      var w = WINDOWS[wi];
      var a = Math.max(0, i - w), d = Math.min(w, i);
      var f = new Float64Array(k);
      for (var j2 = 0; j2 < k; j2++) f[j2] = (cum[i][j2] - cum[a][j2]) / d;
      feats.push(f);
    }
    var om = new Float64Array(k);
    for (var j3 = 0; j3 < k; j3++) {
      var last = -1;
      for (var t2 = i - 1; t2 >= 0; t2--) { if (X[t2][j3]) { last = t2; break; } }
      om[j3] = last >= 0 ? i - 1 - last : i;
    }
    feats.push(om);
    var lastRow = new Float64Array(k);
    for (var j4 = 0; j4 < k; j4++) lastRow[j4] = X[i - 1][j4];
    feats.push(lastRow);
    return feats;
  }

  function dotScores(feats, w, k) {
    var s = new Float64Array(k);
    for (var f = 0; f < w.length; f++) {
      var fv = feats[f], coef = w[f];
      for (var j = 0; j < k; j++) s[j] += fv[j] * coef;
    }
    return s;
  }

  // rows: [[期号, 日期, 红1..红6, 蓝], ...] 按期号升序
  function predict(rows) {
    var n = rows.length;
    if (n < 10) throw new Error("历史数据太少，至少需要 10 期");
    var XR = [], XB = [];
    for (var t = 0; t < n; t++) {
      var r = new Uint8Array(33), b = new Uint8Array(16), row = rows[t];
      for (var i = 2; i <= 7; i++) r[row[i] - 1] = 1;
      b[row[8] - 1] = 1;
      XR.push(r); XB.push(b);
    }
    var sr = dotScores(buildFeatures(XR, n, 33), W_RED_D, 33);
    var order = [];
    for (var j = 0; j < 33; j++) order.push(j);
    order.sort(function (p, q) { return (sr[q] - sr[p]) || (p - q); });
    var reds = order.slice(0, 6).map(function (j) { return j + 1; }).sort(function (p, q) { return p - q; });

    var sb = dotScores(buildFeatures(XB, n, 16), W_BLUE_E, 16);
    var blue = 1, best = -Infinity;
    for (var j2 = 0; j2 < 16; j2++) if (sb[j2] > best) { best = sb[j2]; blue = j2 + 1; }

    return { reds: reds, blue: blue, redScores: sr, blueScores: sb, order: order };
  }
  /*__ENGINE_END__*/

  /* ===== DOM ===== */
  var $ = function (id) { return document.getElementById(id); };
  var elMeta = $("meta"), elIssue = $("issue"), elSub = $("sub"), elBalls = $("balls"),
      elRedRank = $("redRank"), elBlueRank = $("blueRank"), elRankCard = $("rankCard"),
      elCnt = $("cnt"), elLast = $("lastIssue"), elErr = $("err");

  var state = { rows: null, result: null, source: "在线数据", sync: null };

  function pad2(n) { return n < 10 ? "0" + n : "" + n; }

  function esc(s) {
    return String(s).replace(/[&<>"]/g, function (c) {
      return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c];
    });
  }

  function render(result, rows) {
    var last = rows[rows.length - 1];
    var next = String(Number(last[0]) + 1);
    elIssue.textContent = "预测第 " + next + " 期";
    elSub.textContent = "6 红 + 1 蓝";

    elBalls.innerHTML = "";
    result.reds.forEach(function (v, idx) {
      var d = document.createElement("div");
      d.className = "ball red";
      d.textContent = pad2(v);
      d.style.animationDelay = (idx * 55) + "ms";
      elBalls.appendChild(d);
    });
    var sep = document.createElement("div");
    sep.className = "sep";
    elBalls.appendChild(sep);
    var bl = document.createElement("div");
    bl.className = "ball blue";
    bl.textContent = pad2(result.blue);
    bl.style.animationDelay = "360ms";
    elBalls.appendChild(bl);

    // 红球评分
    elRedRank.innerHTML = "";
    result.order.slice(0, 12).forEach(function (j, i) {
      var chip = document.createElement("span");
      chip.className = "chip" + (i < 6 ? " top" : "");
      chip.innerHTML = '<span class="n">' + pad2(j + 1) + '</span><span class="sc">' + result.redScores[j].toFixed(4) + '</span>';
      elRedRank.appendChild(chip);
    });
    // 蓝球评分
    elBlueRank.innerHTML = "";
    var bOrder = [];
    for (var j = 0; j < 16; j++) bOrder.push(j);
    bOrder.sort(function (p, q) { return result.blueScores[q] - result.blueScores[p]; });
    bOrder.forEach(function (j, i) {
      var chip = document.createElement("span");
      chip.className = "chip" + (i === 0 ? " top" : "");
      chip.innerHTML = '<span class="n">' + pad2(j + 1) + '</span><span class="sc">' + result.blueScores[j].toFixed(4) + '</span>';
      elBlueRank.appendChild(chip);
    });
  }

  function renderMeta(rows, sync) {
    var last = rows[rows.length - 1];
    var tail = " · 共 " + rows.length + " 期，截止第 " + last[0] + " 期" + (last[1] ? "（" + esc(last[1]) + "）" : "");
    var html;
    if (sync && sync.ok) {
      var hhmm = sync.time ? sync.time.slice(11, 16) : "";
      html = '<span><span class="dot"></span><span class="ok">已同步 ' + esc(sync.source || "开奖接口") + "</span>" +
        "（本次新增 " + sync.added + " 期" + (hhmm ? "，" + hhmm + " 拉取" : "") + "）" + tail + "</span>";
    } else if (sync) {
      html = '<span><span class="dot err"></span><span class="bad">同步失败：' + esc(sync.error || "未知原因") +
        "</span>，已用本地数据" + tail + "</span>";
    } else {
      html = '<span><span class="dot"></span>' + esc(state.source) + tail + "</span>";
    }
    elMeta.innerHTML = html + '<button class="mini" id="syncBtn">重新同步</button>';
    elCnt.textContent = rows.length;
    elLast.textContent = last[0];
    elErr.textContent = "";
  }

  function apply(rows, source, sync) {
    var t0 = performance.now();
    state.rows = rows;
    state.source = source || state.source;
    state.sync = sync || null;
    state.result = predict(rows);
    render(state.result, rows);
    renderMeta(rows, state.sync);
    var ms = Math.round(performance.now() - t0);
    elSub.textContent = "6 红 + 1 蓝 · 耗时 " + ms + " ms";
  }

  function fail(msg) {
    elMeta.innerHTML = '<span><span class="dot err"></span><span class="bad">数据加载失败：' + esc(msg) +
      '</span></span><button class="mini" id="syncBtn">重试</button>';
  }

  // 加载前先让服务端拉取最新开奖
  function loadRemote(force) {
    elMeta.innerHTML = '<span><span class="dot loading"></span>正在拉取最新开奖…</span>';
    fetch("/api/ssq/sync" + (force ? "?force=1" : ""))
      .then(function (r) { if (!r.ok) throw new Error("HTTP " + r.status); return r.json(); })
      .then(function (res) { apply(res.rows, "在线数据", res.sync); })
      .catch(function (e) { fail(e.message); });
  }

  elMeta.addEventListener("click", function (e) {
    if (e.target && e.target.id === "syncBtn") loadRemote(true);
  });

  /* ===== CSV 导入 ===== */
  function splitLine(line) {
    // 简单 CSV 拆分（支持引号包裹的字段）
    var out = [], cur = "", q = false;
    for (var i = 0; i < line.length; i++) {
      var c = line[i];
      if (q) {
        if (c === '"') {
          if (line[i + 1] === '"') { cur += '"'; i++; } else { q = false; }
        } else cur += c;
      } else if (c === '"') q = true;
      else if (c === ",") { out.push(cur); cur = ""; }
      else cur += c;
    }
    out.push(cur);
    return out;
  }

  function parseCSV(text) {
    text = text.replace(/^\uFEFF/, "");
    var lines = text.split(/\r?\n/).filter(function (l) { return l.trim().length; });
    if (lines.length < 2) throw new Error("CSV 内容为空");
    var head = splitLine(lines[0]).map(function (s) { return s.trim(); });
    var find = function (name) { return head.indexOf(name); };
    var iIssue = find("期号"), iBlue = find("蓝球"), iDate = find("开奖日期");
    var iRed = [1, 2, 3, 4, 5, 6].map(function (k) { return find("红球" + k); });
    if (iIssue < 0 || iBlue < 0 || iRed.some(function (x) { return x < 0; }))
      throw new Error("表头需包含：期号、红球1~红球6、蓝球");

    var rows = [], skipped = 0;
    for (var i = 1; i < lines.length; i++) {
      var c = splitLine(lines[i]);
      var reds = iRed.map(function (idx) { return parseInt((c[idx] || "").trim(), 10); });
      var blue = parseInt((c[iBlue] || "").trim(), 10);
      if (reds.some(function (v) { return !(v >= 1 && v <= 33); }) || !(blue >= 1 && blue <= 16)) {
        skipped++;
        continue;
      }
      reds.sort(function (p, q) { return p - q; });
      var issue = (c[iIssue] || "").trim();
      rows.push([issue, iDate >= 0 ? (c[iDate] || "").trim() : ""].concat(reds, [blue]));
    }
    if (!rows.length) throw new Error("没有解析到有效的开奖数据行");
    rows.sort(function (p, q) { return p[0] < q[0] ? -1 : p[0] > q[0] ? 1 : 0; });
    return { rows: rows, skipped: skipped };
  }

  $("fileInput").addEventListener("change", function (e) {
    var f = e.target.files && e.target.files[0];
    if (!f) return;
    var rd = new FileReader();
    rd.onload = function () {
      try {
        var res = parseCSV(String(rd.result));
        apply(res.rows, f.name);
        if (res.skipped) elErr.textContent = "已忽略 " + res.skipped + " 行无法识别的记录";
        elRankCard.hidden = true;
      } catch (err) {
        elErr.textContent = err.message;
      }
    };
    rd.onerror = function () { elErr.textContent = "文件读取失败"; };
    rd.readAsText(f, "utf-8");
  });

  $("resetBtn").addEventListener("click", function () {
    $("fileInput").value = "";
    loadRemote(true);
  });

  $("rankBtn").addEventListener("click", function () {
    elRankCard.hidden = !elRankCard.hidden;
    this.textContent = elRankCard.hidden ? "评分明细" : "收起明细";
  });

  $("copyBtn").addEventListener("click", function () {
    if (!state.result) return;
    var txt = "红球 " + state.result.reds.map(pad2).join(" ") + "  蓝球 " + pad2(state.result.blue);
    var btn = this;
    var done = function () { btn.textContent = "已复制"; setTimeout(function () { btn.textContent = "复制号码"; }, 1400); };
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(txt).then(done, function () { fallbackCopy(txt, done); });
    } else fallbackCopy(txt, done);
  });

  function fallbackCopy(txt, cb) {
    var ta = document.createElement("textarea");
    ta.value = txt;
    ta.style.position = "fixed";
    ta.style.opacity = "0";
    document.body.appendChild(ta);
    ta.select();
    try { document.execCommand("copy"); cb(); } catch (e) { alert(txt); }
    document.body.removeChild(ta);
  }

  loadRemote(false);
})();
</script>
</body>
</html>)PAGE";

// ============ 网页搜索 / 阅读 页面 ============
static const char *SEARCH_PAGE_HTML = R"SPAGE(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>网页搜索 · 海外内容网关</title>
<style>
  *{box-sizing:border-box}
  [hidden]{display:none!important}
  body{
    margin:0;padding:26px 16px 44px;min-height:100vh;color:#111827;
    font-family:-apple-system,BlinkMacSystemFont,"Segoe UI","PingFang SC","Hiragino Sans GB","Microsoft YaHei",sans-serif;
    background:linear-gradient(165deg,#f7f8fc 0%,#eef1f8 55%,#e9edf7 100%);
    -webkit-font-smoothing:antialiased;
  }
  body.dark{background:#0f1218;color:#e5e7eb}
  .page{max-width:760px;margin:0 auto}
  .hero{text-align:center;margin-bottom:18px}
  .tag{
    display:inline-block;font-size:11px;letter-spacing:.14em;font-weight:600;color:#2563eb;
    background:rgba(37,99,235,.09);border:1px solid rgba(37,99,235,.16);
    padding:5px 11px;border-radius:999px;margin-bottom:12px;
  }
  h1{font-size:clamp(22px,5vw,27px);margin:0 0 8px;letter-spacing:-.01em}
  .lede{margin:0;font-size:13px;line-height:1.7;color:#6b7280}
  body.dark .lede,body.dark .hint{color:#9ca3af}
  .card{
    background:#fff;border-radius:16px;padding:16px;margin-bottom:14px;
    box-shadow:0 8px 24px rgba(17,24,39,.06);border:1px solid rgba(17,24,39,.04);
  }
  body.dark .card{background:#171b22;border-color:#232833;box-shadow:none}
  form.bar{display:flex;gap:8px}
  input[type=search],input[type=password],input[type=text],select{
    min-width:0;border:1px solid #e5e7eb;background:#f9fafb;border-radius:11px;
    padding:12px 14px;font-size:15px;color:#111827;outline:none;transition:.15s;
    font-family:inherit;
  }
  input:focus,select:focus{border-color:#2563eb;background:#fff;box-shadow:0 0 0 3px rgba(37,99,235,.1)}
  body.dark input,body.dark select{background:#11151c;border-color:#2a3140;color:#e5e7eb}
  #q{flex:1}
  .btn{
    appearance:none;border:0;cursor:pointer;font-size:14px;font-weight:600;padding:12px 20px;
    border-radius:11px;background:#111827;color:#fff;white-space:nowrap;font-family:inherit;
  }
  .btn:hover{opacity:.88}
  .btn:disabled{opacity:.5;cursor:default}
  .btn.ghost{background:#f3f4f6;color:#374151;padding:9px 14px;font-size:13px}
  body.dark .btn{background:#2563eb}
  body.dark .btn.ghost{background:#232833;color:#d1d5db}
  .filters{display:flex;gap:8px;margin-top:10px;flex-wrap:wrap}
  .filters select{flex:0 0 auto;padding:9px 12px;font-size:13px}
  .filters input{flex:1;padding:9px 12px;font-size:13px}
  .hint{font-size:12.5px;line-height:1.7;color:#9ca3af;margin-top:10px}
  .hint.bad{color:#b45309}
  .hint b{color:#374151;font-weight:600}
  .hist{display:flex;gap:6px;flex-wrap:wrap;margin-top:10px}
  .chips{display:flex;gap:6px;flex-wrap:wrap}
  .chip{
    cursor:pointer;font-size:12.5px;padding:6px 11px;border-radius:999px;border:1px solid #e5e7eb;
    background:#fff;color:#374151;max-width:100%;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;
  }
  .chip:hover{border-color:#2563eb;color:#2563eb}
  body.dark .chip{background:#11151c;border-color:#2a3140;color:#d1d5db}
  .list{margin-bottom:14px}
  .item{
    background:#fff;border-radius:14px;padding:13px 15px;margin-bottom:10px;cursor:pointer;
    box-shadow:0 4px 14px rgba(17,24,39,.05);border:1px solid rgba(17,24,39,.04);transition:.15s;
  }
  .item:hover{box-shadow:0 8px 22px rgba(17,24,39,.09);transform:translateY(-1px)}
  body.dark .item{background:#171b22;border-color:#232833;box-shadow:none}
  body.dark .item:hover{background:#1c222b}
  .item .t{font-size:15.5px;font-weight:600;line-height:1.5;color:#111827;word-break:break-word}
  .item .u{font-size:12px;color:#9ca3af;margin-top:3px;word-break:break-all}
  .item .s{font-size:13px;line-height:1.72;color:#4b5563;margin-top:6px}
  body.dark .item .t{color:#e5e7eb}
  body.dark .item .s{color:#a8b1bf}
  .badge{
    display:inline-block;font-size:11.5px;color:#2563eb;background:rgba(37,99,235,.08);
    border-radius:6px;padding:2px 7px;margin-bottom:6px;max-width:60%;overflow:hidden;
    text-overflow:ellipsis;white-space:nowrap;vertical-align:middle;
  }
  .acts{float:right;font-size:11.5px}
  .acts a{color:#9ca3af;text-decoration:none;margin-left:10px}
  .acts a:hover{color:#2563eb}
  mark{background:#fef08a;color:inherit;border-radius:3px;padding:0 1px}
  body.dark mark{background:#a16207;color:#fff}
  .empty{background:#fff;border-radius:14px;padding:22px;text-align:center;color:#9ca3af;font-size:13.5px}
  body.dark .empty{background:#171b22}
  h4{margin:0 0 10px;font-size:13px;color:#6b7280;font-weight:600;letter-spacing:.02em}
  body.dark h4{color:#9ca3af}
  .ans{padding:16px 18px}
  .ans .at{font-size:12px;color:#2563eb;font-weight:600;margin-bottom:6px}
  .ans .av{font-size:17px;font-weight:600;line-height:1.6;margin-bottom:8px}
  .ans .ax{font-size:13.5px;line-height:1.75;color:#4b5563}
  .ans .as{margin-top:10px;font-size:12px}
  .ans .as a{color:#2563eb;text-decoration:none}
  body.dark .ans .av{color:#e5e7eb}
  body.dark .ans .ax{color:#a8b1bf}
  .paa details{border-top:1px solid #f1f3f6;padding:9px 0}
  body.dark .paa details{border-color:#232833}
  .paa details:first-of-type{border-top:0}
  .paa summary{cursor:pointer;font-size:14px;color:#111827;line-height:1.6}
  .paa summary:hover{color:#2563eb}
  body.dark .paa summary{color:#e5e7eb}
  .paa p{margin:8px 0 0;font-size:13px;line-height:1.75;color:#4b5563}
  body.dark .paa p{color:#a8b1bf}
  .reader{padding:16px 18px}
  .rbar{
    position:sticky;top:0;z-index:20;
    display:flex;gap:12px;flex-wrap:wrap;align-items:center;font-size:12px;
    margin:-16px -18px 14px;padding:10px 18px;
    background:#fff;border-bottom:1px solid rgba(17,24,39,.07);
    border-radius:18px 18px 0 0;
    box-shadow:0 6px 14px -12px rgba(17,24,39,.3);
  }
  body.dark .rbar{background:#171b22;border-bottom-color:rgba(255,255,255,.08)}
  .rbar .sp{flex:1}
  .mini{color:#6b7280;text-decoration:none;cursor:pointer;font-size:12px;white-space:nowrap}
  .mini:hover{color:#2563eb}
  body.dark .mini{color:#9ca3af}
  /* 返回按钮做大：长时间阅读时更容易点中，避免误触浏览器后退 */
  .mini#back{
    font-size:15px;font-weight:700;letter-spacing:.02em;
    padding:10px 18px;border-radius:999px;margin-left:-4px;
    background:#eef2ff;border:1px solid rgba(37,99,235,.22);color:#1d4ed8;
    display:inline-flex;align-items:center;gap:6px;
  }
  .mini#back:hover{background:#e0e7ff;color:#1e40af;border-color:rgba(37,99,235,.35)}
  body.dark .mini#back{background:#233046;border-color:rgba(148,163,255,.28);color:#c7d2fe}
  body.dark .mini#back:hover{background:#2b3b55;color:#dbe4ff}
  .rtitle{font-size:20px;line-height:1.45;margin:0 0 6px}
  body.dark .rtitle{color:#e5e7eb}
  .rmeta{font-size:12px;color:#9ca3af;word-break:break-all;margin-bottom:12px}
  .toc{background:#f9fafb;border:1px solid #f1f3f6;border-radius:11px;padding:11px 14px;margin-bottom:14px}
  body.dark .toc{background:#11151c;border-color:#232833}
  .toc a{display:block;font-size:13px;line-height:1.9;color:#4b5563;text-decoration:none}
  .toc a:hover{color:#2563eb}
  body.dark .toc a{color:#a8b1bf}
  .toc a.lv2{padding-left:14px;font-size:12.5px;color:#6b7280}
  .body{font-size:15.5px;line-height:1.85;color:#1f2937}
  body.dark .body{color:#d5dae2}
  .body h2,.body h3,.body h4{margin:1.4em 0 .6em;font-size:17px;color:#111827;letter-spacing:-.01em}
  .body p{margin:0 0 1em}
  .body li{margin:0 0 .5em;margin-left:1.2em}
  .body blockquote{
    margin:0 0 1em;padding:8px 14px;border-left:3px solid #dbe3f1;background:#f8fafc;
    color:#4b5563;font-size:14px;border-radius:0 8px 8px 0;
  }
  body.dark .body h2,body.dark .body h3,body.dark .body h4{color:#e5e7eb}
  body.dark .body blockquote{background:#11151c;border-color:#2a3140;color:#a8b1bf}
  .imgs{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:8px;margin:4px 0 18px}
  .imgs figure{margin:0;border-radius:10px;overflow:hidden;background:#f6f7f9;border:1px solid rgba(17,24,39,.05)}
  .imgs img{display:block;width:100%;height:170px;object-fit:contain;background:#fff;cursor:zoom-in}
  .imgs img:hover{opacity:.92}
  .imgs figcaption{font-size:11.5px;color:#9ca3af;padding:6px 8px;line-height:1.5;word-break:break-all}
  .imgtip{font-size:12px;color:#b45309;margin:-8px 0 16px}
  .links{margin-top:18px;padding-top:14px;border-top:1px solid #f1f3f6}
  body.dark .links{border-color:#232833}
  .links a{display:block;font-size:13px;line-height:1.9;color:#4b5563;text-decoration:none}
  .links a:hover{color:#2563eb}
  body.dark .links a{color:#a8b1bf}
  .foot{text-align:center;font-size:11.5px;color:#a1a7b3;line-height:1.8;margin-top:6px}
  .sw{display:inline-flex;align-items:center;gap:6px;font-size:12.5px;color:#6b7280;cursor:pointer;user-select:none;padding:0 4px}
  .sw input{accent-color:#2563eb}
  body.dark .sw{color:#9ca3af}
  .orig{font-size:12px;color:#9ca3af;margin-top:4px;line-height:1.6;word-break:break-word}
  @media (max-width:420px){
    .card{border-radius:14px;padding:14px}
    .btn{padding:12px 16px;font-size:13px}
    .item .t{font-size:14.5px}
  }
</style>
</head>
<body>
<div class="page">
  <div class="hero">
    <div class="tag">SEARCH GATEWAY</div>
    <h1>网页搜索</h1>
    <p class="lede">搜索与正文都由服务器代取，你这里只要能打开这台服务器就行。</p>
  </div>

  <div class="card">
    <form class="bar" id="sf">
      <input id="q" type="search" placeholder="输入关键词，回车搜索（按 / 快速聚焦）" autocomplete="off" spellcheck="false" autofocus>
      <button class="btn" type="submit" id="go">搜索</button>
    </form>
    <div class="filters">
      <select id="tbs" title="时间范围">
        <option value="">任意时间</option>
        <option value="d">一天内</option>
        <option value="w">一周内</option>
        <option value="m">一月内</option>
        <option value="y">一年内</option>
      </select>
      <input id="site" type="text" placeholder="只看某个站（如 docs.python.org，可留空）" autocomplete="off" spellcheck="false">
      <label class="sw" title="把标题和摘要译成中文，原文保留在下面一行"><input type="checkbox" id="tr" checked>译成中文</label>
    </div>
    <div class="hist" id="hist" hidden></div>
    <div class="hint" id="hint">结果点开后在页面内阅读，正文里的链接可以继续点。</div>
  </div>

  <div class="card" id="tokenCard" hidden>
    <div class="hint" style="margin:0 0 10px">这台服务器设置了访问口令，请输入后继续（会保存在本机）。</div>
    <form class="bar" id="tf">
      <input id="tk" type="password" placeholder="访问口令" autocomplete="off">
      <button class="btn" type="submit">保存</button>
    </form>
  </div>

  <div class="card ans" id="ans" hidden></div>

  <div class="card paa" id="paaC" hidden>
    <h4>相关问题</h4>
    <div id="paa"></div>
  </div>

  <div class="list" id="list"></div>

  <div id="moreWrap" hidden style="margin:-4px 0 18px;text-align:center">
    <button class="btn ghost" id="more">加载更多</button>
  </div>

  <div class="card" id="relC" hidden>
    <h4>相关搜索</h4>
    <div class="chips" id="rel"></div>
  </div>

  <div class="card reader" id="reader" hidden>
    <div class="rbar">
      <a class="mini" id="back" title="返回结果列表（Esc）">← 返回列表</a>
      <a class="mini" id="tocBtn" hidden>目录</a>
      <a class="mini" id="fsDown">A−</a>
      <a class="mini" id="fsUp">A+</a>
      <a class="mini" id="darkBtn">夜间</a>
      <a class="mini" id="copyBtn">复制全文</a>
      <a class="mini" id="mdBtn">下载 .md</a>
      <a class="mini" id="trBtn" hidden>译成中文</a>
      <a class="mini" id="im">隐藏图片</a>
      <span class="sp"></span>
      <a class="mini" id="raw" target="_blank" rel="noopener noreferrer">原页面 ↗</a>
    </div>
    <h2 class="rtitle" id="rt"></h2>
    <div class="rmeta" id="rm"></div>
    <div class="toc" id="toc" hidden></div>
    <div class="imgs" id="ri" hidden></div>
    <div class="imgtip" id="ri2" hidden></div>
    <div class="body" id="rb"></div>
    <div class="links" id="rl" hidden></div>
  </div>

  <p class="foot">只抓取文本与图片，页面脚本不执行。<br>图片经服务器中转（点击可看原图），部分需要登录或靠 JS 渲染的站点可能取不到正文。</p>
</div>

<script>
(function () {
  "use strict";
  var $ = function (id) { return document.getElementById(id); };
  var elQ = $("q"), elHint = $("hint"), elList = $("list"), elReader = $("reader"),
      elT = $("rt"), elM = $("rm"), elB = $("rb"), elL = $("rl"),
      elI = $("ri"), elI2 = $("ri2"), elIm = $("im"),
      elToken = $("tokenCard"), elTk = $("tk"), elBack = $("back"), elRaw = $("raw"),
      elTbs = $("tbs"), elSite = $("site"), elHist = $("hist"), elMore = $("more"),
      elMoreWrap = $("moreWrap"), elAns = $("ans"), elPaaC = $("paaC"), elPaa = $("paa"),
      elRelC = $("relC"), elRel = $("rel"), elToc = $("toc"), elTocBtn = $("tocBtn"),
      elTr = $("tr"), elTrBtn = $("trBtn"),
      elDark = $("darkBtn"), elCopy = $("copyBtn"), elMd = $("mdBtn");

  var KEY = "gw_k", IMG_KEY = "gw_img", HIST_KEY = "gw_hist", FS_KEY = "gw_fs", DARK_KEY = "gw_dark";
  var token = localStorage.getItem(KEY) || "";
  var showImg = localStorage.getItem(IMG_KEY) !== "0";
  var hist = [];
  try { hist = JSON.parse(localStorage.getItem(HIST_KEY) || "[]") || []; } catch (e) { hist = []; }
  var fontSize = parseFloat(localStorage.getItem(FS_KEY) || "15.5");
  var dark = localStorage.getItem(DARK_KEY) === "1";

  var curQ = "", curPage = 1, curItems = [], curBlocks = [], curImages = [], curTitle = "",
      stack = [], busy = false, hasMore = false, listScroll = 0;
  var trOn = localStorage.getItem("gw_tr") !== "0";
  var readerZhMap = null, readerZhOn = false, trBusy = false, curPaa = [];

  if (dark) document.body.classList.add("dark");
  elTr.checked = trOn;
  elB.style.fontSize = fontSize + "px";

  function esc(s) {
    return String(s == null ? "" : s).replace(/[&<>"']/g, function (c) {
      return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c];
    });
  }

  // 命中词高亮：先按原串找出命中位置，再逐段转义，避免实体被二次替换
  function mark(s, q) {
    var text = String(s == null ? "" : s);
    var toks = String(q || "").trim().split(/\s+/).filter(Boolean);
    if (!toks.length) return esc(text);
    var re = new RegExp("(" + toks.map(function (x) {
      return x.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
    }).join("|") + ")", "gi");
    var out = "", last = 0, m;
    while ((m = re.exec(text)) !== null) {
      out += esc(text.slice(last, m.index)) + "<mark>" + esc(m[0]) + "</mark>";
      last = m.index + m[0].length;
      if (m.index === re.lastIndex) re.lastIndex++;
    }
    return out + esc(text.slice(last));
  }

  function qs(obj) {
    var parts = [];
    for (var k in obj) if (obj[k] != null && obj[k] !== "") parts.push(k + "=" + encodeURIComponent(obj[k]));
    if (token) parts.push("k=" + encodeURIComponent(token));
    return parts.join("&");
  }

  function getJSON(path, params) {
    return fetch(path + "?" + qs(params), { headers: { "X-Token": token } }).then(function (r) {
      if (r.status === 401) {
        elToken.hidden = false;
        var e = new Error("需要访问口令");
        e.auth = true;
        throw e;
      }
      return r.json().catch(function () { return { ok: false, error: "HTTP " + r.status }; })
        .then(function (j) {
          if (!r.ok && j && j.ok !== true) { var e2 = new Error(j.error || ("HTTP " + r.status)); throw e2; }
          return j;
        });
    });
  }

  function postJSON(path, obj) {
    return fetch(path, {
      method: "POST",
      headers: { "Content-Type": "application/json", "X-Token": token },
      body: JSON.stringify(obj)
    }).then(function (r) {
      if (r.status === 401) {
        elToken.hidden = false;
        var e = new Error("需要访问口令");
        e.auth = true;
        throw e;
      }
      return r.json().then(function (j) {
        if (!j || j.ok !== true) throw new Error((j && j.error) || ("HTTP " + r.status));
        return j;
      });
    });
  }

  function translateTexts(texts) {
    if (!texts || !texts.length) return Promise.resolve([]);
    return postJSON("/api/translate", { texts: texts, to: "zh-CN" }).then(function (j) {
      return j.texts || [];
    });
  }

  // 列表：把没译过的标题/摘要一次送上去，回来后只重画列表
  function maybeTranslate(items) {
    if (!trOn || trBusy) return;
    var need = [];
    items.forEach(function (it) {
      if (it.zh) return;
      [it.title, it.snippet].forEach(function (t) {
        if (t && t.trim() && need.indexOf(t) < 0) need.push(t);
      });
    });
    if (!need.length) return;
    var chunk = need.slice(0, 24);
    trBusy = true;
    translateTexts(chunk).then(function (out) {
      var map = {};
      chunk.forEach(function (t, i) { map[t] = out[i]; });
      items.forEach(function (it) {
        if (it.zh) return;
        var t2 = map[it.title], s2 = map[it.snippet];
        if ((t2 && t2 !== it.title) || (s2 && s2 !== it.snippet))
          it.zh = { t: t2 || it.title, s: s2 || it.snippet };
      });
      renderList(curItems, false);
    }).catch(function (e) {
      if (!e.auth) say("翻译暂时不可用：" + e.message, false);
    }).then(function () { trBusy = false; });
  }

  // 相关问题也翻成中文，翻完只重画这一块
  function maybeTranslatePaa(list) {
    if (!trOn || !list || !list.length) return;
    var need = [];
    list.forEach(function (p) {
      if (p.zh) return;
      [p.q, p.s].forEach(function (t) {
        if (t && t.trim() && need.indexOf(t) < 0) need.push(t);
      });
    });
    if (!need.length) return;
    var chunk = need.slice(0, 12);
    translateTexts(chunk).then(function (out) {
      var map = {};
      chunk.forEach(function (t, i) { map[t] = out[i]; });
      list.forEach(function (p) {
        if (p.zh) return;
        var q2 = map[p.q], s2 = map[p.s];
        if ((q2 && q2 !== p.q) || (s2 && s2 !== p.s)) p.zh = { q: q2 || p.q, s: s2 || p.s };
      });
      renderPaa(curPaa);
    }).catch(function () {});
  }

  function say(msg, bad) {
    elHint.textContent = msg;
    elHint.className = "hint" + (bad ? " bad" : "");
  }

  function saveHist(q) {
    hist = hist.filter(function (x) { return x !== q; });
    hist.unshift(q);
    hist = hist.slice(0, 10);
    try { localStorage.setItem(HIST_KEY, JSON.stringify(hist)); } catch (e) {}
    renderHist();
  }

  function renderHist() {
    if (!hist.length) { elHist.hidden = true; return; }
    elHist.hidden = false;
    elHist.innerHTML = "";
    hist.forEach(function (q) {
      var c = document.createElement("span");
      c.className = "chip";
      c.textContent = q;
      c.addEventListener("click", function () { elQ.value = q; submit(q); });
      elHist.appendChild(c);
    });
    var clr = document.createElement("span");
    clr.className = "chip";
    clr.textContent = "清空";
    clr.addEventListener("click", function () {
      hist = [];
      try { localStorage.setItem(HIST_KEY, "[]"); } catch (e) {}
      renderHist();
    });
    elHist.appendChild(clr);
  }

  function submit(q) {
    q = String(q || "").trim();
    if (!q) return;
    stack = [];
    elReader.hidden = true;
    curQ = q;
    curPage = 1;
    curItems = [];
    elList.hidden = false;
    elList.innerHTML = '<div class="empty">正在搜索…</div>';
    elAns.hidden = true; elPaaC.hidden = true; elRelC.hidden = true; elMoreWrap.hidden = true;
    say("正在通过服务器检索…");
    try { history.replaceState(null, "", "/search?q=" + encodeURIComponent(q)); } catch (err) {}
    fetchPage(1, false);
    saveHist(q);
  }

  function fetchPage(page, append) {
    if (busy) return;
    busy = true;
    $("go").disabled = true;
    elMore.disabled = true;
    getJSON("/api/search", { q: curQ, page: page, n: 10, tbs: elTbs.value, site: elSite.value.trim() })
      .then(function (res) {
        curPage = page;
        var items = res.items || [];
        curItems = append ? curItems.concat(items) : items;
        hasMore = !!res.more;
        renderList(items, append);
        if (!append) {
          renderAnswer(res);
          curPaa = res.paa || [];
          renderPaa(curPaa);
          renderRelated(res);
          maybeTranslatePaa(curPaa);
        }
        elMoreWrap.hidden = !hasMore;
        maybeTranslate(items);
        var msg = "来自 " + (res.source || "Serper") + " · 共 " + curItems.length + " 条 · " +
                  res.ms + " ms" + (res.cached ? " · 缓存" : "");
        say(msg);
      })
      .catch(function (e) {
        if (e.auth) { elList.innerHTML = ""; say("需要访问口令，请在下方输入", true); return; }
        if (!append) {
          elList.innerHTML = '<div class="empty">没有结果</div>';
          elAns.hidden = true; elPaaC.hidden = true; elRelC.hidden = true;
        }
        say(e.message, true);
        elMoreWrap.hidden = true;
      })
      .then(function () {
        busy = false;
        $("go").disabled = false;
        elMore.disabled = false;
      });
  }

  function renderList(items, append) {
    if (!append) elList.innerHTML = "";
    if (!curItems.length) {
      elList.innerHTML = '<div class="empty">没有搜到结果，换个关键词试试</div>';
      return;
    }
    items.forEach(function (it) {
      var d = document.createElement("div");
      var zh = trOn && it.zh;
      d.className = "item";
      d.innerHTML =
        '<span class="badge">' + esc(it.host || "") + '</span>' +
        '<span class="acts"><a href="' + esc(it.url) + '" target="_blank" rel="noopener noreferrer" data-a="raw">原文 ↗</a>' +
        '<a href="javascript:void(0)" data-a="cp">复制</a></span>' +
        '<div class="t">' + mark(zh ? zh.t : it.title, curQ) + '</div>' +
        (zh ? '<div class="orig">' + mark(it.title, curQ) + '</div>' : '') +
        '<div class="s">' + mark(zh ? zh.s : it.snippet, curQ) + '</div>';
      d.addEventListener("click", function (e) {
        var a = e.target.closest("[data-a]");
        if (a) {
          if (a.getAttribute("data-a") === "cp") {
            e.preventDefault();
            e.stopPropagation();
            copyText(it.url).then(function () { say("链接已复制：" + it.url); });
          }
          return;
        }
        open(it.url, curQ);
      });
      elList.appendChild(d);
    });
  }

  function renderAnswer(res) {
    var parts = [];
    if (res.answer && (res.answer.text || res.answer.title)) {
      var a = res.answer;
      parts.push('<div class="at">直接答案' + (a.host ? " · " + esc(a.host) : "") + '</div>' +
                 (a.title ? '<div class="av">' + mark(a.title, curQ) + '</div>' : '') +
                 (a.text ? '<div class="ax">' + mark(a.text, curQ) + '</div>' : '') +
                 (a.url ? '<div class="as"><a href="' + esc(a.url) + '" target="_blank" rel="noopener noreferrer">来源 ↗</a></div>' : ''));
    }
    if (res.knowledge && res.knowledge.title) {
      var k = res.knowledge;
      parts.push('<div class="at" style="margin-top:' + (parts.length ? "18px" : "0") + '">知识面板' +
                 (k.type ? " · " + esc(k.type) : "") + '</div>' +
                 '<div class="av">' + mark(k.title, curQ) + '</div>' +
                 (k.text ? '<div class="ax">' + mark(k.text, curQ) + '</div>' : '') +
                 (k.url ? '<div class="as"><a href="' + esc(k.url) + '" target="_blank" rel="noopener noreferrer">' +
                  esc(k.host || "官网") + ' ↗</a></div>' : ''));
    }
    if (!parts.length) { elAns.hidden = true; elAns.innerHTML = ""; return; }
    elAns.innerHTML = parts.join("");
    elAns.hidden = false;
  }

  function renderPaa(list) {
    list = list || [];
    if (!list.length) { elPaaC.hidden = true; return; }
    elPaa.innerHTML = "";
    list.forEach(function (p, i) {
      var d = document.createElement("details");
      if (i === 0) d.open = true;
      var zh = trOn && p.zh;
      var s = document.createElement("summary");
      s.textContent = zh ? zh.q : p.q;
      d.appendChild(s);
      if (p.s) {
        var t = document.createElement("p");
        t.innerHTML = mark(zh ? zh.s : p.s, curQ);
        d.appendChild(t);
      }
      if (p.u) {
        var a = document.createElement("a");
        a.className = "mini";
        a.href = "javascript:void(0)";
        a.textContent = "打开阅读 →";
        a.addEventListener("click", function (e) { e.preventDefault(); open(p.u, curQ); });
        d.appendChild(a);
      }
      elPaa.appendChild(d);
    });
    elPaaC.hidden = false;
  }

  function renderRelated(res) {
    var list = res.related || [];
    if (!list.length) { elRelC.hidden = true; return; }
    elRel.innerHTML = "";
    list.forEach(function (q) {
      var c = document.createElement("span");
      c.className = "chip";
      c.textContent = q;
      c.addEventListener("click", function () { elQ.value = q; submit(q); });
      elRel.appendChild(c);
    });
    elRelC.hidden = false;
  }

  function renderImages(list) {
    curImages = list || [];
    elI.innerHTML = "";
    elI2.hidden = true;
    elI2.textContent = "";
    elIm.hidden = curImages.length === 0;
    elIm.textContent = showImg ? "隐藏图片" : "显示图片";
    if (!curImages.length || !showImg) {
      elI.hidden = true;
      return;
    }
    curImages.forEach(function (it) {
      var f = document.createElement("figure");
      var img = document.createElement("img");
      img.loading = "lazy";
      img.decoding = "async";
      img.alt = it.a || "";
      img.src = "/api/img?" + qs({ url: it.s });
      img.addEventListener("click", function () { window.open(img.src, "_blank", "noopener"); });
      img.addEventListener("error", function () {
        f.remove();
        if (!elI.querySelector("img")) {
          elI.hidden = true;
          elI2.hidden = false;
          elI2.textContent = "有 " + curImages.length + " 张图片没能取到（原站可能限制外链，或格式不支持）。";
        }
      });
      f.appendChild(img);
      if (it.a) {
        var cap = document.createElement("figcaption");
        cap.textContent = it.a;
        f.appendChild(cap);
      }
      elI.appendChild(f);
    });
    elI.hidden = false;
  }

  function displayText(idx, b) {
    if (readerZhOn && readerZhMap && readerZhMap[idx]) return readerZhMap[idx];
    return b.n;
  }

  function renderReaderBody() {
    elB.innerHTML = "";
    curBlocks.forEach(function (b, idx) {
      var tag = b.t === "h" ? "h2" : (b.t === "li" ? "li" : (b.t === "q" ? "blockquote" : "p"));
      var el = document.createElement(tag);
      el.id = "b" + idx;
      el.innerHTML = mark(displayText(idx, b), curQ);
      elB.appendChild(el);
    });
    if (!curBlocks.length)
      elB.innerHTML = '<p>这个页面没有抽取到可读正文（可能是脚本渲染、需要登录，或内容在图片里）。</p>';
    renderToc();
  }

  function renderToc() {
    var hs = [];
    curBlocks.forEach(function (b, idx) {
      if (b.t !== "h") return;
      var label = displayText(idx, b);
      hs.push({ i: idx, n: label, lv: label.length <= 24 ? 1 : 2 });
    });
    if (hs.length < 2) { elTocBtn.hidden = true; elToc.hidden = true; elToc.innerHTML = ""; return; }
    elTocBtn.hidden = false;
    elToc.innerHTML = "";
    hs.forEach(function (h) {
      var a = document.createElement("a");
      if (h.lv === 2) a.className = "lv2";
      a.textContent = h.n;
      a.href = "javascript:void(0)";
      a.addEventListener("click", function () {
        var el = document.getElementById("b" + h.i);
        if (el) el.scrollIntoView({ behavior: "smooth", block: "start" });
      });
      elToc.appendChild(a);
    });
  }

  function readerText() {
    return curBlocks.map(function (b) {
      var lead = b.t === "li" ? "- " : (b.t === "q" ? "> " : "");
      return lead + b.n;
    }).join("\n\n");
  }

  function copyText(t) {
    if (navigator.clipboard && navigator.clipboard.writeText)
      return navigator.clipboard.writeText(t).catch(function () { return copyFallback(t); });
    return Promise.resolve(copyFallback(t));
  }
  function copyFallback(t) {
    var ta = document.createElement("textarea");
    ta.value = t;
    ta.style.position = "fixed";
    ta.style.opacity = "0";
    document.body.appendChild(ta);
    ta.select();
    try { document.execCommand("copy"); } catch (e) {}
    document.body.removeChild(ta);
  }

  // mode: 省略=正常进入（压历史+压栈）；"boot"=深链启动（只压栈）；"replay"=历史回放（都不压）
  function open(url, q, mode) {
    if (busy) return;
    busy = true;
    if (stack.length === 0) listScroll = window.scrollY || window.pageYOffset || 0;
    elReader.hidden = false;
    elList.hidden = true;
    elMoreWrap.hidden = true;
    elRelC.hidden = true;
    elT.textContent = "正在读取…";
    elM.textContent = url;
    elB.innerHTML = "";
    elL.hidden = true;
    elI.innerHTML = "";
    elI.hidden = true;
    elI2.hidden = true;
    elToc.hidden = true;
    elTocBtn.hidden = true;
    elRaw.href = url;
    elReader.scrollIntoView({ behavior: "smooth", block: "start" });
    getJSON("/api/read", { url: url }).then(function (res) {
      if (!res.ok) throw new Error(res.error || "读取失败");
      if (mode !== "replay") stack.push(url);
      // 每进一篇文章压一条历史：浏览器后退 = 回上一层，不会直接弹出搜索页
      if (mode !== "boot" && mode !== "replay") {
        var qq = curQ || q || "";
        try {
          history.pushState({ rd: 1, u: url, q: qq }, "",
            "/search?read=" + encodeURIComponent(url) + (qq ? "&q=" + encodeURIComponent(qq) : ""));
        } catch (e2) {}
      }
      curBlocks = res.blocks || [];
      curTitle = res.title || res.host || url;
      elT.textContent = curTitle;
      elM.textContent = res.url;
      elRaw.href = res.url;
      readerZhMap = null;
      readerZhOn = false;
      elTrBtn.hidden = !curBlocks.length;
      elTrBtn.textContent = "译成中文";
      renderReaderBody();
      renderImages(res.images || []);
      if (res.links && res.links.length) {
        elL.hidden = false;
        elL.innerHTML = "<h4>页面内链接</h4>";
        res.links.forEach(function (l) {
          var a = document.createElement("a");
          a.textContent = l.t;
          a.href = "javascript:void(0)";
          a.addEventListener("click", function () { open(l.u, q || curQ); });
          elL.appendChild(a);
        });
      } else {
        elL.hidden = true;
      }
      say("已读取 " + curBlocks.length + " 段正文" +
          ((res.images && res.images.length) ? " · " + res.images.length + " 张图" : "") +
          " · " + res.ms + " ms");
    }).catch(function (e) {
      if (e.auth) { elT.textContent = "需要访问口令"; say("需要访问口令，请在页面下方输入", true); return; }
      elT.textContent = "读取失败";
      elB.innerHTML = '<p>' + esc(e.message) + '</p>';
      say(e.message, true);
    }).then(function () { busy = false; });
  }

  $("sf").addEventListener("submit", function (e) {
    e.preventDefault();
    submit(elQ.value);
  });

  $("tf").addEventListener("submit", function (e) {
    e.preventDefault();
    token = elTk.value.trim();
    localStorage.setItem(KEY, token);
    elToken.hidden = true;
    if (curQ) submit(curQ);
  });

  elTr.addEventListener("change", function () {
    trOn = elTr.checked;
    localStorage.setItem("gw_tr", trOn ? "1" : "0");
    if (curItems.length) {
      renderList(curItems, false);
      renderPaa(curPaa);
      if (trOn) { maybeTranslate(curItems); maybeTranslatePaa(curPaa); }
    }
    if (!elReader.hidden) renderReaderBody();
  });

  elTrBtn.addEventListener("click", function () {
    if (trBusy) return;
    if (readerZhMap) {
      readerZhOn = !readerZhOn;
      elTrBtn.textContent = readerZhOn ? "看原文" : "译成中文";
      renderReaderBody();
      return;
    }
    if (!curBlocks.length) return;
    var idxs = [], texts = [];
    curBlocks.forEach(function (b, i) {
      if (b.n && b.n.trim()) { idxs.push(i); texts.push(b.n); }
    });
    if (!texts.length) return;
    trBusy = true;
    var map = {}, done = 0;
    elTrBtn.textContent = "翻译中 0/" + texts.length;
    function step() {
      if (done >= texts.length) {
        readerZhMap = map;
        readerZhOn = true;
        trBusy = false;
        elTrBtn.textContent = "看原文";
        renderReaderBody();
        say("已把 " + texts.length + " 段译成中文");
        return;
      }
      var base = done;
      var chunk = texts.slice(done, done + 16);
      done += chunk.length;
      translateTexts(chunk).then(function (out) {
        out.forEach(function (t, i) { if (t) map[idxs[base + i]] = t; });
        elTrBtn.textContent = "翻译中 " + Math.min(done, texts.length) + "/" + texts.length;
        step();
      }).catch(function (e) {
        trBusy = false;
        elTrBtn.textContent = "译成中文";
        say("翻译失败：" + e.message, true);
      });
    }
    step();
  });

  elTbs.addEventListener("change", function () { if (curQ) submit(curQ); });
  elSite.addEventListener("keydown", function (e) {
    if (e.key === "Enter") { e.preventDefault(); if (curQ || elQ.value.trim()) submit(elQ.value); }
  });

  elMore.addEventListener("click", function () { fetchPage(curPage + 1, true); });

  elIm.addEventListener("click", function () {
    showImg = !showImg;
    localStorage.setItem(IMG_KEY, showImg ? "1" : "0");
    renderImages(curImages);
  });

  elTocBtn.addEventListener("click", function () { elToc.hidden = !elToc.hidden; });

  elDark.addEventListener("click", function () {
    dark = !dark;
    document.body.classList.toggle("dark", dark);
    localStorage.setItem(DARK_KEY, dark ? "1" : "0");
  });

  function setFs(delta) {
    fontSize = Math.min(22, Math.max(13, Math.round((fontSize + delta) * 10) / 10));
    elB.style.fontSize = fontSize + "px";
    localStorage.setItem(FS_KEY, String(fontSize));
    say("正文字号 " + fontSize + "px");
  }
  $("fsUp").addEventListener("click", function () { setFs(1); });
  $("fsDown").addEventListener("click", function () { setFs(-1); });

  elCopy.addEventListener("click", function () {
    if (!curBlocks.length) return;
    copyText(curTitle + "\n" + elRaw.href + "\n\n" + readerText())
      .then(function () { say("已复制全文（" + curBlocks.length + " 段）"); });
  });

  elMd.addEventListener("click", function () {
    if (!curBlocks.length) return;
    var md = "# " + curTitle + "\n\n> " + elRaw.href + "\n\n" +
      curBlocks.map(function (b) {
        if (b.t === "h") return "## " + b.n;
        if (b.t === "li") return "- " + b.n;
        if (b.t === "q") return "> " + b.n;
        return b.n;
      }).join("\n\n");
    var blob = new Blob([md], { type: "text/markdown;charset=utf-8" });
    var a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = (curTitle || "page").replace(/[\\/:*?"<>|]+/g, "_").slice(0, 80) + ".md";
    document.body.appendChild(a);
    a.click();
    setTimeout(function () { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
    say("已导出 Markdown");
  });

  // 回到列表时恢复阅读前的滚动位置（等一帧，避免列表还没撑开就被截断到 0）
  function restoreListScroll() {
    var y = listScroll || 0;
    requestAnimationFrame(function () {
      window.scrollTo(0, y);
      requestAnimationFrame(function () { window.scrollTo(0, y); });
    });
  }

  function closeReader(msg) {
    stack = [];
    if (curQ) { try { history.replaceState(null, "", "/search?q=" + encodeURIComponent(curQ)); } catch (e) {} }
    elReader.hidden = true;
    elList.hidden = false;
    elMoreWrap.hidden = !hasMore;
    elRelC.hidden = !(elRel.children.length);
    restoreListScroll();
    if (msg) say(msg);
  }

  // 浏览器后退：人在阅读页时退回上一层/结果列表，不会直接离开搜索页
  window.addEventListener("popstate", function () {
    if (!elReader.hidden && stack.length > 1) {
      stack.pop();
      open(stack[stack.length - 1], curQ, "replay");
      return;
    }
    // 回到列表状态（无论刚才是否在阅读页），避免停在一个空白页
    closeReader(elReader.hidden ? "" : "已返回结果列表");
  });

  elBack.addEventListener("click", function () {
    if (history.state && history.state.rd) { history.back(); return; }
    if (stack.length > 1) { stack.pop(); open(stack[stack.length - 1], curQ, "replay"); }
    else closeReader("已返回结果列表");
  });

  document.addEventListener("keydown", function (e) {
    var tag = (e.target.tagName || "").toLowerCase();
    var typing = tag === "input" || tag === "textarea" || tag === "select";
    if (e.key === "/" && !typing) { e.preventDefault(); elQ.focus(); elQ.select(); }
    else if (e.key === "Escape") {
      if (typing) { elQ.blur(); }
      else if (!elReader.hidden) { elBack.click(); }
    }
  });

  renderHist();

  var params = new URLSearchParams(location.search);
  var initRead = params.get("read");
  var init = params.get("q");
  if (initRead) {
    open(initRead, init || "", "boot");
    // 深链直接从文章进来时，顺手把背后的结果列表也查好，返回时不会是空白页
    if (init) {
      curQ = init;
      elQ.value = init;
      saveHist(init);
      (function fillList() {
        if (busy) { setTimeout(fillList, 150); return; }
        fetchPage(1, false);
      })();
    }
  } else if (init) { elQ.value = init; submit(init); }
})();
</script>
</body>
</html>)SPAGE";

// ============ 双色球数据层：内嵌历史 + 每次请求前同步最新开奖 ============
struct Draw
{
    std::string issue; // 期号，如 26140
    std::string date;  // 开奖日期，如 2026-12-06
    int red[6];
    int blue;
};

static std::vector<Draw> g_rows;      // 当前数据集（按期号升序）
static std::mutex g_mtx;              // 保护 g_rows 及下面的同步状态
static bool g_synced = false;         // 是否成功同步过
static std::time_t g_lastSync = 0;    // 上次尝试同步的时间
static std::string g_syncSource;      // 上次成功的数据源名称
static std::string g_syncError;       // 上次失败原因
static int g_syncAdded = 0;           // 上次新增期数

static const int SYNC_TTL_SEC = 60;   // 同一进程内 60 秒内不重复请求上游

static std::string trim(const std::string &s)
{
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos)
        return "";
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

static std::string jsonEscape(const std::string &s)
{
    std::string o;
    for (unsigned char c : s)
    {
        if (c == '"' || c == '\\')
        {
            o += '\\';
            o += (char)c;
        }
        else if (c < 0x20)
            continue;
        else
            o += (char)c;
    }
    return o;
}

static bool validDraw(const Draw &d)
{
    if (d.issue.size() < 4 || d.issue.size() > 10)
        return false;
    for (char c : d.issue)
        if (!std::isdigit((unsigned char)c))
            return false;
    if (d.blue < 1 || d.blue > 16)
        return false;
    for (int i = 0; i < 6; i++)
        if (d.red[i] < 1 || d.red[i] > 33)
            return false;
    for (int i = 0; i < 6; i++)
        for (int j = i + 1; j < 6; j++)
            if (d.red[i] == d.red[j])
                return false;
    return true;
}

static void sortReds(Draw &d)
{
    std::sort(d.red, d.red + 6);
}

// 解析 ["期号","日期",红1..红6,蓝] 形式的 JSON 数组（内嵌数据与本地缓存共用）
static void parseRowsJson(const std::string &json, std::vector<Draw> &out)
{
    size_t p = 0;
    while (p < json.size())
    {
        size_t start = json.find('[', p);
        if (start == std::string::npos)
            break;
        // 跳过外层数组的 '['（紧跟行首 '[' 会被这里当成 token 起点，交给下面的循环忽略）
        size_t q = start + 1;
        size_t end = json.find(']', q);
        if (end == std::string::npos)
            break;

        std::vector<std::string> tok;
        while (q < end)
        {
            char c = json[q];
            if (c == '"')
            {
                size_t s = q + 1;
                size_t e = json.find('"', s);
                if (e == std::string::npos)
                    break;
                tok.push_back(json.substr(s, e - s));
                q = e + 1;
            }
            else if (std::isdigit((unsigned char)c))
            {
                size_t s = q;
                while (q < end && std::isdigit((unsigned char)json[q]))
                    q++;
                tok.push_back(json.substr(s, q - s));
            }
            else
                q++;
        }

        if (tok.size() >= 9)
        {
            Draw d;
            d.issue = tok[0];
            d.date = tok[1];
            for (int i = 0; i < 6; i++)
                d.red[i] = std::atoi(tok[2 + i].c_str());
            d.blue = std::atoi(tok[8].c_str());
            sortReds(d);
            if (validDraw(d))
                out.push_back(d);
        }
        p = end + 1;
    }
}

// 合并：同一期号以上游数据为准，返回新增期数
static int mergeRows(std::vector<Draw> &dst, const std::vector<Draw> &src)
{
    int added = 0;
    for (const auto &d : src)
    {
        bool found = false;
        for (auto &x : dst)
        {
            if (x.issue == d.issue)
            {
                x = d;
                found = true;
                break;
            }
        }
        if (!found)
        {
            dst.push_back(d);
            added++;
        }
    }
    std::sort(dst.begin(), dst.end(), [](const Draw &a, const Draw &b)
              { return std::strtoul(a.issue.c_str(), nullptr, 10) <
                       std::strtoul(b.issue.c_str(), nullptr, 10); });
    return added;
}

// ---- HTTP 拉取 ----
static size_t writeCb(char *ptr, size_t size, size_t nmemb, void *ud)
{
    ((std::string *)ud)->append(ptr, size * nmemb);
    return size * nmemb;
}

static bool httpGet(const std::string &url, std::string &out)
{
    CURL *h = curl_easy_init();
    if (!h)
        return false;
    out.clear();
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &out);
    curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, 3500L);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT_MS, 2500L);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(h, CURLOPT_USERAGENT,
                     "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
                     "(KHTML, like Gecko) Chrome/120.0 Safari/537.36");
    struct curl_slist *hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Referer: https://www.cwl.gov.cn/");
    hdrs = curl_slist_append(hdrs, "Accept: */*");
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, hdrs);

    CURLcode rc = curl_easy_perform(h);
    long code = 0;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(h);
    return rc == CURLE_OK && code == 200;
}

// 解析中国福彩网 JSON
static bool parseCwl(const std::string &body, std::vector<Draw> &out)
{
    size_t p = 0;
    while ((p = body.find("\"code\":\"", p)) != std::string::npos)
    {
        size_t codeStart = p + 8;
        size_t codeEnd = body.find('"', codeStart);
        if (codeEnd == std::string::npos)
            break;
        std::string code = body.substr(codeStart, codeEnd - codeStart);

        size_t dp = body.find("\"date\":\"", codeEnd);
        size_t rp = body.find("\"red\":\"", codeEnd);
        size_t bp = body.find("\"blue\":\"", codeEnd);
        if (dp == std::string::npos || rp == std::string::npos || bp == std::string::npos)
            break;

        size_t de = body.find('"', dp + 8);
        size_t re = body.find('"', rp + 7);
        size_t be = body.find('"', bp + 8);
        if (de == std::string::npos || re == std::string::npos || be == std::string::npos)
            break;

        Draw d;
        // 官方期号是 7 位（2026140），本站统一用 5 位（26140）
        if (code.size() >= 7 && code.compare(0, 2, "20") == 0)
            d.issue = code.substr(2);
        else
            d.issue = code;

        d.date = body.substr(dp + 8, de - dp - 8);
        size_t par = d.date.find('(');
        if (par != std::string::npos)
            d.date = d.date.substr(0, par);

        std::string reds = body.substr(rp + 7, re - rp - 7);
        std::string blue = body.substr(bp + 8, be - bp - 8);

        int n = 0;
        size_t s = 0;
        while (n < 6 && s < reds.size())
        {
            size_t e = reds.find(',', s);
            if (e == std::string::npos)
                e = reds.size();
            d.red[n++] = std::atoi(trim(reds.substr(s, e - s)).c_str());
            s = e + 1;
        }
        d.blue = std::atoi(trim(blue).c_str());

        if (n == 6)
        {
            sortReds(d);
            if (validDraw(d))
                out.push_back(d);
        }
        p = be;
    }
    return !out.empty();
}

static std::string stripComments(const std::string &s)
{
    std::string o;
    size_t p = 0;
    while (true)
    {
        size_t a = s.find("<!--", p);
        if (a == std::string::npos)
        {
            o += s.substr(p);
            break;
        }
        o += s.substr(p, a - p);
        size_t b = s.find("-->", a);
        if (b == std::string::npos)
            break;
        p = b + 3;
    }
    return o;
}

// 解析 500 彩票网历史页表格（数字为 ASCII，无需转 GBK）
static bool parse500(const std::string &bodyIn, std::vector<Draw> &out)
{
    std::string body = stripComments(bodyIn);
    size_t p = 0;
    while ((p = body.find("t_tr1", p)) != std::string::npos)
    {
        size_t trEnd = body.find("</tr>", p);
        if (trEnd == std::string::npos)
            break;

        std::vector<std::string> f;
        size_t q = p;
        while (q < trEnd)
        {
            size_t td = body.find("<td", q);
            if (td == std::string::npos || td > trEnd)
                break;
            size_t gt = body.find('>', td);
            size_t close = body.find("</td>", gt);
            if (gt == std::string::npos || close == std::string::npos || close > trEnd)
                break;
            f.push_back(trim(body.substr(gt + 1, close - gt - 1)));
            q = close + 5;
        }

        if (f.size() >= 9)
        {
            Draw d;
            d.issue = f[0];
            for (int i = 0; i < 6; i++)
                d.red[i] = std::atoi(f[1 + i].c_str());
            d.blue = std::atoi(f[7].c_str());
            // 日期形如 2026-12-06，通常在最后一列
            for (auto it = f.rbegin(); it != f.rend(); ++it)
            {
                if (it->size() == 10 && it->at(4) == '-' && it->at(7) == '-')
                {
                    d.date = *it;
                    break;
                }
            }
            sortReds(d);
            if (validDraw(d))
                out.push_back(d);
        }
        p = trEnd + 5;
    }
    return !out.empty();
}

// 依次尝试数据源，成功即返回
static bool fetchUpstream(std::vector<Draw> &out, std::string &source)
{
    struct Src
    {
        const char *name;
        const char *url;
        bool isCwl;
    };
    static const Src sources[] = {
        {"中国福彩网",
         "https://www.cwl.gov.cn/cwl_admin/front/cwlkj/search/kjxx/findDrawNotice"
         "?name=ssq&issueCount=10&pageNo=1&pageSize=10",
         true},
        {"500彩票网", "https://datachart.500.com/ssq/history/newinc/history.php?limit=10&sort=0",
         false},
    };

    // 允许用环境变量调整顺序（如 SSQ_PREFER=500），便于某个源不可用时切换
    const char *prefer = std::getenv("SSQ_PREFER");
    int order[2] = {0, 1};
    if (prefer && std::strstr(prefer, "500"))
        std::swap(order[0], order[1]);

    for (int i = 0; i < 2; i++)
    {
        const Src &s = sources[order[i]];
        std::string body;
        if (!httpGet(s.url, body))
            continue;
        std::vector<Draw> got;
        bool ok = s.isCwl ? parseCwl(body, got) : parse500(body, got);
        if (ok && !got.empty())
        {
            out = got;
            source = s.name;
            return true;
        }
    }
    return false;
}

// ---- 本地缓存（容器无持久卷时只是加速，丢了会重新拉） ----
static std::string cachePath()
{
    const char *e = std::getenv("SSQ_CACHE");
    return e && *e ? std::string(e) : std::string("./ssq_cache.json");
}

static void saveCacheLocked()
{
    std::string json = "[";
    for (size_t i = 0; i < g_rows.size(); i++)
    {
        const Draw &d = g_rows[i];
        if (i)
            json += ",";
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[\"%s\",\"%s\",%d,%d,%d,%d,%d,%d,%d]", d.issue.c_str(),
                      d.date.c_str(), d.red[0], d.red[1], d.red[2], d.red[3], d.red[4], d.red[5],
                      d.blue);
        json += buf;
    }
    json += "]";

    std::string path = cachePath();
    std::string tmp = path + ".tmp";
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f)
        return;
    f << json;
    f.close();
    if (std::rename(tmp.c_str(), path.c_str()) != 0)
        std::remove(tmp.c_str());
}

static void loadCacheLocked()
{
    std::ifstream f(cachePath(), std::ios::binary);
    if (!f)
        return;
    std::string json((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (json.empty())
        return;
    std::vector<Draw> cached;
    parseRowsJson(json, cached);
    if (!cached.empty())
        mergeRows(g_rows, cached);
}

// ---- 同步入口：每个页面请求前调用 ----
static void ensureFresh(bool force)
{
    std::lock_guard<std::mutex> lk(g_mtx);
    std::time_t now = std::time(nullptr);
    if (!force && g_lastSync && now - g_lastSync < SYNC_TTL_SEC)
        return;

    std::vector<Draw> fresh;
    std::string source;
    g_lastSync = now;
    if (fetchUpstream(fresh, source))
    {
        g_syncAdded = mergeRows(g_rows, fresh);
        g_syncSource = source;
        g_syncError.clear();
        g_synced = true;
        saveCacheLocked();
    }
    else
    {
        g_syncError = "无法连接开奖数据源（中国福彩网 / 500彩票网）";
        g_syncAdded = 0;
    }
}

static std::string rowsJsonLocked()
{
    std::string out = "[";
    for (size_t i = 0; i < g_rows.size(); i++)
    {
        const Draw &d = g_rows[i];
        if (i)
            out += ",";
        char buf[160];
        std::snprintf(buf, sizeof(buf), "[\"%s\",\"%s\",%d,%d,%d,%d,%d,%d,%d]", d.issue.c_str(),
                      d.date.c_str(), d.red[0], d.red[1], d.red[2], d.red[3], d.red[4], d.red[5],
                      d.blue);
        out += buf;
    }
    out += "]";
    return out;
}

static std::string syncJsonLocked()
{
    char tbuf[32] = "";
    if (g_lastSync)
    {
        std::tm tm{};
        localtime_r(&g_lastSync, &tm);
        std::strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", &tm);
    }
    std::string latest = g_rows.empty() ? "" : g_rows.back().issue;

    std::ostringstream oss;
    oss << "{\"rows\":" << rowsJsonLocked() << ",\"sync\":{"
        << "\"ok\":" << (g_synced ? "true" : "false")
        << ",\"source\":\"" << jsonEscape(g_syncSource) << "\""
        << ",\"error\":\"" << jsonEscape(g_syncError) << "\""
        << ",\"added\":" << g_syncAdded
        << ",\"total\":" << g_rows.size()
        << ",\"latest\":\"" << latest << "\""
        << ",\"time\":\"" << tbuf << "\""
        << "}}";
    return oss.str();
}

// ============ 网页搜索 / 阅读 网关 ============
// 只做"服务端代取内容"：服务器取回页面、抽成文本给你看，不提供 SOCKS/VPN 代理能力。

static std::atomic<int> g_inflight{0};
static const int GW_MAX_INFLIGHT = 12;   // 并发上限
static const int GW_RATE_PER_MIN = 40;   // 每 IP 每分钟请求数

struct RateLimiter
{
    std::mutex m;
    std::map<std::string, std::deque<std::time_t>> hits;
    bool allow(const std::string &ip)
    {
        std::lock_guard<std::mutex> lk(m);
        std::time_t now = std::time(nullptr);
        auto &dq = hits[ip];
        while (!dq.empty() && now - dq.front() > 60)
            dq.pop_front();
        if ((int)dq.size() >= GW_RATE_PER_MIN)
            return false;
        dq.push_back(now);
        if (hits.size() > 4096)
        {
            for (auto it = hits.begin(); it != hits.end();)
            {
                if (it->second.empty() || now - it->second.back() > 300)
                    it = hits.erase(it);
                else
                    ++it;
            }
        }
        return true;
    }
};
static RateLimiter g_rl;

// ---- 文本工具 ----
static std::string toLowerStr(std::string s)
{
    for (auto &c : s)
        c = (char)std::tolower((unsigned char)c);
    return s;
}

static std::string collapseWs(const std::string &s)
{
    std::string o;
    bool sp = false;
    for (unsigned char c : s)
    {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v')
        {
            sp = true;
            continue;
        }
        if (sp && !o.empty())
            o += ' ';
        sp = false;
        o += (char)c;
    }
    return o;
}

static std::string urlDecode(const std::string &s)
{
    std::string o;
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] == '%' && i + 2 < s.size())
        {
            auto hx = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return -1;
            };
            int h = hx(s[i + 1]), l = hx(s[i + 2]);
            if (h >= 0 && l >= 0)
            {
                o += (char)(h * 16 + l);
                i += 2;
                continue;
            }
        }
        else if (s[i] == '+')
        {
            o += ' ';
            continue;
        }
        o += s[i];
    }
    return o;
}

static std::string urlEncode(const std::string &s)
{
    static const char *hex = "0123456789ABCDEF";
    std::string o;
    for (unsigned char c : s)
    {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            o += (char)c;
        else if (c == ' ')
            o += '+';
        else
        {
            o += '%';
            o += hex[c >> 4];
            o += hex[c & 15];
        }
    }
    return o;
}

static std::string htmlUnescape(const std::string &in)
{
    std::string o;
    for (size_t i = 0; i < in.size(); i++)
    {
        if (in[i] != '&')
        {
            o += in[i];
            continue;
        }
        size_t sc = in.find(';', i);
        if (sc == std::string::npos || sc - i > 10)
        {
            o += '&';
            continue;
        }
        std::string ent = in.substr(i + 1, sc - i - 1);
        std::string rep;
        bool ok = true;
        if (ent == "amp") rep = "&";
        else if (ent == "lt") rep = "<";
        else if (ent == "gt") rep = ">";
        else if (ent == "quot") rep = "\"";
        else if (ent == "apos" || ent == "#39") rep = "'";
        else if (ent == "nbsp" || ent == "ensp" || ent == "emsp" || ent == "thinsp") rep = " ";
        else if (ent == "copy") rep = "©";
        else if (ent == "reg") rep = "®";
        else if (ent == "trade") rep = "™";
        else if (ent == "mdash") rep = "—";
        else if (ent == "ndash") rep = "–";
        else if (ent == "hellip") rep = "…";
        else if (ent == "middot") rep = "·";
        else if (ent == "bull") rep = "•";
        else if (ent == "lsquo") rep = "‘";
        else if (ent == "rsquo") rep = "’";
        else if (ent == "ldquo") rep = "“";
        else if (ent == "rdquo") rep = "”";
        else if (ent == "laquo") rep = "«";
        else if (ent == "raquo") rep = "»";
        else if (ent == "deg") rep = "°";
        else if (ent == "times") rep = "×";
        else if (ent == "divide") rep = "÷";
        else if (ent == "permil") rep = "‰";
        else if (ent == "euro") rep = "€";
        else if (ent == "pound") rep = "£";
        else if (ent == "yen") rep = "¥";
        else if (ent == "sect") rep = "§";
        else if (ent == "para") rep = "¶";
        else if (ent == "plusmn") rep = "±";
        else if (ent == "frac12") rep = "½";
        else if (ent == "frac14") rep = "¼";
        else if (ent == "frac34") rep = "¾";
        else if (ent == "sup2") rep = "²";
        else if (ent == "sup3") rep = "³";
        else if (ent == "micro") rep = "µ";
        else if (ent.size() > 1 && ent[0] == '#')
        {
            long cp = 0;
            if (ent[1] == 'x' || ent[1] == 'X')
            {
                for (size_t k = 2; k < ent.size(); k++)
                {
                    char c = ent[k];
                    if (c >= '0' && c <= '9') cp = cp * 16 + (c - '0');
                    else if (c >= 'a' && c <= 'f') cp = cp * 16 + (c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F') cp = cp * 16 + (c - 'A' + 10);
                    else { ok = false; break; }
                }
            }
            else
            {
                for (size_t k = 1; k < ent.size(); k++)
                {
                    char c = ent[k];
                    if (c >= '0' && c <= '9') cp = cp * 10 + (c - '0');
                    else { ok = false; break; }
                }
            }
            if (ok && cp > 0 && cp < 0x110000)
            {
                if (cp < 0x80)
                    rep += (char)cp;
                else if (cp < 0x800)
                {
                    rep += (char)(0xC0 | (cp >> 6));
                    rep += (char)(0x80 | (cp & 0x3F));
                }
                else if (cp < 0x10000)
                {
                    rep += (char)(0xE0 | (cp >> 12));
                    rep += (char)(0x80 | ((cp >> 6) & 0x3F));
                    rep += (char)(0x80 | (cp & 0x3F));
                }
                else
                {
                    rep += (char)(0xF0 | (cp >> 18));
                    rep += (char)(0x80 | ((cp >> 12) & 0x3F));
                    rep += (char)(0x80 | ((cp >> 6) & 0x3F));
                    rep += (char)(0x80 | (cp & 0x3F));
                }
            }
            else
                ok = false;
        }
        else
            ok = false;

        if (!ok)
        {
            o += "&";
            continue;
        }
        o += rep;
        i = sc;
    }
    return o;
}

static std::string stripTags(const std::string &in)
{
    std::string o;
    bool inTag = false;
    for (size_t i = 0; i < in.size(); i++)
    {
        char c = in[i];
        if (!inTag && c == '<')
        {
            if (in.compare(i, 4, "<!--") == 0)
            {
                size_t e = in.find("-->", i);
                i = (e == std::string::npos) ? in.size() : e + 2;
                continue;
            }
            inTag = true;
            continue;
        }
        if (inTag)
        {
            if (c == '>')
            {
                inTag = false;
                o += ' ';
            }
            continue;
        }
        o += c;
    }
    return collapseWs(htmlUnescape(o));
}

// 取标签内的属性值（tag 为完整标签文本）
static std::string attrOf(const std::string &tag, const std::string &name)
{
    std::string low = toLowerStr(tag);
    std::string key = " " + name + "=";
    size_t p = low.find(key);
    if (p == std::string::npos)
    {
        key = "\t" + name + "=";
        p = low.find(key);
    }
    if (p == std::string::npos)
        return "";
    size_t v = p + key.size();
    if (v >= tag.size())
        return "";
    char q = tag[v];
    if (q == '"' || q == '\'')
    {
        size_t e = tag.find(q, v + 1);
        if (e == std::string::npos)
            return "";
        return htmlUnescape(tag.substr(v + 1, e - v - 1));
    }
    size_t e = v;
    while (e < tag.size() && !std::isspace((unsigned char)tag[e]) && tag[e] != '>')
        e++;
    return htmlUnescape(tag.substr(v, e - v));
}

static std::string base64UrlDecode(const std::string &s)
{
    static const std::string tbl =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    uint32_t val = 0; // 无符号并截断：bits 始终 < 14，留 24 位足够，避免有符号左移溢出
    int bits = 0;
    for (char c : s)
    {
        if (c == '=')
            break;
        char m = (c == '-') ? '+' : (c == '_' ? '/' : c);
        size_t p = tbl.find(m);
        if (p == std::string::npos)
            continue;
        val = ((val << 6) | (uint32_t)p) & 0xFFFFFF;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            o += (char)((val >> bits) & 0xFF);
        }
    }
    return o;
}

// ---- URL 解析与拼接 ----
struct UrlParts
{
    std::string scheme, host, port, path;
};

static bool parseUrl(const std::string &u, UrlParts &p)
{
    size_t sp = u.find("://");
    if (sp == std::string::npos)
        return false;
    p.scheme = toLowerStr(u.substr(0, sp));
    if (p.scheme != "http" && p.scheme != "https")
        return false;
    size_t rest = sp + 3;
    size_t slash = u.find('/', rest);
    std::string hostport = (slash == std::string::npos) ? u.substr(rest) : u.substr(rest, slash - rest);
    p.path = (slash == std::string::npos) ? "/" : u.substr(slash);
    size_t at = hostport.find('@');
    if (at != std::string::npos)
        hostport = hostport.substr(at + 1);
    if (hostport.empty())
        return false;
    if (hostport[0] == '[')
    {
        size_t rb = hostport.find(']');
        if (rb == std::string::npos)
            return false;
        p.host = hostport.substr(1, rb - 1);
        if (rb + 1 < hostport.size() && hostport[rb + 1] == ':')
            p.port = hostport.substr(rb + 2);
    }
    else
    {
        size_t colon = hostport.rfind(':');
        if (colon != std::string::npos)
        {
            p.host = hostport.substr(0, colon);
            p.port = hostport.substr(colon + 1);
        }
        else
            p.host = hostport;
    }
    if (p.host.empty())
        return false;
    return true;
}

static std::string originOf(const UrlParts &p)
{
    return p.scheme + "://" + p.host + (p.port.empty() ? "" : ":" + p.port);
}

static std::string joinUrl(const std::string &base, const std::string &href)
{
    std::string h = trim(href);
    if (h.empty())
        return "";
    if (h.rfind("http://", 0) == 0 || h.rfind("https://", 0) == 0)
        return h;
    UrlParts b;
    if (!parseUrl(base, b))
        return "";
    if (h.rfind("//", 0) == 0)
        return b.scheme + ":" + h;
    if (h[0] == '/')
        return originOf(b) + h;
    if (h[0] == '#')
        return "";
    std::string dir = b.path;
    size_t sl = dir.rfind('/');
    dir = (sl == std::string::npos) ? "/" : dir.substr(0, sl + 1);
    return originOf(b) + dir + h;
}

static std::string hostOf(const std::string &u)
{
    UrlParts p;
    if (!parseUrl(u, p))
        return "";
    return p.host;
}

// ---- SSRF 防护 ----
static bool isForbiddenV4(uint32_t ip)
{
    auto in = [ip](uint32_t net, int bits) {
        uint32_t mask = (bits == 0) ? 0u : (0xFFFFFFFFu << (32 - bits));
        return (ip & mask) == net;
    };
    return in(0x00000000u, 8) ||   // 0/8
           in(0x0A000000u, 8) ||   // 10/8
           in(0x64400000u, 10) ||  // 100.64/10 CGNAT
           in(0x7F000000u, 8) ||   // 127/8
           in(0xA9FE0000u, 16) ||  // 169.254/16 云元数据
           in(0xAC100000u, 12) ||  // 172.16/12
           in(0xC0A80000u, 16) ||  // 192.168/16
           in(0xC0000000u, 24) ||  // 192.0.0/24
           in(0xC0000200u, 24) ||  // 192.0.2/24
           in(0xC6336400u, 24) ||  // 198.51.100/24
           in(0xCB007100u, 24) ||  // 203.0.113/24
           in(0xC6120000u, 15) ||  // 198.18/15
           in(0xE0000000u, 4) ||   // 224/4 组播
           in(0xF0000000u, 4);     // 240/4 保留
}

static bool isForbiddenV6(const unsigned char *b)
{
    static const unsigned char lo[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
    bool allZero = true, loop = true;
    for (int i = 0; i < 16; i++)
    {
        if (b[i]) allZero = false;
        if (b[i] != lo[i]) loop = false;
    }
    if (allZero || loop) return true;                        // :: 与 ::1
    if ((b[0] & 0xFE) == 0xFC) return true;                  // fc00::/7
    if (b[0] == 0xFE && (b[1] & 0xC0) == 0x80) return true;  // fe80::/10
    if (b[0] == 0xFF) return true;                           // ff00::/8
    bool mapped = true;
    for (int i = 0; i < 10; i++)
        if (b[i]) { mapped = false; break; }
    if (mapped && b[10] == 0xFF && b[11] == 0xFF)
    {
        uint32_t ip = ((uint32_t)b[12] << 24) | ((uint32_t)b[13] << 16) |
                      ((uint32_t)b[14] << 8) | b[15];
        return isForbiddenV4(ip);
    }
    return false;
}

static bool hostAllowed(const std::string &host)
{
    std::string h = toLowerStr(host);
    if (h.empty())
        return false;
    // 仅本地自测用：放开内网/回环限制（线上不要设置）
    // 只有值为非空才放开（空字符串等于没设）
    const char *allowPrivate = std::getenv("GW_ALLOW_PRIVATE");
    if (allowPrivate && *allowPrivate)
        return true;
    if (h == "localhost" || h == "localhost.localdomain" || h == "metadata.google.internal")
        return false;
    auto endsWith = [&h](const char *suf) {
        size_t n = std::strlen(suf);
        return h.size() >= n && h.compare(h.size() - n, n, suf) == 0;
    };
    if (endsWith(".local") || endsWith(".internal") || endsWith(".localhost") || endsWith(".home"))
        return false;

    // IP 字面量：直接判断，避免依赖解析
    unsigned char buf[16];
    if (inet_pton(AF_INET, h.c_str(), buf) == 1)
    {
        uint32_t ip = ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16) |
                      ((uint32_t)buf[2] << 8) | buf[3];
        return !isForbiddenV4(ip);
    }
    if (inet_pton(AF_INET6, h.c_str(), buf) == 1)
        return !isForbiddenV6(buf);

    // 域名：解析后逐个地址校验，挡住指向内网的域名
    struct addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *res = nullptr;
    if (getaddrinfo(h.c_str(), nullptr, &hints, &res) != 0 || !res)
        return false;
    bool ok = true;
    for (struct addrinfo *ai = res; ai; ai = ai->ai_next)
    {
        if (ai->ai_family == AF_INET)
        {
            auto *sa = (struct sockaddr_in *)ai->ai_addr;
            if (isForbiddenV4(ntohl(sa->sin_addr.s_addr))) { ok = false; break; }
        }
        else if (ai->ai_family == AF_INET6)
        {
            auto *sa = (struct sockaddr_in6 *)ai->ai_addr;
            if (isForbiddenV6(sa->sin6_addr.s6_addr)) { ok = false; break; }
        }
    }
    freeaddrinfo(res);
    return ok;
}

// ---- 抓取 ----
struct FetchResult
{
    bool ok = false;
    long status = 0;
    std::string body, ctype, location, error, finalUrl;
    bool tooBig = false;
};

struct CapBuf
{
    std::string s;
    size_t max = 0;
    bool over = false;
};

static size_t capWrite(char *p, size_t sz, size_t n, void *ud)
{
    auto *b = (CapBuf *)ud;
    size_t len = sz * n;
    if (b->s.size() + len > b->max)
    {
        b->over = true;
        return 0;
    }
    b->s.append(p, len);
    return len;
}

struct HdrCtx
{
    std::string ctype, location;
};

static std::string hdrField(const std::string &line, const char *name)
{
    std::string low = toLowerStr(line);
    std::string key = std::string(name) + ":";
    if (low.rfind(key, 0) != 0)
        return "";
    return trim(line.substr(key.size()));
}

static size_t hdrCb(char *p, size_t sz, size_t n, void *ud)
{
    auto *h = (HdrCtx *)ud;
    std::string line(p, sz * n);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
        line.pop_back();
    std::string ct = hdrField(line, "content-type");
    if (!ct.empty())
        h->ctype = ct;
    std::string loc = hdrField(line, "location");
    if (!loc.empty())
        h->location = loc;
    return sz * n;
}

static FetchResult fetchOnce(const std::string &url, size_t maxBytes, long timeoutMs,
                            CURL *reuse = nullptr,
                            const std::string &referer = "",
                            const std::string &accept = "text/html,application/xhtml+xml,*/*;q=0.8",
                            const std::string &acceptLang = "zh-CN,zh;q=0.9,en;q=0.8")
{
    FetchResult r;
    bool own = (reuse == nullptr);
    CURL *h = own ? curl_easy_init() : reuse;
    if (!h)
    {
        r.error = "初始化请求失败";
        return r;
    }
    if (!own)
        curl_easy_reset(h); // reset 会保留连接池与 cookie
    CapBuf buf;
    buf.max = maxBytes;
    HdrCtx hc;

    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, capWrite);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &buf);
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, hdrCb);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, &hc);
    curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, timeoutMs);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT_MS, 4000L);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L); // 重定向逐跳自己跟，每跳都校验
    curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_COOKIEFILE, ""); // 启用内存 cookie，跨跳保留会话
    curl_easy_setopt(h, CURLOPT_USERAGENT,
                     "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
                     "(KHTML, like Gecko) Chrome/120.0 Safari/537.36");
    struct curl_slist *hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, ("Accept: " + accept).c_str());
    hdrs = curl_slist_append(hdrs, ("Accept-Language: " + acceptLang).c_str());
    // 防盗链：有些站点只认 Referer，这里伪装成从图片自身站点来的
    if (!referer.empty())
        hdrs = curl_slist_append(hdrs, ("Referer: " + referer).c_str());
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, hdrs);

    CURLcode rc = curl_easy_perform(h);
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &r.status);
    curl_slist_free_all(hdrs);
    if (own)
        curl_easy_cleanup(h);

    r.ctype = hc.ctype;
    r.location = hc.location;
    r.body = std::move(buf.s);
    if (buf.over)
    {
        r.tooBig = true;
        r.error = "页面超过大小上限";
        return r;
    }
    if (rc != CURLE_OK)
    {
        r.error = std::string("请求失败：") + curl_easy_strerror(rc);
        return r;
    }
    r.ok = true;
    return r;
}

static FetchResult fetchSafe(const std::string &urlIn, size_t maxBytes, long timeoutMs,
                            int maxHops, std::string &err,
                            const std::string &referer = "",
                            const std::string &accept = "text/html,application/xhtml+xml,*/*;q=0.8",
                            const std::string &acceptLang = "zh-CN,zh;q=0.9,en;q=0.8")
{
    std::string cur = trim(urlIn);
    CURL *h = curl_easy_init();
    struct HandleGuard
    {
        CURL *h;
        ~HandleGuard() { if (h) curl_easy_cleanup(h); }
    } guard{h};
    if (!h)
    {
        err = "初始化请求失败";
        return {};
    }
    for (int hop = 0; hop <= maxHops; hop++)
    {
        UrlParts u;
        if (!parseUrl(cur, u))
        {
            err = "链接格式不合法（只支持 http/https）";
            return {};
        }
        if (!hostAllowed(u.host))
        {
            err = "目标地址不允许访问（内网或保留地址）";
            return {};
        }
        FetchResult r = fetchOnce(cur, maxBytes, timeoutMs, h, referer, accept, acceptLang);
        if (!r.ok)
        {
            err = r.error.empty() ? "请求失败" : r.error;
            return r;
        }
        if ((r.status == 301 || r.status == 302 || r.status == 303 ||
             r.status == 307 || r.status == 308) &&
            !r.location.empty())
        {
            std::string nxt = joinUrl(cur, r.location);
            if (nxt.empty())
            {
                err = "重定向地址不合法";
                return {};
            }
            cur = nxt;
            continue;
        }
        r.finalUrl = cur;
        return r;
    }
    err = "重定向次数过多";
    return {};
}

// ---- 字符集 ----
static std::string charsetOf(const FetchResult &r)
{
    std::string ct = toLowerStr(r.ctype);
    size_t p = ct.find("charset=");
    if (p != std::string::npos)
    {
        std::string cs = trim(r.ctype.substr(p + 8));
        size_t semi = cs.find(';');
        if (semi != std::string::npos)
            cs = cs.substr(0, semi);
        cs = trim(cs);
        if (!cs.empty())
            return cs;
    }
    std::string head = toLowerStr(r.body.substr(0, 2048));
    p = head.find("charset=");
    if (p != std::string::npos)
    {
        size_t s = p + 8;
        if (s < head.size() && (head[s] == '"' || head[s] == '\''))
            s++;
        size_t e = s;
        while (e < head.size() && (std::isalnum((unsigned char)head[e]) || head[e] == '-' || head[e] == '_'))
            e++;
        if (e > s)
            return head.substr(s, e - s);
    }
    return "utf-8";
}

static std::string toUtf8(const std::string &s, const std::string &from)
{
    std::string f = toLowerStr(from);
    if (f.empty() || f == "utf-8" || f == "utf8" || f == "us-ascii" || f == "ascii")
        return s;
    iconv_t cd = iconv_open("UTF-8", from.c_str());
    if (cd == (iconv_t)-1)
        return s;
    std::string out(s.size() * 2 + 32, '\0');
    char *inp = const_cast<char *>(s.data());
    size_t inLeft = s.size();
    char *outp = &out[0];
    size_t outLeft = out.size();
    size_t rc = iconv(cd, &inp, &inLeft, &outp, &outLeft);
    if (rc == (size_t)-1 && outLeft == 0 && inLeft > 0)
    {
        size_t used = out.size();
        out.resize(out.size() + inLeft * 2 + 32);
        outp = &out[used];
        outLeft = out.size() - used;
        iconv(cd, &inp, &inLeft, &outp, &outLeft);
    }
    size_t used = out.size() - outLeft;
    iconv_close(cd);
    return out.substr(0, used);
}

// ---- 搜索结果 ----
struct SearchItem
{
    std::string title, url, snippet, host;
};

// Serper.dev / SerpAPI 这类 Google 结果代理返回的是 JSON
static std::string jsonStrField(const std::string &obj, const char *key)
{
    // 兼容 "key":"v" 与 "key": "v" 两种写法
    std::string k = std::string("\"") + key + "\"";
    size_t p = obj.find(k);
    if (p == std::string::npos)
        return "";
    size_t v = p + k.size();
    while (v < obj.size() && std::isspace((unsigned char)obj[v]))
        v++;
    if (v >= obj.size() || obj[v] != ':')
        return "";
    v++;
    while (v < obj.size() && std::isspace((unsigned char)obj[v]))
        v++;
    if (v >= obj.size() || obj[v] != '"')
        return "";
    v++;
    std::string o;
    for (size_t i = v; i < obj.size(); i++)
    {
        char c = obj[i];
        if (c == '"')
            break;
        if (c == '\\' && i + 1 < obj.size())
        {
            char n = obj[++i];
            if (n == 'n') o += '\n';
            else if (n == 't') o += '\t';
            else if (n == 'r') o += '\r';
            else if (n == 'b') o += '\b';
            else if (n == 'f') o += '\f';
            else if (n == 'u' && i + 4 < obj.size())
            {
                int cp = 0;
                bool ok = true;
                for (int d = 1; d <= 4; d++)
                {
                    char hc = obj[i + d];
                    int v;
                    if (hc >= '0' && hc <= '9') v = hc - '0';
                    else if (hc >= 'a' && hc <= 'f') v = hc - 'a' + 10;
                    else if (hc >= 'A' && hc <= 'F') v = hc - 'A' + 10;
                    else { ok = false; break; }
                    cp = cp * 16 + v;
                }
                i += 4;
                if (ok && cp > 0 && cp < 0x110000)
                {
                    if (cp < 0x80) o += (char)cp;
                    else if (cp < 0x800)
                    {
                        o += (char)(0xC0 | (cp >> 6));
                        o += (char)(0x80 | (cp & 0x3F));
                    }
                    else
                    {
                        o += (char)(0xE0 | (cp >> 12));
                        o += (char)(0x80 | ((cp >> 6) & 0x3F));
                        o += (char)(0x80 | (cp & 0x3F));
                    }
                }
            }
            else
                o += n;
            continue;
        }
        o += c;
    }
    return o;
}

// 从 from 之后的第一个 '[' 起，对数组里每个顶层对象依次调用 cb；数组结束或 cb 返回 false 即停
static void eachArrayObject(const std::string &body, size_t from,
                            const std::function<bool(const std::string &)> &cb)
{
    size_t lb = body.find('[', from);
    if (lb == std::string::npos)
        return;
    size_t i = lb + 1;
    while (i < body.size())
    {
        while (i < body.size() && (std::isspace((unsigned char)body[i]) || body[i] == ','))
            i++;
        if (i >= body.size() || body[i] != '{')
            return; // ']' 或者不是对象数组
        int depth = 0;
        bool inStr = false;
        size_t j = i;
        for (; j < body.size(); j++)
        {
            char c = body[j];
            if (inStr)
            {
                if (c == '\\') { j++; continue; }
                if (c == '"') inStr = false;
                continue;
            }
            if (c == '"') { inStr = true; continue; }
            if (c == '{') depth++;
            else if (c == '}')
            {
                depth--;
                if (depth == 0) { j++; break; }
            }
        }
        if (!cb(body.substr(i, j - i)))
            return;
        i = j;
    }
}

// 正文里的链接也可能是 DDG 的跳转地址，解开再交给前端
static std::string ddgRealUrl(const std::string &href)
{
    std::string h = href;
    if (h.rfind("//", 0) == 0)
        h = "https:" + h;
    size_t p = h.find("uddg=");
    if (p != std::string::npos)
    {
        size_t s = p + 5;
        size_t e = h.find('&', s);
        if (e == std::string::npos)
            e = h.size();
        return urlDecode(h.substr(s, e - s));
    }
    return h;
}

// ---- JSON 对象定位（Serper 的 answerBox / knowledgeGraph 是顶层对象）----
static std::string jsonObjectAt(const std::string &b, size_t start)
{
    if (start >= b.size() || b[start] != '{')
        return "";
    int depth = 0;
    bool inStr = false;
    for (size_t j = start; j < b.size(); j++)
    {
        char c = b[j];
        if (inStr)
        {
            if (c == '\\') { j++; continue; }
            if (c == '"') inStr = false;
            continue;
        }
        if (c == '"') { inStr = true; continue; }
        if (c == '{') depth++;
        else if (c == '}')
        {
            depth--;
            if (depth == 0)
                return b.substr(start, j - start + 1);
        }
    }
    return "";
}

// "\"key\": { ... }" → 那个对象的原文
static std::string jsonObjField(const std::string &b, const char *key)
{
    std::string k = std::string("\"") + key + "\"";
    size_t p = b.find(k);
    if (p == std::string::npos)
        return "";
    size_t lb = b.find('{', p + k.size());
    if (lb == std::string::npos)
        return "";
    return jsonObjectAt(b, lb);
}

// Serper 的 organic 数组
static void parseSerper(const std::string &body, std::vector<SearchItem> &out)
{
    size_t arr = body.find("\"organic\"");
    if (arr == std::string::npos)
        return;
    eachArrayObject(body, arr, [&out](const std::string &obj) {
        std::string title = jsonStrField(obj, "title");
        std::string link = jsonStrField(obj, "link");
        if (!title.empty() && link.rfind("http", 0) == 0)
        {
            SearchItem it;
            it.title = title;
            it.url = link;
            it.snippet = jsonStrField(obj, "snippet");
            it.host = hostOf(link);
            out.push_back(it);
        }
        return out.size() < 20;
    });
}

// POST JSON（给 Serper 这类只收 POST 的接口用）
static FetchResult fetchPostJson(const std::string &url, const std::string &payload,
                                 const std::string &apiKey, size_t maxBytes, long timeoutMs,
                                 bool post = true, const char *keyHeader = "X-API-KEY")
{
    FetchResult r;
    UrlParts u;
    if (!parseUrl(url, u))
    {
        r.error = "链接格式不合法";
        return r;
    }
    if (!hostAllowed(u.host))
    {
        r.error = "目标地址不允许访问（内网或保留地址）";
        return r;
    }
    CURL *h = curl_easy_init();
    if (!h)
    {
        r.error = "初始化请求失败";
        return r;
    }
    CapBuf buf;
    buf.max = maxBytes;
    HdrCtx hc;
    struct curl_slist *hdrs = nullptr;
    if (post)
        hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
    hdrs = curl_slist_append(hdrs, "Accept: application/json");
    if (!apiKey.empty())
        hdrs = curl_slist_append(hdrs, (std::string(keyHeader) + ": " + apiKey).c_str());

    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    if (post)
    {
        curl_easy_setopt(h, CURLOPT_POST, 1L);
        curl_easy_setopt(h, CURLOPT_POSTFIELDS, payload.c_str());
        curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE, (long)payload.size());
    }
    curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, ""); // 让 curl 自己解 gzip
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, capWrite);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &buf);
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, hdrCb);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, &hc);
    curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, timeoutMs);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT_MS, 4000L);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, hdrs);

    CURLcode rc = curl_easy_perform(h);
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &r.status);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(h);

    r.ctype = hc.ctype;
    r.location = hc.location;
    r.body = std::move(buf.s);
    if (buf.over)
    {
        r.error = "响应超过大小上限";
        return r;
    }
    if (rc != CURLE_OK)
    {
        r.error = std::string("请求失败：") + curl_easy_strerror(rc);
        return r;
    }
    r.ok = true;
    return r;
}

static const char *envOr(const char *key, const char *def)
{
    const char *v = std::getenv(key);
    return (v && *v) ? v : def;
}

// ---- 搜索区域/语言：目标是拿境外引擎的结果，所以默认英文 + 美区 ----
// SEARCH_HL=en  SEARCH_GL=us；想要别的区域直接改环境变量（例如 SEARCH_HL=ja SEARCH_GL=jp）
static std::string upperStr(std::string s)
{
    for (auto &c : s)
        c = (char)std::toupper((unsigned char)c);
    return s;
}
static std::string searchHl() { return envOr("SEARCH_HL", "en"); }
static std::string searchGl() { return envOr("SEARCH_GL", "us"); }
static std::string langBase(const std::string &hl) { return hl.substr(0, hl.find('-')); }
// en + us → en-US；已经写成 zh-CN 就原样用
static std::string localeFull(const std::string &hl, const std::string &gl)
{
    return hl.find('-') != std::string::npos ? hl : hl + "-" + upperStr(gl);
}
static std::string acceptLangFor(const std::string &hl, const std::string &gl)
{
    return localeFull(hl, gl) + "," + langBase(hl) + ";q=0.9";
}

// ---- 结果清洗：去广告跳转、按地址去重 ----
static void cleanResults(std::vector<SearchItem> &v)
{
    std::vector<SearchItem> o;
    std::set<std::string> seen;
    for (auto &it : v)
    {
        std::string low = toLowerStr(it.url);
        std::string host = toLowerStr(it.host);
        bool ad = (host.size() >= 14 && host.compare(host.size() - 14, 14, "duckduckgo.com") == 0 &&
                   low.find("/y.js") != std::string::npos) ||
                  low.find("bing.com/aclick") != std::string::npos ||
                  low.find("/aclk?") != std::string::npos ||
                  host.find("googleadservices") != std::string::npos;
        if (ad)
            continue;
        std::string key = low;
        size_t hash = key.find('#');
        if (hash != std::string::npos)
            key.erase(hash);
        while (!key.empty() && key.back() == '/')
            key.pop_back();
        if (!seen.insert(key).second)
            continue;
        o.push_back(it);
        if (o.size() >= 20)
            break;
    }
    v.swap(o);
}

// ---- 结果集 ----
struct PaaItem
{
    std::string q, s, u;
};
struct SearchOut
{
    bool ok = false, cached = false, more = false;
    std::string source = "Google (Serper)";
    std::string err;
    int page = 1, num = 10;
    long ms = 0;
    std::vector<SearchItem> items;
    std::vector<std::string> related;
    std::vector<PaaItem> paa;
    std::string answerTitle, answerText, answerUrl, answerHost;
    std::string kgTitle, kgType, kgText, kgUrl, kgHost;
};
static time_t g_bootAt = time(nullptr);

// answerBox / knowledgeGraph / peopleAlsoAsk / relatedSearches：Serper 一起返回，别丢
static void serperExtras(const std::string &body, SearchOut &o)
{
    std::string ab = jsonObjField(body, "answerBox");
    if (!ab.empty())
    {
        o.answerText = jsonStrField(ab, "answer");
        if (o.answerText.empty())
            o.answerText = jsonStrField(ab, "snippet");
        o.answerTitle = jsonStrField(ab, "title");
        o.answerUrl = jsonStrField(ab, "link");
        if (!o.answerUrl.empty())
            o.answerHost = hostOf(o.answerUrl);
    }
    std::string kg = jsonObjField(body, "knowledgeGraph");
    if (!kg.empty())
    {
        o.kgTitle = jsonStrField(kg, "title");
        o.kgType = jsonStrField(kg, "type");
        o.kgText = jsonStrField(kg, "description");
        o.kgUrl = jsonStrField(kg, "website");
        if (!o.kgUrl.empty())
            o.kgHost = hostOf(o.kgUrl);
    }
    size_t pp = body.find("\"peopleAlsoAsk\"");
    if (pp != std::string::npos)
        eachArrayObject(body, pp, [&o](const std::string &obj) {
            PaaItem p;
            p.q = jsonStrField(obj, "question");
            p.s = jsonStrField(obj, "snippet");
            p.u = jsonStrField(obj, "link");
            if (!p.q.empty())
                o.paa.push_back(p);
            return o.paa.size() < 6;
        });
    size_t rp = body.find("\"relatedSearches\"");
    if (rp != std::string::npos)
        eachArrayObject(body, rp, [&o](const std::string &obj) {
            std::string rq = jsonStrField(obj, "query");
            if (!rq.empty())
                o.related.push_back(rq);
            return o.related.size() < 10;
        });
}

// ---- 缓存：同一组参数 SEARCH_CACHE_TTL 秒（默认 300）内不重复打 Serper ----
struct CacheEnt
{
    time_t at = 0;
    SearchOut out;
};
static std::mutex g_cacheMtx;
static std::map<std::string, CacheEnt> g_searchCache;

static long cacheTtl()
{
    long ttl = std::atol(envOr("SEARCH_CACHE_TTL", "300"));
    return ttl < 0 ? 0 : ttl;
}
static bool cacheGet(const std::string &key, SearchOut &out)
{
    long ttl = cacheTtl();
    if (ttl <= 0)
        return false;
    std::lock_guard<std::mutex> lk(g_cacheMtx);
    auto it = g_searchCache.find(key);
    if (it == g_searchCache.end())
        return false;
    if (time(nullptr) - it->second.at > ttl)
    {
        g_searchCache.erase(it);
        return false;
    }
    out = it->second.out;
    return true;
}
static void cachePut(const std::string &key, const SearchOut &o)
{
    if (cacheTtl() <= 0)
        return;
    std::lock_guard<std::mutex> lk(g_cacheMtx);
    if (g_searchCache.size() >= 256)
    {
        auto oldest = g_searchCache.begin();
        for (auto it = g_searchCache.begin(); it != g_searchCache.end(); ++it)
            if (it->second.at < oldest->second.at)
                oldest = it;
        g_searchCache.erase(oldest);
    }
    CacheEnt e;
    e.at = time(nullptr);
    e.out = o;
    g_searchCache[key] = e;
}
static int cacheCount()
{
    std::lock_guard<std::mutex> lk(g_cacheMtx);
    return (int)g_searchCache.size();
}

// ---- 调用统计：给 /api/health 看，排查时不用翻整个 JSON ----
struct SerperStat
{
    long lastMs = 0;
    long long lastAt = 0;
    long lastStatus = 0;
    int okCount = 0, failCount = 0;
    std::string lastErr, lastQ;
};
static std::mutex g_statMtx;
static SerperStat g_stat;

static void statOk(long ms, long status, const std::string &q)
{
    std::lock_guard<std::mutex> lk(g_statMtx);
    g_stat.lastMs = ms;
    g_stat.lastAt = (long long)time(nullptr);
    g_stat.lastStatus = status;
    g_stat.okCount++;
    g_stat.lastErr.clear();
    g_stat.lastQ = q;
}
static void statFail(const std::string &err, long status, const std::string &q)
{
    std::lock_guard<std::mutex> lk(g_statMtx);
    g_stat.lastAt = (long long)time(nullptr);
    g_stat.lastStatus = status;
    g_stat.failCount++;
    g_stat.lastErr = err;
    g_stat.lastQ = q;
}

static std::string tbsOf(const std::string &range)
{
    if (range == "d")
        return "qdr:d";
    if (range == "w")
        return "qdr:w";
    if (range == "m")
        return "qdr:m";
    if (range == "y")
        return "qdr:y";
    return "";
}

// 唯一搜索源：Serper。page 从 1 起，range 取 d/w/m/y，site 非空时拼 site: 语法
static SearchOut doSearch(const std::string &q, int page, int num, const std::string &range,
                          const std::string &site, const std::string &gl, const std::string &hl)
{
    SearchOut o;
    o.page = page < 1 ? 1 : page;
    o.num = (num < 1 || num > 20) ? 10 : num;

    std::string key = envOr("SERPER_KEY", "");
    if (key.empty())
    {
        o.err = "服务器没有配置 SERPER_KEY";
        return o;
    }

    std::string qq = q;
    std::string siteTrim = trim(site);
    if (!siteTrim.empty())
    {
        size_t sp = siteTrim.find("://");
        if (sp != std::string::npos)
            siteTrim = siteTrim.substr(sp + 3);
        size_t slash = siteTrim.find('/');
        if (slash != std::string::npos)
            siteTrim = siteTrim.substr(0, slash);
        if (!siteTrim.empty())
            qq += " site:" + siteTrim;
    }

    std::string ckey = toLowerStr(qq) + "|" + gl + "|" + hl + "|" + range + "|" +
                       std::to_string(o.page) + "|" + std::to_string(o.num);
    {
        SearchOut ce;
        if (cacheGet(ckey, ce))
        {
            ce.cached = true;
            ce.page = o.page;
            ce.num = o.num;
            ce.ok = true;
            return ce;
        }
    }

    std::string payload = "{\"q\":\"" + jsonEscape(qq) + "\",\"num\":" + std::to_string(o.num);
    if (o.page > 1)
        payload += ",\"page\":" + std::to_string(o.page);
    if (!hl.empty())
        payload += ",\"hl\":\"" + jsonEscape(hl) + "\"";
    if (!gl.empty())
        payload += ",\"gl\":\"" + jsonEscape(gl) + "\"";
    std::string tbs = tbsOf(range);
    if (!tbs.empty())
        payload += ",\"tbs\":\"" + tbs + "\"";
    payload += "}";

    std::string url = envOr("SERPER_URL", "https://google.serper.dev/search");
    auto t0 = std::chrono::steady_clock::now();
    FetchResult r = fetchPostJson(url, payload, key, 2 * 1024 * 1024, 18000);
    long ms = (long)std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - t0)
                  .count();
    o.ms = ms;

    if (!r.ok)
    {
        o.err = "请求 Serper 失败：" + r.error;
        statFail(o.err, r.status, qq);
        return o;
    }
    if (r.status == 401 || r.status == 403)
    {
        o.err = "Serper 返回 HTTP " + std::to_string(r.status) + "：key 无效或额度已用完";
        statFail(o.err, r.status, qq);
        return o;
    }
    if (r.status == 429)
    {
        o.err = "Serper 限流（HTTP 429），请稍后再试";
        statFail(o.err, r.status, qq);
        return o;
    }
    if (r.status != 200)
    {
        o.err = "Serper 返回 HTTP " + std::to_string(r.status);
        statFail(o.err, r.status, qq);
        return o;
    }

    std::vector<SearchItem> got;
    parseSerper(r.body, got);
    cleanResults(got);
    serperExtras(r.body, o);
    o.items = got;
    // num 是上限：返回满额就认为还有下一页
    o.more = (int)got.size() >= o.num;
    o.ok = true;
    statOk(ms, r.status, qq);
    cachePut(ckey, o);
    return o;
}

// ============ 翻译：Google 免费 gtx 接口（无需 key，可批量、带缓存）============
// 只在服务端发请求，浏览器永远不直连 Google。整段中文会自动跳过。
static std::mutex g_trMtx;
static std::map<std::string, std::string> g_trCache;

struct TrStat
{
    int okCount = 0, failCount = 0;
    long lastMs = 0;
    long long lastAt = 0;
    std::string lastErr;
};
static std::mutex g_trStatMtx;
static TrStat g_trStat;

static void trStatOk(long ms)
{
    std::lock_guard<std::mutex> lk(g_trStatMtx);
    g_trStat.okCount++;
    g_trStat.lastMs = ms;
    g_trStat.lastAt = (long long)time(nullptr);
    g_trStat.lastErr.clear();
}
static void trStatFail(const std::string &e)
{
    std::lock_guard<std::mutex> lk(g_trStatMtx);
    g_trStat.failCount++;
    g_trStat.lastAt = (long long)time(nullptr);
    g_trStat.lastErr = e;
}

// 读一个 JSON 字符串：q 指向开头的引号，end 回传结尾引号的位置
static std::string jsonStringAt(const std::string &s, size_t q, bool &ok, size_t &end)
{
    ok = false;
    end = q;
    if (q >= s.size() || s[q] != '"')
        return "";
    std::string o;
    size_t i = q + 1;
    for (; i < s.size(); i++)
    {
        char c = s[i];
        if (c == '"')
        {
            ok = true;
            end = i;
            break;
        }
        if (c == '\\' && i + 1 < s.size())
        {
            char n = s[++i];
            if (n == 'n')
                o += '\n';
            else if (n == 't')
                o += '\t';
            else if (n == 'r')
                o += '\r';
            else if (n == 'b')
                o += '\b';
            else if (n == 'f')
                o += '\f';
            else if (n == 'u' && i + 4 < s.size())
            {
                int cp = 0;
                bool hexok = true;
                for (int d = 1; d <= 4; d++)
                {
                    char hc = s[i + d];
                    int v;
                    if (hc >= '0' && hc <= '9')
                        v = hc - '0';
                    else if (hc >= 'a' && hc <= 'f')
                        v = hc - 'a' + 10;
                    else if (hc >= 'A' && hc <= 'F')
                        v = hc - 'A' + 10;
                    else
                    {
                        hexok = false;
                        break;
                    }
                    cp = cp * 16 + v;
                }
                i += 4;
                if (hexok && cp > 0 && cp < 0x110000)
                {
                    if (cp < 0x80)
                        o += (char)cp;
                    else if (cp < 0x800)
                    {
                        o += (char)(0xC0 | (cp >> 6));
                        o += (char)(0x80 | (cp & 0x3F));
                    }
                    else
                    {
                        o += (char)(0xE0 | (cp >> 12));
                        o += (char)(0x80 | ((cp >> 6) & 0x3F));
                        o += (char)(0x80 | (cp & 0x3F));
                    }
                }
            }
            else
                o += n;
            continue;
        }
        o += c;
    }
    return o;
}

// 已经是中文的段落不必再翻
static bool mostlyCjk(const std::string &s)
{
    size_t cjk = 0, other = 0;
    for (size_t i = 0; i < s.size();)
    {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0xE4 && c <= 0xE9)
        {
            cjk += 3;
            i += 3;
        }
        else if (c == 0xEF && i + 2 < s.size())
            i += 3; // 全角标点不算内容
        else if (c < 0x80)
        {
            if (!std::isspace(c))
                other++;
            i++;
        }
        else
        {
            other += 2;
            i += 2;
        }
    }
    return cjk > 0 && cjk >= other;
}

// 一段文字 → gtx → 译文
static bool googleTranslateOnce(const std::string &text, const std::string &tl,
                                std::string &out, std::string &err)
{
    std::string base = envOr("TR_URL", "https://translate.googleapis.com/translate_a/single");
    std::string url = base + "?client=gtx&sl=auto&dt=t&tl=" + urlEncode(tl) + "&q=" + urlEncode(text);
    FetchResult r = fetchSafe(url, 512 * 1024, 12000, 2, err, "",
                              "application/json,text/plain,*/*", "en-US,en;q=0.9");
    if (!r.ok)
        return false;
    if (r.status == 429)
    {
        err = "翻译接口限流（HTTP 429）";
        return false;
    }
    if (r.status != 200)
    {
        err = "翻译接口返回 HTTP " + std::to_string(r.status);
        return false;
    }

    // 响应形如 [[["译文","原文",null,null,10],["第二句","orig2",...]],null,"en",...]
    size_t p = r.body.find("[[[\"");
    if (p == std::string::npos)
    {
        err = "翻译结果格式不认识";
        return false;
    }
    std::string joined;
    size_t i = p + 3;
    while (i < r.body.size())
    {
        bool ok = false;
        size_t end = i;
        std::string seg = jsonStringAt(r.body, i, ok, end);
        if (!ok)
            break;
        joined += seg;
        size_t close = r.body.find(']', end + 1);
        if (close == std::string::npos)
            break;
        if (r.body.compare(close + 1, 2, ",[") != 0)
            break;
        size_t nq = r.body.find('"', close + 2);
        if (nq == std::string::npos)
            break;
        i = nq;
    }
    if (joined.empty())
    {
        err = "翻译结果为空";
        return false;
    }
    out = joined;
    return true;
}

// 长段落切成两半再拼，避免 URL 过长
static bool googleTranslateChunked(const std::string &text, const std::string &tl,
                                   std::string &out, std::string &err, int depth = 0)
{
    if (text.size() <= 1800)
        return googleTranslateOnce(text, tl, out, err);
    if (depth >= 2)
    {
        err = "段落太长，跳过了";
        return false;
    }
    size_t cut = text.rfind(' ', 1800);
    if (cut == std::string::npos || cut < 200)
        cut = 1800;
    std::string a = text.substr(0, cut);
    std::string b = text.substr(cut);
    std::string ta, tb, e1, e2;
    bool okA = googleTranslateChunked(a, tl, ta, e1, depth + 1);
    bool okB = googleTranslateChunked(b, tl, tb, e2, depth + 1);
    if (!okA && !okB)
    {
        err = e1.empty() ? e2 : e1;
        return false;
    }
    out = (okA ? ta : a) + (okB ? tb : b);
    return true;
}

// 批量：跳过中文/空串，先查缓存，剩下的最多 6 路并发
static std::vector<std::string> translateMany(const std::vector<std::string> &in,
                                              const std::string &tl,
                                              std::string &err, int &failed, long &ms)
{
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::string> out(in.size());
    std::vector<int> todo;
    auto cacheKey = [&tl](const std::string &t) { return tl + "\x1f" + t; };

    {
        std::lock_guard<std::mutex> lk(g_trMtx);
        for (size_t i = 0; i < in.size(); i++)
        {
            const std::string &t = in[i];
            if (t.size() < 2 || mostlyCjk(t))
            {
                out[i] = t;
                continue;
            }
            auto it = g_trCache.find(cacheKey(t));
            if (it != g_trCache.end())
            {
                out[i] = it->second;
                continue;
            }
            todo.push_back((int)i);
        }
    }

    failed = 0;
    if (!todo.empty())
    {
        std::atomic<size_t> next{0};
        std::mutex errMtx;
        std::vector<std::string> fails;
        size_t workers = std::min<size_t>(6, todo.size());
        std::vector<std::thread> ths;
        for (size_t w = 0; w < workers; w++)
        {
            ths.emplace_back([&]() {
                while (true)
                {
                    size_t k = next.fetch_add(1);
                    if (k >= todo.size())
                        return;
                    int idx = todo[k];
                    std::string tr, e1;
                    if (googleTranslateChunked(in[idx], tl, tr, e1))
                    {
                        out[idx] = tr;
                        std::lock_guard<std::mutex> lk(g_trMtx);
                        if (g_trCache.size() >= 1500)
                            g_trCache.clear();
                        g_trCache[cacheKey(in[idx])] = tr;
                    }
                    else
                    {
                        out[idx] = in[idx];
                        std::lock_guard<std::mutex> lk(errMtx);
                        if (fails.size() < 3)
                            fails.push_back(e1);
                    }
                }
            });
        }
        for (auto &th : ths)
            th.join();
        failed = (int)fails.size();
        if (!fails.empty())
            err = fails[0];
    }
    ms = (long)std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now() - t0)
             .count();
    if (failed == 0)
        trStatOk(ms);
    else
        trStatFail(err);
    return out;
}

// 从 {"texts":["a","b",...]} 里取字符串数组
static void jsonStringArray(const std::string &body, const char *key,
                            std::vector<std::string> &out, size_t maxN)
{
    std::string k = std::string("\"") + key + "\"";
    size_t p = body.find(k);
    if (p == std::string::npos)
        return;
    size_t lb = body.find('[', p + k.size());
    if (lb == std::string::npos)
        return;
    size_t i = lb + 1;
    while (i < body.size() && out.size() < maxN)
    {
        while (i < body.size() && (std::isspace((unsigned char)body[i]) || body[i] == ','))
            i++;
        if (i >= body.size() || body[i] != '"')
            return;
        bool ok = false;
        size_t end = i;
        std::string s = jsonStringAt(body, i, ok, end);
        if (!ok)
            return;
        out.push_back(s);
        i = end + 1;
    }
}

// ---- 正文抽取 ----
struct Block
{
    std::string type, text;
};
struct LinkItem
{
    std::string title, url;
};
struct ImageItem
{
    std::string url, alt;
};

static void dropTagRange(std::string &s, const char *tag)
{
    std::string open = std::string("<") + tag;
    std::string close = std::string("</") + tag;
    size_t p = 0;
    while (true)
    {
        std::string low = toLowerStr(s);
        size_t a = low.find(open, p);
        if (a == std::string::npos)
            break;
        char nc = (a + open.size() < s.size()) ? s[a + open.size()] : '>';
        if (!(nc == '>' || std::isspace((unsigned char)nc) || nc == '/'))
        {
            p = a + 1;
            continue;
        }
        size_t b = low.find(close, a);
        if (b == std::string::npos)
            break;
        size_t bEnd = s.find('>', b);
        if (bEnd == std::string::npos)
            break;
        s.erase(a, bEnd - a + 1);
        p = a;
    }
}

// 整页文本兜底：div 堆版式的页面往往没有 <p>，按块级标签切行后取长行
static void extractDense(const std::string &s, std::vector<Block> &out)
{
    static const char *blockTags[] = {"br", "div", "p", "li", "ul", "ol", "tr", "td", "th",
                                      "table", "section", "article", "h1", "h2", "h3", "h4",
                                      "h5", "h6", "blockquote", "pre", "dd", "dt", "dl",
                                      "hr", "figure", "figcaption", "main", "details", "summary"};
    std::string text;
    text.reserve(s.size() / 2);
    size_t i = 0;
    while (i < s.size())
    {
        if (s[i] != '<')
        {
            text += s[i++];
            continue;
        }
        if (s.compare(i, 3, "<!--") == 0)
        {
            size_t e = s.find("-->", i);
            i = (e == std::string::npos) ? s.size() : e + 3;
            continue;
        }
        size_t j = i + 1;
        if (j < s.size() && s[j] == '/')
            j++;
        size_t ns = j;
        while (j < s.size() && std::isalnum((unsigned char)s[j]))
            j++;
        std::string name = toLowerStr(s.substr(ns, j - ns));
        size_t gt = s.find('>', j);
        if (gt == std::string::npos)
            break;
        for (const char *bt : blockTags)
            if (name == bt)
            {
                text += '\n';
                break;
            }
        i = gt + 1;
    }

    std::string un = htmlUnescape(text);
    std::string cur, prev;
    auto flush = [&]() {
        std::string t = collapseWs(cur);
        cur.clear();
        if (t.size() < 2)
            return;
        // 模板占位符、JS 片段、页脚备案信息不是正文
        if (t.find("{{") != std::string::npos || t.find("}}") != std::string::npos)
            return;
        if (t.find("京ICP") != std::string::npos || t.find("公网安备") != std::string::npos ||
            t.find("版权所有") != std::string::npos ||
            toLowerStr(t).find("copyright") != std::string::npos)
            return;
        if (t[0] == '=' || t[0] == '+' || t[0] == ';')
            return;
        size_t cjk = 0;
        for (unsigned char c : t)
            if (c >= 0xE0)
                cjk++;
        if (cjk < 8 && t.size() < 40)
            return;
        if (t == prev)
            return;
        prev = t;
        if (t.size() > 4000)
            t = t.substr(0, 4000);
        Block b;
        b.type = "p";
        b.text = t;
        out.push_back(b);
    };
    for (char c : un)
    {
        if (c == '\n')
            flush();
        else
            cur += c;
        if (out.size() >= 150)
            break;
    }
    if (out.size() < 150)
        flush();
}

// 挑一个最像正文图的地址：懒加载属性优先，其次 src，最后 srcset 的第一个候选
static std::string bestImgSrc(const std::string &tag, const std::string &baseUrl)
{
    for (const char *attr : {"data-src", "data-original", "data-lazy-src", "data-actualsrc",
                             "data-original-src", "data-url", "src"})
    {
        std::string v = trim(attrOf(tag, attr));
        if (v.empty() || v.rfind("data:", 0) == 0 || v.rfind("blob:", 0) == 0)
            continue;
        std::string u = joinUrl(baseUrl, v);
        if (!u.empty() && u.rfind("http", 0) == 0)
            return u;
    }
    std::string ss = trim(attrOf(tag, "srcset"));
    if (ss.empty())
        ss = trim(attrOf(tag, "data-srcset"));
    if (!ss.empty())
    {
        std::string first = trim(ss.substr(0, ss.find(',')));
        size_t sp = first.find(' ');
        if (sp != std::string::npos)
            first = first.substr(0, sp);
        std::string u = joinUrl(baseUrl, trim(first));
        if (!u.empty() && u.rfind("http", 0) == 0)
            return u;
    }
    return "";
}

// 正文图：扫一遍（含 noscript 里的懒加载图），跳过 1x1 埋点和站外广告图
static void collectImages(const std::string &s, const std::string &baseUrl,
                          std::vector<ImageItem> &out, size_t maxCount)
{
    std::map<std::string, bool> seen;
    std::string low = toLowerStr(s);
    size_t p = 0;
    while ((p = low.find("<img", p)) != std::string::npos && out.size() < maxCount)
    {
        size_t gt = s.find('>', p);
        if (gt == std::string::npos)
            break;
        std::string tag = s.substr(p, gt - p + 1);

        std::string w = trim(attrOf(tag, "width"));
        std::string hh = trim(attrOf(tag, "height"));
        bool tiny = (w == "1" && hh == "1") || w == "0" || hh == "0";

        std::string src = tiny ? "" : bestImgSrc(tag, baseUrl);
        // svg 能带脚本，直接不收集
        std::string lowSrc = toLowerStr(src);
        size_t qm = lowSrc.find_first_of("?#");
        if (qm != std::string::npos)
            lowSrc = lowSrc.substr(0, qm);
        if (lowSrc.size() > 4 && lowSrc.compare(lowSrc.size() - 4, 4, ".svg") == 0)
            src.clear();
        // 站点外框图（logo/图标/二维码/占位）不算正文图
        static const char *chrome[] = {"logo", "icon", "favicon", "sprite", "avatar", "qrcode",
                                       "qr_code", "qrcode", "share", "weixin", "weibo",
                                       "loading", "spacer", "blank", "pixel", "banner",
                                       "/ad/", "advert", "placeholder", "footer",
                                       "static/images"};
        for (const char *k : chrome)
            if (lowSrc.find(k) != std::string::npos)
            {
                src.clear();
                break;
            }
        if (!src.empty() && !seen.count(src))
        if (!src.empty() && !seen.count(src))
        {
            std::string alt = trim(attrOf(tag, "alt"));
            if (alt.size() > 120)
                alt = alt.substr(0, 120) + "…";
            seen[src] = true;
            ImageItem it;
            it.url = src;
            it.alt = alt;
            out.push_back(it);
        }
        p = gt + 1;
    }
}

static bool extractReadable(const std::string &rawBody, const std::string &baseUrl,
                            std::string &title, std::vector<Block> &blocks,
                            std::vector<LinkItem> &links, std::vector<ImageItem> &images)
{
    std::string s = rawBody;

    // 去掉注释
    {
        size_t p = 0;
        while ((p = s.find("<!--", p)) != std::string::npos)
        {
            size_t e = s.find("-->", p);
            if (e == std::string::npos)
            {
                s.erase(p);
                break;
            }
            s.erase(p, e + 3 - p);
        }
    }

    // 标题（在丢标签之前取，避免整块被裁掉）
    {
        std::string low = toLowerStr(s);
        size_t a = low.find("<title");
        if (a != std::string::npos)
        {
            size_t gt = s.find('>', a);
            size_t e = (gt == std::string::npos) ? std::string::npos : low.find("</title", gt);
            if (gt != std::string::npos && e != std::string::npos)
                title = stripTags(s.substr(gt + 1, e - gt - 1));
        }
    }

    // 优先正文容器：正文和图片各裁一次，互不影响
    auto subsetArticle = [](std::string &x) {
        std::string low = toLowerStr(x);
        size_t art = low.find("<article");
        size_t end = std::string::npos;
        if (art != std::string::npos)
            end = low.find("</article>", art);
        if (art != std::string::npos && end != std::string::npos && end - art > 400)
            x = x.substr(art, end - art + 10);
    };
    subsetArticle(s);

    // 图片：用没丢过标签的副本再裁一次（noscript 里的懒加载地址才是真图）
    {
        std::string sImg = rawBody;
        // 保留 noscript（懒加载地址常在里面），其余噪音标签照样丢
        for (const char *t : {"script", "style", "svg", "iframe", "template", "form",
                              "nav", "footer", "header", "aside", "button", "select"})
            dropTagRange(sImg, t);
        subsetArticle(sImg);
        collectImages(sImg, baseUrl, images, 12);
    }

    for (const char *t : {"script", "style", "noscript", "svg", "iframe", "template",
                          "form", "nav", "footer", "header", "aside", "button", "select"})
        dropTagRange(s, t);

    // 块级元素
    static const char *blockTags[] = {"h1", "h2", "h3", "h4", "p", "li", "blockquote", "pre"};
    size_t i = 0;
    while (i < s.size() && blocks.size() < 160)
    {
        if (s[i] != '<')
        {
            i++;
            continue;
        }
        size_t j = i + 1;
        bool closing = false;
        if (j < s.size() && s[j] == '/')
        {
            closing = true;
            j++;
        }
        size_t ns = j;
        while (j < s.size() && std::isalnum((unsigned char)s[j]))
            j++;
        std::string name = toLowerStr(s.substr(ns, j - ns));
        if (closing || name.empty())
        {
            i = j;
            continue;
        }
        size_t gt = s.find('>', j);
        if (gt == std::string::npos)
            break;

        bool isBlock = false;
        for (const char *bt : blockTags)
            if (name == bt)
            {
                isBlock = true;
                break;
            }
        if (!isBlock)
        {
            i = gt + 1;
            continue;
        }

        size_t closePos = toLowerStr(s).find("</" + name, gt);
        std::string inner;
        if (closePos == std::string::npos)
        {
            inner = s.substr(gt + 1, std::min<size_t>(1200, s.size() - gt - 1));
            i = gt + 1;
        }
        else
        {
            inner = s.substr(gt + 1, closePos - gt - 1);
            size_t cb = s.find('>', closePos);
            i = (cb == std::string::npos) ? s.size() : cb + 1;
        }

        std::string text = stripTags(inner);
        size_t cjk = 0;
        for (unsigned char c : text)
            if (c >= 0xE0)
                cjk++;
        bool longEnough = (cjk >= 12) || (text.size() >= 60);
        if (name == "h1" || name == "h2" || name == "h3" || name == "h4")
        {
            if (text.size() >= 2 && text.size() <= 200)
            {
                Block b;
                b.type = "h";
                b.text = text;
                blocks.push_back(b);
            }
        }
        else if (longEnough && text.size() <= 4000)
        {
            Block b;
            b.type = (name == "li") ? "li" : (name == "blockquote" ? "q" : "p");
            b.text = text;
            blocks.push_back(b);
        }
    }

    // 页内链接
    {
        std::map<std::string, bool> seen;
        std::string lowS = toLowerStr(s);
        size_t p = 0;
        while ((p = lowS.find("<a", p)) != std::string::npos && links.size() < 24)
        {
            size_t gt = s.find('>', p);
            if (gt == std::string::npos)
                break;
            std::string tag = s.substr(p, gt - p + 1);
            std::string href = attrOf(tag, "href");
            size_t aEnd = lowS.find("</a>", gt);
            std::string text = (aEnd == std::string::npos) ? "" : stripTags(s.substr(gt + 1, aEnd - gt - 1));
            if (!href.empty() && !text.empty() && text.size() <= 80)
            {
                std::string u = joinUrl(baseUrl, href);
                // 搜索结果页的跳转包装（?uddg=）还原成真实地址
                if (u.find("uddg=") != std::string::npos)
                    u = ddgRealUrl(u);
                if (!u.empty() && u.rfind("http", 0) == 0 && !seen.count(u))
                {
                    seen[u] = true;
                    LinkItem li;
                    li.title = text;
                    li.url = u;
                    links.push_back(li);
                }
            }
            p = gt + 1;
        }
    }

    if (blocks.size() < 6)
    {
        std::vector<Block> dense;
        extractDense(s, dense);
        if (dense.size() > blocks.size())
            blocks.swap(dense);
    }

    return !blocks.empty();
}

static std::string jstr(const std::string &s)
{
    return "\"" + jsonEscape(s) + "\"";
}

static std::string queryParam(const std::string &path, const std::string &key)
{
    size_t q = path.find('?');
    if (q == std::string::npos)
        return "";
    std::string qs = path.substr(q + 1);
    size_t p = 0;
    while (p <= qs.size())
    {
        size_t amp = qs.find('&', p);
        std::string kv = qs.substr(p, amp == std::string::npos ? std::string::npos : amp - p);
        size_t eq = kv.find('=');
        if (eq != std::string::npos && kv.substr(0, eq) == key)
            return urlDecode(kv.substr(eq + 1));
        if (amp == std::string::npos)
            break;
        p = amp + 1;
    }
    return "";
}

static std::string headerValue(const std::string &raw, const std::string &name)
{
    size_t he = raw.find("\r\n\r\n");
    std::string head = toLowerStr(raw.substr(0, he == std::string::npos ? raw.size() : he));
    std::string key = "\r\n" + toLowerStr(name) + ":";
    size_t p = head.find(key);
    if (p == std::string::npos)
        return "";
    size_t s = p + key.size();
    size_t e = head.find("\r\n", s);
    return trim(raw.substr(s, e == std::string::npos ? std::string::npos : e - s));
}

// 未设置 SEARCH_TOKEN 时放行（只靠限流保护）
static bool gatewayAllowed(const std::string &path, const std::string &raw, std::string &why)
{
    const char *tok = std::getenv("SEARCH_TOKEN");
    if (!tok || !*tok)
        return true;
    std::string want = tok;
    if (queryParam(path, "k") == want)
        return true;
    if (headerValue(raw, "x-token") == want)
        return true;
    why = "需要访问口令";
    return false;
}

// ============ HTTP 工具 ============
struct Request
{
    std::string method;
    std::string path;
    std::string body;
};

Request parseRequest(const std::string &raw)
{
    Request req;
    size_t lineEnd = raw.find("\r\n");
    if (lineEnd == std::string::npos)
        return req;
    std::istringstream ls(raw.substr(0, lineEnd));
    ls >> req.method >> req.path;
    size_t headerEnd = raw.find("\r\n\r\n");
    if (headerEnd != std::string::npos)
    {
        req.body = raw.substr(headerEnd + 4);
    }
    return req;
}

std::string makeResponse(int status, const std::string &body,
                         const std::string &contentType = "application/json; charset=utf-8",
                         int maxAge = -1)
{
    std::string statusText;
    switch (status)
    {
    case 200:
        statusText = "OK";
        break;
    case 204:
        statusText = "No Content";
        break; // 预检用
    case 400:
        statusText = "Bad Request";
        break;
    case 404:
        statusText = "Not Found";
        break;
    case 500:
        statusText = "Internal Server Error";
        break;
    default:
        statusText = "OK";
        break;
    }
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status << " " << statusText << "\r\n"
        << "Content-Type: " << contentType << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        // ↓↓↓ CORS 三件套 ↓↓↓
        << "Access-Control-Allow-Origin: *\r\n"
        << "Access-Control-Allow-Methods: GET, POST, PUT, PATCH, DELETE, OPTIONS\r\n"
        << "Access-Control-Allow-Headers: Content-Type, Authorization, X-Requested-With\r\n"
        << "Access-Control-Max-Age: 86400\r\n"
        // ↑↑↑ CORS 三件套 ↑↑↑
        << (maxAge >= 0 ? "Cache-Control: public, max-age=" + std::to_string(maxAge) + "\r\n"
                        : std::string("Cache-Control: no-cache\r\n"))
        << "X-Content-Type-Options: nosniff\r\n"
        << "Connection: close\r\n"
        << "\r\n"
        << body;
    return oss.str();
}

// ============ 业务处理函数（对应你原来的逻辑） ============
std::string alarmReset(const std::string &body)
{
    // TODO: 解析 body，执行复位
    return "{\"result\":\"hahaha ok\"}";
}

std::string sensorAlarm(const std::string &body)
{
    return "{\"result\":\"faultStatus ok\",\"faults\":[]}";
}

std::string alarmSilencing(const std::string &body)
{
    return "{\"result\":\"ALARMSILENCING ok\"}";
}

std::string getAlarmType(const std::string &body)
{
    return "{\"result\":\"ALARMTYPE ok\",\"types\":[\"fire\",\"gas\",\"water\"]}";
}

// ============ 连接处理（对应 onHttpAccepted） ============
void handleClient(int clientFd)
{
    std::string buffer;
    char buf[8192];

    // 循环读，直到 header 完整 + body 读满 Content-Length
    while (true)
    {
        ssize_t n = recv(clientFd, buf, sizeof(buf), 0);
        if (n <= 0)
            break;
        buffer.append(buf, n);

        size_t headerEnd = buffer.find("\r\n\r\n");
        if (headerEnd == std::string::npos)
        {
            if (buffer.size() > 1024 * 1024)
                break; // 防御：header 超 1MB 断开
            continue;
        }

        // 找 Content-Length
        size_t contentLen = 0;
        {
            std::string lower = buffer.substr(0, headerEnd);
            for (auto &c : lower)
                c = (char)std::tolower(c);
            size_t p = lower.find("content-length:");
            if (p != std::string::npos)
            {
                size_t e = lower.find("\r\n", p);
                contentLen = std::strtoul(buffer.c_str() + p + 15, nullptr, 10);
            }
        }

        if (buffer.size() >= headerEnd + 4 + contentLen)
            break;
        if (contentLen > 16 * 1024 * 1024)
            break; // 防御：body 超 16MB 断开
    }

    if (buffer.empty())
    {
        close(clientFd);
        return;
    }

    Request req = parseRequest(buffer);

    if (req.method == "OPTIONS")
    {
        std::string resp = makeResponse(204, "");
        send(clientFd, resp.c_str(), resp.size(), 0);
        close(clientFd);
        return;
    }

    // 去掉 query string，便于做精确路径匹配
    std::string path = req.path.substr(0, req.path.find('?'));

    // ---- 双色球页面 ----
    if (path == "/" || path == "/index.html" || path == "/ssq" || path == "/ssq/")
    {
        std::string resp = makeResponse(200, std::string(SSQ_PAGE_HTML), "text/html; charset=utf-8");
        send(clientFd, resp.c_str(), resp.size(), 0);
        close(clientFd);
        return;
    }

    // ---- 双色球历史数据（纯数组，返回前先同步最新开奖） ----
    if (path == "/api/ssq/history")
    {
        ensureFresh(false);
        std::string body;
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            body = rowsJsonLocked();
        }
        std::string resp = makeResponse(200, body, "application/json; charset=utf-8");
        send(clientFd, resp.c_str(), resp.size(), 0);
        close(clientFd);
        return;
    }

    // ---- 页面使用：同步最新开奖，返回数据 + 同步状态 ----
    if (path == "/api/ssq/sync")
    {
        bool force = req.path.find("force=1") != std::string::npos;
        ensureFresh(force);
        std::string body;
        {
            std::lock_guard<std::mutex> lk(g_mtx);
            body = syncJsonLocked();
        }
        std::string resp = makeResponse(200, body, "application/json; charset=utf-8");
        send(clientFd, resp.c_str(), resp.size(), 0);
        close(clientFd);
        return;
    }

    // ---- 网页搜索/阅读：页面 ----
    if (path == "/search" || path == "/search/")
    {
        std::string resp = makeResponse(200, std::string(SEARCH_PAGE_HTML), "text/html; charset=utf-8");
        send(clientFd, resp.c_str(), resp.size(), 0);
        close(clientFd);
        return;
    }

    // ---- 图片代理：阅读视图的图走这里，绕过国内直连原站的墙和防盗链 ----
    if (path == "/api/img")
    {
        auto replyImg = [&](int code, const std::string &b, const std::string &ct, int maxAge) {
            std::string resp = makeResponse(code, b, ct, maxAge);
            send(clientFd, resp.c_str(), resp.size(), 0);
            close(clientFd);
        };
        auto fail = [&](int code, const std::string &msg) {
            replyImg(code, std::string("{\"ok\":false,\"error\":\"") + jsonEscape(msg) + "\"}",
                     "application/json; charset=utf-8", -1);
        };

        std::string why;
        if (!gatewayAllowed(req.path, buffer, why))
        {
            fail(401, why);
            return;
        }
        std::string src = trim(queryParam(req.path, "url"));
        if (src.empty() || src.size() > 2048)
        {
            fail(400, "缺少 url 参数");
            return;
        }
        // 一页几十张图，不能套用搜索的每 IP 40 次/分钟，只卡并发
        if (g_inflight.load() >= GW_MAX_INFLIGHT)
        {
            fail(503, "服务器正忙，请稍后再试");
            return;
        }
        g_inflight++;

        UrlParts pu;
        std::string referer;
        if (parseUrl(src, pu))
        {
            referer = pu.scheme + "://" + pu.host + (pu.port.empty() ? "" : ":" + pu.port) + "/";
        }
        std::string err;
        FetchResult r = fetchSafe(src, 5 * 1024 * 1024, 10000, 3, err, referer,
                                  "image/avif,image/webp,image/png,image/jpeg,*/*;q=0.8");
        g_inflight--;
        if (!r.ok)
        {
            fail(502, err.empty() ? "图片获取失败" : err);
            return;
        }
        if (r.status != 200)
        {
            fail(502, "图片源返回 HTTP " + std::to_string(r.status));
            return;
        }
        std::string ct = toLowerStr(trim(r.ctype));
        size_t semi = ct.find(';');
        if (semi != std::string::npos)
            ct = trim(ct.substr(0, semi));
        // 只放栅格图；svg 能带脚本，一律不放行
        static const char *okTypes[] = {"image/jpeg", "image/jpg", "image/png", "image/gif",
                                        "image/webp", "image/avif", "image/bmp", "image/x-icon",
                                        "image/vnd.microsoft.icon"};
        bool okType = false;
        for (const char *t : okTypes)
            if (ct == t)
            {
                okType = true;
                break;
            }
        if (!okType)
        {
            fail(415, "不支持的图片格式：" + (ct.empty() ? std::string("未知") : ct));
            return;
        }
        replyImg(200, r.body, ct, 86400);
        return;
    }

    // ---- 网页搜索/阅读：接口 ----
    if (path == "/api/search" || path == "/api/read" || path == "/api/health" ||
        path == "/api/translate")
    {
        auto reply = [&](int code, const std::string &b) {
            std::string resp = makeResponse(code, b, "application/json; charset=utf-8");
            send(clientFd, resp.c_str(), resp.size(), 0);
            close(clientFd);
        };

        std::string why;
        if (!gatewayAllowed(req.path, buffer, why))
        {
            reply(401, std::string("{\"ok\":false,\"error\":\"") + jsonEscape(why) + "\"}");
            return;
        }

        // 限流：优先取代理传来的真实客户端 IP
        std::string ip = headerValue(buffer, "x-forwarded-for");
        size_t comma = ip.find(',');
        if (comma != std::string::npos)
            ip = trim(ip.substr(0, comma));
        if (ip.empty())
        {
            struct sockaddr_storage ss{};
            socklen_t sl = sizeof(ss);
            if (getpeername(clientFd, (struct sockaddr *)&ss, &sl) == 0)
            {
                char hb[64] = {0};
                if (ss.ss_family == AF_INET)
                    inet_ntop(AF_INET, &((struct sockaddr_in *)&ss)->sin_addr, hb, sizeof(hb));
                else if (ss.ss_family == AF_INET6)
                    inet_ntop(AF_INET6, &((struct sockaddr_in6 *)&ss)->sin6_addr, hb, sizeof(hb));
                ip = hb;
            }
        }
        if (ip.empty())
            ip = "unknown";
        if (!g_rl.allow(ip))
        {
            reply(429, "{\"ok\":false,\"error\":\"请求太频繁，请稍后再试\"}");
            return;
        }
        if (g_inflight.load() >= GW_MAX_INFLIGHT)
        {
            reply(503, "{\"ok\":false,\"error\":\"服务器正忙，请稍后再试\"}");
            return;
        }
        g_inflight++;

        auto started = std::chrono::steady_clock::now();
        auto elapsedMs = [&started]() {
            return (long)std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - started)
                .count();
        };

        if (path == "/api/translate")
        {
            g_inflight--;
            std::vector<std::string> texts;
            std::string to = trim(queryParam(req.path, "to"));
            if (to.empty())
                to = trim(queryParam(req.path, "tl"));
            if (to.empty())
                to = "zh-CN";
            if (to.size() > 12)
                to = "zh-CN";

            if (req.method == "POST" && !req.body.empty())
                jsonStringArray(req.body, "texts", texts, 40);
            std::string one = trim(queryParam(req.path, "q"));
            if (texts.empty() && !one.empty())
                texts.push_back(one);
            if (texts.empty())
            {
                reply(400, "{\"ok\":false,\"error\":\"缺少 texts（POST 传 {\\\"texts\\\":[…]）或 q\"}");
                return;
            }
            size_t total = 0;
            for (auto &t : texts)
                total += t.size();
            if (texts.size() > 40 || total > 12000)
            {
                reply(400, "{\"ok\":false,\"error\":\"一次最多 40 段、共 12000 字符\"}");
                return;
            }

            std::string err;
            int failed = 0;
            long ms = 0;
            std::vector<std::string> outs = translateMany(texts, to, err, failed, ms);
            if (failed >= (int)texts.size())
            {
                reply(502, std::string("{\"ok\":false,\"error\":\"") + jsonEscape(err) + "\"}");
                return;
            }
            std::string b = "{\"ok\":true,\"src\":\"google\",\"to\":\"" + jsonEscape(to) +
                            "\",\"ms\":" + std::to_string(ms) + ",\"failed\":" +
                            std::to_string(failed) + ",\"texts\":[";
            for (size_t i = 0; i < outs.size(); i++)
            {
                if (i)
                    b += ",";
                b += "\"" + jsonEscape(outs[i]) + "\"";
            }
            b += "]}";
            reply(200, b);
            return;
        }

        if (path == "/api/health")
        {
            g_inflight--;
            SerperStat st;
            {
                std::lock_guard<std::mutex> lk(g_statMtx);
                st = g_stat;
            }
            std::string b = "{\"ok\":true,\"serper\":{\"configured\":" +
                            std::string(std::string(envOr("SERPER_KEY", "")).empty() ? "false" : "true") +
                            ",\"lastMs\":" + std::to_string(st.lastMs) +
                            ",\"lastAt\":" + std::to_string(st.lastAt) +
                            ",\"lastStatus\":" + std::to_string(st.lastStatus) +
                            ",\"okCount\":" + std::to_string(st.okCount) +
                            ",\"failCount\":" + std::to_string(st.failCount) +
                            ",\"lastQ\":\"" + jsonEscape(st.lastQ) +
                            "\",\"lastErr\":\"" + jsonEscape(st.lastErr) + "\"}," +
                            "\"translate\":" + [&]() {
                                TrStat ts;
                                int cn = 0;
                                {
                                    std::lock_guard<std::mutex> lk(g_trStatMtx);
                                    ts = g_trStat;
                                }
                                {
                                    std::lock_guard<std::mutex> lk(g_trMtx);
                                    cn = (int)g_trCache.size();
                                }
                                return std::string("{\"okCount\":") + std::to_string(ts.okCount) +
                                       ",\"failCount\":" + std::to_string(ts.failCount) +
                                       ",\"lastMs\":" + std::to_string(ts.lastMs) +
                                       ",\"lastAt\":" + std::to_string(ts.lastAt) +
                                       ",\"cache\":" + std::to_string(cn) +
                                       ",\"lastErr\":\"" + jsonEscape(ts.lastErr) + "\"}";
                            }() +
                            ",\"cache\":{\"entries\":" + std::to_string(cacheCount()) +
                            ",\"ttl\":" + std::to_string(cacheTtl()) + "}," +
                            "\"uptimeSec\":" + std::to_string((long)(time(nullptr) - g_bootAt)) + "}";
            reply(200, b);
            return;
        }

        if (path == "/api/search")
        {
            std::string q = trim(queryParam(req.path, "q"));
            if (q.empty() || q.size() > 200)
            {
                g_inflight--;
                reply(400, "{\"ok\":false,\"error\":\"请输入 1-200 字的关键词\"}");
                return;
            }
            int page = std::atoi(trim(queryParam(req.path, "page")).c_str());
            if (page <= 1)
                page = 1;
            if (page > 10)
                page = 10; // 翻太深没意义，还费额度
            int num = std::atoi(trim(queryParam(req.path, "n")).c_str());
            if (num <= 0)
                num = 10;
            if (num > 20)
                num = 20;
            std::string range = trim(queryParam(req.path, "tbs"));
            if (range != "d" && range != "w" && range != "m" && range != "y")
                range.clear();
            std::string site = trim(queryParam(req.path, "site"));
            if (site.size() > 120)
                site.clear();
            std::string gl = trim(queryParam(req.path, "gl"));
            std::string hl = trim(queryParam(req.path, "hl"));
            if (gl.size() > 8)
                gl.clear();
            if (hl.size() > 8)
                hl.clear();
            if (gl.empty())
                gl = searchGl();
            if (hl.empty())
                hl = searchHl();

            SearchOut so = doSearch(q, page, num, range, site, gl, hl);
            g_inflight--;

            if (!so.ok)
            {
                reply(502, std::string("{\"ok\":false,\"error\":\"") + jsonEscape(so.err) + "\"}");
                return;
            }

            std::string b = "{\"ok\":true,\"source\":\"" + jsonEscape(so.source) +
                            "\",\"q\":\"" + jsonEscape(q) + "\",\"page\":" + std::to_string(so.page) +
                            ",\"ms\":" + std::to_string(elapsedMs()) + ",\"cached\":" +
                            (so.cached ? "true" : "false") + ",\"more\":" +
                            (so.more ? "true" : "false");

            if (!so.answerText.empty() || !so.answerTitle.empty())
                b += ",\"answer\":{\"title\":\"" + jsonEscape(so.answerTitle) +
                     "\",\"text\":\"" + jsonEscape(so.answerText) +
                     "\",\"url\":\"" + jsonEscape(so.answerUrl) +
                     "\",\"host\":\"" + jsonEscape(so.answerHost) + "\"}";
            else
                b += ",\"answer\":null";

            if (!so.kgTitle.empty())
                b += ",\"knowledge\":{\"title\":\"" + jsonEscape(so.kgTitle) +
                     "\",\"type\":\"" + jsonEscape(so.kgType) +
                     "\",\"text\":\"" + jsonEscape(so.kgText) +
                     "\",\"url\":\"" + jsonEscape(so.kgUrl) +
                     "\",\"host\":\"" + jsonEscape(so.kgHost) + "\"}";
            else
                b += ",\"knowledge\":null";

            b += ",\"paa\":[";
            for (size_t i = 0; i < so.paa.size(); i++)
            {
                if (i)
                    b += ",";
                b += "{\"q\":\"" + jsonEscape(so.paa[i].q) + "\",\"s\":\"" +
                     jsonEscape(so.paa[i].s) + "\",\"u\":\"" + jsonEscape(so.paa[i].u) + "\"}";
            }
            b += "],\"related\":[";
            for (size_t i = 0; i < so.related.size(); i++)
            {
                if (i)
                    b += ",";
                b += "\"" + jsonEscape(so.related[i]) + "\"";
            }
            b += "],\"items\":[";
            for (size_t i = 0; i < so.items.size(); i++)
            {
                if (i)
                    b += ",";
                b += "{\"title\":\"" + jsonEscape(so.items[i].title) + "\",\"url\":\"" +
                     jsonEscape(so.items[i].url) + "\",\"snippet\":\"" +
                     jsonEscape(so.items[i].snippet) + "\",\"host\":\"" +
                     jsonEscape(so.items[i].host) + "\"}";
            }
            b += "]}";
            reply(200, b);
            return;
        }

        // /api/read
        std::string url = trim(queryParam(req.path, "url"));
        if (url.empty() || url.size() > 2048)
        {
            g_inflight--;
            reply(400, "{\"ok\":false,\"error\":\"缺少 url 参数\"}");
            return;
        }
        std::string err;
        FetchResult r = fetchSafe(url, 2 * 1024 * 1024, 15000, 5, err);
        if (!r.ok)
        {
            g_inflight--;
            reply(502, std::string("{\"ok\":false,\"error\":\"") + jsonEscape(err) + "\"}");
            return;
        }
        if (r.status != 200 && r.status != 203 && r.status != 206)
        {
            g_inflight--;
            reply(502, "{\"ok\":false,\"error\":\"目标站点返回 HTTP " +
                           std::to_string(r.status) + "\"}");
            return;
        }
        std::string html = toUtf8(r.body, charsetOf(r));
        std::string title;
        std::vector<Block> blocks;
        std::vector<LinkItem> links;
        std::vector<ImageItem> images;
        bool got = extractReadable(html, r.finalUrl, title, blocks, links, images);
        g_inflight--;

        std::string b = "{\"ok\":true,";
        if (!got)
            b += "\"thin\":true,";
        b += "\"url\":\"" + jsonEscape(r.finalUrl) +
             "\",\"host\":\"" + jsonEscape(hostOf(r.finalUrl)) +
             "\",\"title\":\"" + jsonEscape(title) +
             "\",\"ms\":" + std::to_string(elapsedMs()) + ",\"blocks\":[";
        for (size_t i = 0; i < blocks.size(); i++)
        {
            if (i)
                b += ",";
            b += "{\"t\":\"" + blocks[i].type + "\",\"n\":\"" + jsonEscape(blocks[i].text) + "\"}";
        }
        b += "],\"links\":[";
        for (size_t i = 0; i < links.size(); i++)
        {
            if (i)
                b += ",";
            b += "{\"t\":\"" + jsonEscape(links[i].title) + "\",\"u\":\"" +
                 jsonEscape(links[i].url) + "\"}";
        }
        b += "],\"images\":[";
        for (size_t i = 0; i < images.size(); i++)
        {
            if (i)
                b += ",";
            b += "{\"s\":\"" + jsonEscape(images[i].url) + "\",\"a\":\"" +
                 jsonEscape(images[i].alt) + "\"}";
        }
        b += "]}";
        reply(200, b);
        return;
    }

    int status = 404;
    std::string body = "{\"error\":\"not found\"}";
    for (auto &[key, handler] : routes)
    {
        if (req.path.find(key) != std::string::npos)
        {
            body = handler(req.body, status);
            break;
        }
    }

    std::string resp = makeResponse(status, body);
    send(clientFd, resp.c_str(), resp.size(), 0);
    close(clientFd);
}

// ============ main ============
int main()
{
    curl_global_init(CURL_GLOBAL_DEFAULT);

    // 载入内嵌历史数据，再叠加本地缓存里比它更新的期次
    parseRowsJson(SSQ_DATA_JSON, g_rows);
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        loadCacheLocked();
    }
    std::cout << "已载入 " << g_rows.size() << " 期历史数据" << std::endl;

    // 注册路由
    registerRoute("ALARMRESET", [](const std::string &b, int &s)
                  { s = 200; return alarmReset(b); });
    registerRoute("faultStatus", [](const std::string &b, int &s)
                  { s = 200; return sensorAlarm(b); });
    registerRoute("ALARMSILENCING", [](const std::string &b, int &s)
                  { s = 200; return alarmSilencing(b); });
    registerRoute("ALARMTYPE", [](const std::string &b, int &s)
                  { s = 200; return getAlarmType(b); });
    // Railway 健康检查
    registerRoute("health", [](const std::string &, int &s)
                  { s = 200; return std::string("{\"status\":\"ok\"}"); });

    // ⚠️ 关键：从环境变量读取 PORT，绑定 0.0.0.0
    const char *portEnv = std::getenv("PORT");
    int port = portEnv ? std::atoi(portEnv) : 8080;

    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0)
    {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY; // 0.0.0.0
    addr.sin_port = htons(port);

    if (bind(serverFd, (sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("bind");
        return 1;
    }
    if (listen(serverFd, 64) < 0)
    {
        perror("listen");
        return 1;
    }

    std::cout << "Server listening on 0.0.0.0:" << port << std::endl;
    std::cout << "  双色球页面: http://localhost:" << port << "/" << std::endl;

    while (true)
    {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientFd = accept(serverFd, (sockaddr *)&clientAddr, &clientLen);
        if (clientFd < 0)
            continue;
        std::thread(handleClient, clientFd).detach();
    }

    close(serverFd);
    return 0;
}