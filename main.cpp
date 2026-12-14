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