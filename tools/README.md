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

> 网页搜索 / 正文阅读那一套（`/search`、`/api/search`、`/api/read`、`/api/img`）已经从这个项目里拆出去，
> 单独放在同级目录 `../search-gateway`，这个仓库只保留双色球页面和开奖同步。
