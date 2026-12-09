// 从 main.cpp 里抽出网页 + 算法段，在 node 里跑一遍，与 ref.py 的结果对比
import fs from "fs";
import path from "path";
import { fileURLToPath } from "url";
const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");

const root = ROOT;
const cpp = fs.readFileSync(path.join(root, "main.cpp"), "utf8");

const pageStart = cpp.indexOf('R"PAGE(');
const pageEnd = cpp.indexOf(')PAGE"');
if (pageStart < 0 || pageEnd < 0) throw new Error("找不到 R\"PAGE( 原始字符串");
const html = cpp.slice(pageStart + 7, pageEnd);

const es = html.indexOf("/*__ENGINE_START__*/");
const ee = html.indexOf("/*__ENGINE_END__*/");
if (es < 0 || ee < 0) throw new Error("找不到算法段标记");
const engine = html.slice(html.indexOf("var W_RED_D"), ee);

// 数据：从 C++ 头文件里取
const hdr = fs.readFileSync(path.join(root, "ssq_data.h"), "utf8");
const ds = hdr.indexOf('R"SSQD(');
const de = hdr.indexOf(')SSQD"');
const rows = JSON.parse(hdr.slice(ds + 7, de));

const expected = JSON.parse(fs.readFileSync(path.join(root, "tools/expected.json"), "utf8"));

const api = new Function(engine + "\nreturn { predict: predict };")();
const r = api.predict(rows);

const redOk = JSON.stringify(r.reds) === JSON.stringify(expected.reds);
const blueOk = r.blue === expected.blue;
let maxRedDiff = 0, maxBlueDiff = 0;
for (let j = 0; j < 33; j++) maxRedDiff = Math.max(maxRedDiff, Math.abs(r.redScores[j] - expected.red_scores[j]));
for (let j = 0; j < 16; j++) maxBlueDiff = Math.max(maxBlueDiff, Math.abs(r.blueScores[j] - expected.blue_scores[j]));

console.log("期数:", rows.length, "截止:", rows[rows.length - 1][0]);
console.log("JS  红球:", r.reds.map((v) => String(v).padStart(2, "0")).join(" "), " 蓝球:", String(r.blue).padStart(2, "0"));
console.log("参考红球:", expected.reds.map((v) => String(v).padStart(2, "0")).join(" "), " 蓝球:", String(expected.blue).padStart(2, "0"));
console.log("红球一致:", redOk, "| 蓝球一致:", blueOk);
console.log("分数最大偏差: 红", maxRedDiff.toExponential(3), "蓝", maxBlueDiff.toExponential(3));
console.log("HTML 大小:", (html.length / 1024).toFixed(1), "KB, 引擎段:", engine.length, "字符");

// 顺带检查 HTML 里没有会截断 C++ 原始字符串的序列
if (html.includes(")PAGE\"")) throw new Error("HTML 里出现了 )PAGE\" 序列");
if (!redOk || !blueOk) process.exit(1);
console.log("PASS");