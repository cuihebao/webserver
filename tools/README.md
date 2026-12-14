# tools 说明

网页里的算法是 `ssq_pick.py` 的 JS 移植版。服务启动时把历史数据一起带进页面，运行过程中会自动从开奖网站拉最新几期，不需要在服务器上装 Python。

## 数据是怎么更新的

1. `ssq_data.h` 里是编译进程序的底数据（3537 期，截止 2026106 期那次生成的快照）。
2. 每次页面请求 `/api/ssq/sync` 时，服务端先用 libcurl 拉一次最新 10 期：
   - 主源：中国福彩网 JSON 接口
   - 备源：500 彩票网历史页（表格，只取数字，不用转 GBK）
3. 按期号去重合并（同一期以线上数据为准），再写一份 `ssq_cache.json` 到工作目录。
4. 同一进程 60 秒内不重复请求上游；页面上点「重新同步」可以强制拉取。上游拉不到时页面照常用本地数据算，只是顶部提示同步失败。

可用环境变量：

- `SSQ_CACHE`：缓存文件路径，默认 `./ssq_cache.json`（容器没挂卷时丢了就重新拉）。
- `SSQ_PREFER=500`：把 500 彩票网提到主源，福彩网作备源。

## 想更换底数据

1. 用新的 `双色球历史开奖记录.csv` 覆盖原文件（列名需保持：期号、开奖日期、红球1~红球6、蓝球）。
2. 运行 `python tools/gen_data.py`，重新生成 `ssq_data.h`。
3. 重新构建镜像。不换也行，线上同步会自动补齐新期次。

## 改动算法后自检

```bash
python tools/ref.py          # 纯 Python 参考实现，输出期望结果 → tools/expected.json
node tools/test_engine.mjs   # 从 main.cpp 抽出网页里的 JS 跑一遍，与 expected.json 对比
node tools/check_cpp.mjs     # 括号配对、原始字符串边界、关键符号检查
```

`ref.py` 与 `ssq_pick.py` 的权重、特征完全一致，只是去掉了 numpy/pandas 依赖。

## 看页面效果（不用起服务）

```bash
node tools/make_preview.mjs   # 生成 tools/preview.html（数据与同步状态都写死，可直接双击打开）
```

# 网页搜索网关

服务器在境外、你人在境内时，可以用这台服务器代为取回页面正文：浏览器只连这台服务器，真正的境外请求由服务端发出。它**不是代理**——没有 SOCKS/HTTP 隧道，只做「取回网页 → 抽成文本+图片 → 交给你看」，页面脚本不执行、样式不套用。

页面入口：`/search`（双色球页右上角「网页搜索」按钮也能进）。输入关键词 → 结果列表 → 点标题进入页内阅读视图，点文中的链接继续跳。也可以直接用 `/search?read=https://…` 打开某篇的阅读视图。

搜索只走一路：**Serper**（Google 结果的商业接口）。不再有 DDG/Bing/Google HTML 抓取、多源降级和冷却熔断——那套在机房 IP 上要么被 202 挑战页挡、要么被重定向到国内版，全是噪音。

## 接口

| 接口 | 说明 |
| --- | --- |
| `GET /api/search?q=关键词` | 返回 `{ok, source, q, page, ms, cached, more, answer, knowledge, paa, related, items}`；失败 502 带 `error` |
| `GET /api/read?url=https://…` | 返回 `{ok, thin?, url, host, title, ms, blocks, links, images}`，`t` 为 `h`/`p`/`li`/`q`，正文最多 160 段 |
| `GET /api/img?url=https://…` | 图片代理，直接返回图片字节（`Content-Type` 为真实格式） |
| `POST /api/translate` | 请求体 `{"texts":["…","…"],"to":"zh-CN"}`，返回 `{ok, src, to, ms, failed, texts:[…]}`；也支持 `GET /api/translate?q=一句话`。一次最多 40 段、共 12000 字符 |
| `GET /api/health` | `{ok, serper:{…}, translate:{okCount,failCount,lastMs,cache,lastErr}, cache:{entries,ttl}, uptimeSec}`，排查用 |

`/api/search` 的可选参数：

| 参数 | 默认 | 说明 |
| --- | --- | --- |
| `q` | 必填 | 1–200 字 |
| `page` | 1 | 翻页，上限 10（再深没意义还费额度） |
| `n` | 10 | 每页条数，1–20 |
| `tbs` | 空 | 时间范围：`d` 一天 / `w` 一周 / `m` 一月 / `y` 一年 |
| `site` | 空 | 只看某个站；传 `docs.python.org` 或整条 URL 都行，代码会剥成域名再拼成 `site:` 语法 |
| `gl` / `hl` | `SEARCH_GL` / `SEARCH_HL` | 本次请求的地区/语言，覆盖环境变量 |

`answer` 是 Serper 的 `answerBox`（`{title,text,url,host}`）；`knowledge` 是 `knowledgeGraph`（`{title,type,text,url,host}`）；`paa` 是「相关问题」`[{q,s,u}]`；`related` 是「相关搜索」字符串数组。没有就返回 `null` / 空数组，前端不会报错。

## 翻译

英文结果可以直接在站内看中文：列表顶部有「译成中文」开关（默认开，记在本机），阅读视图工具栏有「译成中文 / 看原文」按钮。

- 服务端调 Google 的免费 `gtx` 接口（`translate.googleapis.com/translate_a/single`），**不需要 key**；浏览器永远不直连 Google，境外请求都由这台服务器发。已实测 Railway 出口可用。
- 列表：一次把本页的标题+摘要送去翻（最多 24 段），回来后译文做主行、原文小字保留在下面，命中词仍然高亮；「相关问题」的题目和摘要也会一起翻。
- 阅读页：按段翻，每批 16 段并显示进度；翻完可一键切回原文，目录也跟着用译文。
- 中文段落自动跳过（`mostlyCjk` 判断），不浪费请求；结果按 `语言+原文` 缓存 1500 条，重复查同一页不再打上游。
- 批量翻译最多 6 路并发；单段超过 1800 字符会按空格切成两半再拼，避免 URL 过长。
- 部分失败不报错：翻不了的那几段保留原文，响应里 `failed` 给出条数；全失败才返回 502。若遇到 `HTTP 429`，基本是这个出口 IP 被 Google 限流了，`/api/health` 的 `translate.lastErr` 能看到。

## 页面里有什么

- 标题和摘要里的命中词**高亮**。
- **搜索历史**（本机 `localStorage`，最多 10 条，可一键清空）；按 `/` 聚焦输入框，`Esc` 清空/返回列表。
- 每条结果带**域名徽标**、「原文 ↗」（直连原站）、「复制」（复制链接）。
- **加载更多**：翻到 Serper 的下一页并追加，不覆盖已有结果。
- **时间范围**和**限定站点**两个筛选，改了就重搜。
- **直接答案 / 知识面板**卡片，来源可点。
- **相关问题**折叠列表，展开看摘要，「打开阅读 →」直接进站内阅读。
- **相关搜索** chips，点一下接着搜。
- 阅读视图：**目录**（按正文 `h` 段落生成，可展开）、**字号 A−/A+**、**夜间模式**、**复制全文**、**下载 .md**、图片开关、原页面跳转；正文里的命中词同样高亮，字号/夜间偏好记在本机。

## 环境变量

- `SERPER_KEY`：**必填**，没有就直接返回「服务器没有配置 SERPER_KEY」。这是唯一的搜索源。
- `SEARCH_TOKEN`：访问口令。设置后 `/api/search`、`/api/read`、`/api/img`、`/api/health` 必须带 `?k=口令` 或请求头 `X-Token`，否则 401。**线上建议设置**。
- `SEARCH_HL` / `SEARCH_GL`：默认 `en` / `us`；想拿日文日区就 `SEARCH_HL=ja SEARCH_GL=jp`，中文界面用 `SEARCH_HL=zh-CN`。请求级可用 `&hl=&gl=` 覆盖。
- `SEARCH_CACHE_TTL`：同一组参数（含分页、时间范围、站点）的结果缓存秒数，默认 `300`，最多 256 条，`0` 关闭。
- `SERPER_URL`：接口地址，默认 `https://google.serper.dev/search`（本地自测可以指到自己搭的桩）。
- `TR_URL`：翻译接口地址，默认 `https://translate.googleapis.com/translate_a/single`；本地自测同样可以指到桩上。
- `GW_ALLOW_PRIVATE=1`：仅本地自测用，放开内网/回环地址限制。**线上不要设**，空值不算开启。

## 额度与缓存

Serper 按请求计费，所以：翻页上限 10 页、每页上限 20 条，同一组参数 300 秒内走缓存。`/api/health` 里 `okCount`/`failCount` 能看出今天有没有异常，`lastErr` 直接给原因（key 无效 / 429 / 超时）。

## 安全约束（已实现）

- 只允许 `http`/`https`；解析目标域名后逐地址校验，拦截回环、`10/8`、`172.16/12`、`192.168/16`、`169.254/16`（云元数据）、CGNAT、组播与保留段；`localhost`、`.local`、`.internal` 一律拒绝。Serper 的接口地址走同一套校验。
- 阅读时重定向自己跟（最多 5 跳），**每一跳都重新校验**，防 302 到内网。
- 单页上限 2–3 MB；阅读 15 秒、搜索 18 秒超时。
- 限流：每 IP 每分钟 40 次；同时进行中的请求上限 12，超了 503。
- 非 UTF-8 页面（GBK/GB18030）用 iconv 转码后再抽正文。
- 图片代理只放行栅格格式（jpeg/png/gif/webp/avif/bmp/ico），svg 一律 415；单张 5 MB、10 秒、3 跳，`Cache-Control: max-age=86400`。

## 本地测试

不用真 key 也能验解析：起一个返回固定 Serper JSON 的桩，把 `SERPER_URL` 指过去。

```bash
g++ -O2 -std=c++17 -pthread -static-libstdc++ -static-libgcc main.cpp -o server -lcurl
GW_ALLOW_PRIVATE=1 PORT=8080 SERPER_KEY=dummy SERPER_URL=http://127.0.0.1:18024/search ./server
# 打开 http://127.0.0.1:8080/search
```

线上则直接填真 `SERPER_KEY`。

## 已知限制

- 需要登录、或者正文完全靠 JS 渲染的站点，抽取出来的段落会很少（返回 `thin:true`）。
- 翻译走的是 Google 的非官方免费接口，没有 SLA：可能遇到 429 限流，机器翻译也会翻错术语（尤其代码、专有名词）。要稳定/高质量得换成有 key 的官方接口（DeepL、Google Cloud Translation、百度/有道开放平台），代码里换个 `TR_URL` 加请求头即可。
- Serper 的额度用完会直接 502 并在 `/api/health` 里记 `HTTP 402/403`，不会静默降级。
- 只抽文本与图片，PDF/视频等非 HTML 内容不在这一套里。
