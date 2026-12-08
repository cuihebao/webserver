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

## 接口

| 接口 | 说明 |
| --- | --- |
| `GET /api/search?q=关键词` | 返回 `{ok, source, q, ms, items:[{title,url,snippet,host}]}` |
| `GET /api/read?url=https://…` | 返回 `{ok, url, host, title, ms, blocks:[{t,n}], links:[{t,u}], images:[{s,a}]}`，`t` 为 `h`/`p`/`li`/`q`，正文最多 160 段；`images` 是正文图，`s` 为绝对地址、`a` 为 alt |
| `GET /api/img?url=https://…` | 图片代理，直接返回图片字节（`Content-Type` 为真实格式），失败返回 JSON 错误 |

## 图片

阅读视图的图不由你的浏览器去抓原站，而是走服务器中转：`<img src="/api/img?url=…">`，服务端按同一套 SSRF 规则取回再转发。所以原图 CDN 在国内能不能打开无所谓，能打开这台服务器就够了（点图片会新开页看大图，走的是同一条代理地址）。

抽图的规则：

- 在每个 `<img>` 上按 `data-src` → `data-original` → `data-lazy-src` → `src` → `srcset 第一项` 的顺序挑最可能是真图的那个（懒加载站点的 `src` 常常是占位图）。
- 优先在 `<article>` 里取；没有 `<article>` 就取全页，但会先丢掉 `nav/header/footer/aside/form` 这些容器。
- 图片副本在丢标签**之前**单独裁一次，所以 `<noscript>` 里的懒加载地址也能拿到（很多站点真图藏在那儿）。
- 跳过：`data:`/`blob:` 内联图、`width=1`/`height=1` 的埋点、`.svg`（能带脚本）、URL 里带 `logo/icon/favicon/sprite/avatar/qrcode/qr_code/share/weixin/weibo/loading/spacer/blank/pixel/banner/advert/placeholder/footer/static/images` 的站点外框图。
- 一页最多 12 张，按文档顺序，去重。顺序信息只有"哪些图"，没有"第几段后面"，所以统一排成一格一格的图墙放在标题下方；阅读栏右上角的「隐藏图片」可以随时收起（选择记在 localStorage）。

图片代理的约束：

- 只放行栅格格式：`image/jpeg`、`image/png`、`image/gif`、`image/webp`、`image/avif`、`image/bmp`、`image/x-icon`。其余（尤其 `image/svg+xml`）返回 415，因为 svg 能带脚本。
- 单张上限 5 MB、10 秒超时、最多跟 3 跳重定向，每一跳都重新做内网校验。
- 带上 `Referer`（取图片自己站点的 origin）绕防盗链，UA 与正文抓取一致。
- 回 `Cache-Control: public, max-age=86400`，同一张图一天内不重复回源；带 `X-Content-Type-Options: nosniff`。
- **不套用**每 IP 每分钟 40 次的搜索限流（一个页面就有 10 来张图，会直接撞死），只受并发 12 的上限约束；口令校验照旧，前端会把 `k=` 拼进图片 URL（`<img>` 带不了自定义头）。

## 环境变量

- `SEARCH_TOKEN`：访问口令。设置后 `/api/search`、`/api/read` 必须带 `?k=口令` 或请求头 `X-Token`，否则 401。**建议线上一定设置**，否则谁拿到地址都能用你的服务器刷。
- `SEARCH_SOURCES`：源的尝试顺序，默认 `ddg,bing`。按逗号分隔，写在前面的先试，例如 `google,ddg,bing`。可选值：`google`、`ddg`、`bing`、`serper`。
- `SEARCH_GOOGLE`：Google 结果页地址，默认 `https://www.google.com/search?q=`。
- `SEARCH_DDG`：DuckDuckGo 结果页地址，默认 `https://html.duckduckgo.com/html/?q=`。
- `SEARCH_BING`：Bing 结果页地址，默认 `https://www.bing.com/search?q=`。
- `SERPER_KEY`：填了才会启用 `serper` 源（Google 结果的商业代理，见下文）。
- `SERPER_URL`：serper 接口地址，默认 `https://google.serper.dev/search`。
- `GW_ALLOW_PRIVATE=1`：仅本地自测用，放开内网/回环地址限制。**线上不要设**，`GW_ALLOW_PRIVATE=`（空值）不算开启。

## 换成 Google

改一个环境变量就行，不用改代码：

```bash
SEARCH_SOURCES=google,ddg,bing
```

`google` 排在第一位，先用 Google；Google 拿到验证页或空响应时自动退到 DDG、Bing，页面顶部会显示实际用的是哪个源（`来自 Google · 10 条结果`）。只想用 Google 就写 `SEARCH_SOURCES=google`，失败时直接把两个源的失败原因都返回。

Google 这条路有两件事要提前知道：

1. **服务器必须能连 Google**。Railway 的美区/新加坡节点一般可以；如果落在欧盟 IP，Google 会先回 Cookie 同意页（代码会识别成「返回了 Cookie 同意页」，并自动退到下一个源）。
2. **Google 对机房 IP 风控很凶**，被拦时返回的是 `sorry` 页或几百字节的空响应，代码识别后同样会退到下一个源。这不是配置错，换 IP 或换源才能解决。

想要稳定拿到 Google 结果，用 `serper`（google.serper.dev，有免费额度，按次计费）：

```bash
SEARCH_SOURCES=serper,ddg,bing
SERPER_KEY=你的key
```

它是 JSON 接口，比抓网页稳，返回结构直接映射到同一套 `items`，前端不用改。

Google 官方的免费方案（Programmable Search / Custom Search JSON API）不推荐：JSON API 已不再对新用户开放，且 2027-01-01 停服；CSE 的网页组件是在浏览器里直接连 `cse.google.com`，你国内访问不到，等于没用。

## 安全约束（已实现）

- 只允许 `http`/`https`；解析目标域名后逐地址校验，拦截回环、`10/8`、`172.16/12`、`192.168/16`、`169.254/16`（云元数据）、CGNAT、组播与保留段；`localhost`、`.local`、`.internal` 一律拒绝。
- 重定向不交给 curl 自动跟，自己跟最多 3~5 跳，**每一跳都重新校验**，防止 302 到内网。
- 单页上限 2~3 MB，超了即中断；搜索 12 秒、阅读 15 秒超时。
- 限流：每 IP 每分钟 40 次；同时进行中的请求上限 12，超了返回 503。
- 非 UTF-8 页面（GBK/GB18030）用 iconv 转码后再抽正文。

## 已知限制

- 需要登录、或靠 JS 渲染才有内容的站点，只能拿到空壳（会提示「没有抽取到可读正文」）。
- 图片能取，但只是"原站在 HTML 里写了这个 `<img>`"的图。靠 JS 后插进去的图、`background-image`、`<canvas>` 里的图都拿不到；原站若按防盗链严格校验 `Referer` 与 `Cookie`，仍可能 403，此时前端会把取不到图的格子撤掉，并提示"有 N 张图片没能取到"。
- 有些站点对机房 IP 会返回验证码页，此时结果可能是空的。DuckDuckGo、Bing、Google 互为备份，在 Railway 上哪条通就用哪条；也可用 `SEARCH_SOURCES` 调整顺序。
- Google 的 HTML 版式改过多次，解析器同时兼容「基本版」（`<h3><a href="/url?q=…">`）和「新版」（`<a href="/url?q=…"><h3>…`），并会剥掉 `/url?q=` 跳转包装；如果哪天 Google 又换结构，表现是「没有解析到结果」，此时改用 `serper` 最省事。
