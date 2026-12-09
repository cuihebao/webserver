#!/bin/bash
# 用法: run_case.sh <server二进制> "<环境变量...>" "<curl 路径1>" ["<curl 路径2>" ...]
# 起模拟上游 + 被测服务（都带 timeout 兜底），依次请求，最后打印上游被访问次数。
BIN="$1"; ENVS="$2"; shift 2
cd "$(dirname "$0")/../.."
pkill -f mock_upstream.py 2>/dev/null; pkill -x "$(basename "$BIN")" 2>/dev/null; sleep 0.3
(timeout 60 python3 tools/mock/mock_upstream.py 9101 >/dev/null 2>&1 &)
(timeout 60 env GW_ALLOW_PRIVATE=1 PORT=8081 \
  SEARCH_GOOGLE='http://127.0.0.1:9101/google?q=' \
  SEARCH_BING='http://127.0.0.1:9101/bing?q=' \
  SEARCH_DDG='http://127.0.0.1:9101/ddg?q=' \
  $ENVS "$BIN" >/tmp/srv.log 2>&1 &)
sleep 1.5
for p in "$@"; do
  echo ">>> $p"
  curl -s --max-time 30 "http://127.0.0.1:8081$p"; echo
done
echo ">>> upstream hits: $(curl -s --max-time 2 http://127.0.0.1:9101/_hits)"
echo ">>> upstream last: $(curl -s --max-time 2 http://127.0.0.1:9101/_last)"
pkill -f mock_upstream.py 2>/dev/null; pkill -x "$(basename "$BIN")" 2>/dev/null
exit 0
