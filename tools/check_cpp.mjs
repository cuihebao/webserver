// 粗略静态检查：逐行去掉字符串/注释后统计括号配对 + 原始字符串边界 + 关键符号
import fs from "fs";
import path from "path";
import { fileURLToPath } from "url";
const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");

const cpp = fs.readFileSync(path.join(ROOT, "main.cpp"), "utf8");
const pageStart = cpp.indexOf('R"PAGE(');
const pageEnd = cpp.indexOf(')PAGE"');
if (pageStart < 0 || pageEnd < 0) throw new Error("页面原始字符串边界缺失");
if (cpp.indexOf('R"PAGE(', pageStart + 1) !== -1) throw new Error('R"PAGE( 出现了多次');
if (cpp.indexOf(')PAGE"', pageEnd + 1) !== -1) throw new Error(')PAGE" 出现了多次');

const lines = (cpp.slice(0, pageStart) + cpp.slice(pageEnd + 7)).split("\n");
const count = { "{": 0, "}": 0, "(": 0, ")": 0, "[": 0, "]": 0 };
let depth = 0, minDepth = 0, minLine = 0;
lines.forEach((raw, i) => {
  const s = raw
    .replace(/"(?:[^"\\]|\\.)*"/g, '""')
    .replace(/'(?:[^'\\]|\\.)*'/g, "''")
    .replace(/\/\/.*$/, "");
  for (const ch of s) {
    if (!(ch in count)) continue;
    count[ch]++;
    if (ch === "{") depth++;
    if (ch === "}") { depth--; if (depth < minDepth) { minDepth = depth; minLine = i + 1; } }
  }
});
console.log("{} :", count["{"], "/", count["}"], " 最终深度:", depth, minDepth < 0 ? `（第 ${minLine} 行出现多余的 }）` : "");
console.log("() :", count["("], "/", count[")"]);
console.log("[] :", count["["], "/", count["]"]);

const need = [
  "#include <cstdio>", "#include <iterator>", "#include <curl/curl.h>", 'include "ssq_data.h"',
  "curl_global_init", "ensureFresh", "syncJsonLocked", 'path == "/api/ssq/sync"',
];
for (const n of need) if (!cpp.includes(n)) throw new Error("缺少: " + n);
console.log("关键符号齐全");

const ok = depth === 0 && count["{"] === count["}"] && count["("] === count[")"] && count["["] === count["]"];
console.log("总行数:", lines.length, "大小:", (cpp.length / 1024).toFixed(1) + "KB", ok ? "— 通过" : "— 不通过");
if (!ok) process.exit(1);