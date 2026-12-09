// 生成离线预览版：把 /api/ssq/sync 的响应写死，方便不起服务就能截图看效果
import fs from "fs";
import path from "path";
import { fileURLToPath } from "url";
const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");

const root = ROOT;
const cpp = fs.readFileSync(path.join(root, "main.cpp"), "utf8");
const html = cpp.slice(cpp.indexOf('R"PAGE(') + 7, cpp.indexOf(')PAGE"'));

const hdr = fs.readFileSync(path.join(root, "ssq_data.h"), "utf8");
const rows = hdr.slice(hdr.indexOf('R"SSQD(') + 7, hdr.indexOf(')SSQD"'));

function build(syncObj, out) {
  const payload = `{"rows":${rows},"sync":${JSON.stringify(syncObj)}}`;
  const stub =
    `<script>window.fetch=function(){return Promise.resolve({ok:true,json:function(){return Promise.resolve(${payload});}});};</script>`;
  const body = html.replace("<script>\n(function () {", stub + "\n<script>\n(function () {");
  if (body === html) throw new Error("注入点未找到");
  fs.writeFileSync(out, body, "utf8");
  console.log("written:", out, (body.length / 1024).toFixed(0) + "KB");
}

build({ ok: true, source: "中国福彩网", error: "", added: 2, total: 3537, latest: "26140", time: "2026-12-07 11:51:25" },
      path.join(root, "tools/preview.html"));

build({ ok: false, source: "", error: "无法连接开奖数据源（中国福彩网 / 500彩票网）", added: 0, total: 3537, latest: "26140", time: "2026-12-07 11:51:25" },
      path.join(root, "tools/preview-fail.html"));