#!/usr/bin/env python3
"""本地模拟搜索上游，用来在没有外网时验证 main.cpp 的解析、降级、冷却和缓存逻辑。

    python3 tools/mock/mock_upstream.py 9101

路由（都带 ?q=关键词，可再加 &mode=xxx 覆盖默认行为）：
  /google   默认返回 2025-01 之后真实 Google 的「需要 JavaScript」壳页（0 条结果）
  /bing     默认返回正常结果页；mode=captcha 返回验证码页；mode=empty 返回「无结果」页
  /ddg      默认返回 html.duckduckgo.com 版式的结果页（含一条广告）
  /serper   POST JSON，模拟 google.serper.dev（organic 后面故意跟一段 peopleAlsoAsk）
  /brave    GET，模拟 Brave Search API（缺少 X-Subscription-Token 返回 401）
  /_hits    各路由被访问次数（JSON），用来检查冷却/缓存是否真的少打了上游
  /_last    各路由最近一次请求（路径、头、POST 体）
  /_reset   清零
"""
import json, sys, base64
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

HITS = {}
LAST = {}   # 每个路由最近一次收到的完整路径 / 请求头 / POST 体，用来核对参数有没有真的发出去

PAD = "<script>" + ("var _=0;" * 120) + "</script>"  # 真实壳页有几十 KB 脚本，这里凑够 512 字节以上

GOOGLE_SHELL = ("<!DOCTYPE html><html><head><title>Google Search</title></head><body>"
    '<noscript><style>table,div,span,p{display:none}</style>'
    '<meta content="0;url=/httpservice/retry/enablejs?sei=AbCdEf" http-equiv="refresh">'
    '<div style="display:block">Please click <a href="/httpservice/retry/enablejs?sei=AbCdEf">here</a> '
    'if you are not redirected within a few seconds.</div></noscript>' + PAD + "</body></html>")

def ck(url):  # Bing 的外链包装：bing.com/ck/a?...&u=a1<base64url>
    b = base64.urlsafe_b64encode(url.encode()).decode().rstrip("=")
    return "https://www.bing.com/ck/a?!&&p=abc&u=a1" + b + "&ntb=1"

def bing_ok(q):
    items = [
        ("Python (programming language) - Wikipedia", "https://en.wikipedia.org/wiki/Python_(programming_language)",
         "Python is a high-level, general-purpose programming language. Its design philosophy emphasizes code readability."),
        ("Welcome to Python.org", "https://www.python.org/",
         "The official home of the Python Programming Language. Download, docs, community and more for developers."),
        ("Python Tutorial - W3Schools", "https://www.w3schools.com/python/",
         "Python is a popular programming language. Python can be used on a server to create web applications."),
    ]
    lis = ""
    for t, u, s in items:
        lis += (f'<li class="b_algo"><h2><a href="{ck(u)}">{t}</a></h2>'
                f'<div class="b_caption"><p>{s}</p></div><cite>{u}</cite></li>')
    return f"<!DOCTYPE html><html><body><ol id='b_results'>{lis}</ol>{PAD}</body></html>"

BING_CAPTCHA = ("<html><head><title>Verify</title></head><body><h1>One last step</h1>"
                "<p>Please solve the challenge below to continue. captcha</p>" + PAD + "</body></html>")
BING_EMPTY = ("<html><body><ol id='b_results'><li class='b_no'><h1>There are no results for xyzzy</h1></li></ol>"
              + PAD + "</body></html>")

def ddg(q):
    return ("<html><body>"
      '<div class="result result--ad"><a class="result__a" href="//duckduckgo.com/y.js?ad_domain=shop.example&u3=https%3A%2F%2Fwww.bing.com%2Faclick%3Fld%3Dxx">Buy Python Now</a>'
      '<a class="result__snippet" href="x">Sponsored deal on snakes that is long enough to pass.</a></div>'
      '<div class="result"><a class="result__a" href="//duckduckgo.com/l/?uddg=https%3A%2F%2Fdocs.python.org%2F3%2F&rut=1">3.13 Documentation</a>'
      '<a class="result__snippet" href="x">Welcome! This is the official documentation for Python 3.13.</a></div>'
      + PAD + "</body></html>")

SERPER_JSON = json.dumps({
    "searchParameters": {"q": "python", "gl": "us", "hl": "en"},
    "organic": [
        {"title": "Python.org", "link": "https://www.python.org/", "snippet": "The official home of the Python Programming Language.", "position": 1},
        {"title": "Python Tutorial", "link": "https://www.w3schools.com/python/", "snippet": "Python is a popular programming language.", "position": 2},
    ],
    "peopleAlsoAsk": [
        {"question": "What is Python used for?", "snippet": "Web, data, automation.", "title": "Python uses - Example", "link": "https://example.com/uses"},
    ],
})

BRAVE_JSON = json.dumps({
    "type": "search",
    "query": {"original": "python"},
    "web": {"type": "search", "results": [
        {"title": "<strong>Python</strong> Programming Language", "url": "https://www.python.org/",
         "description": "The official home of the <strong>Python</strong> Programming Language &amp; docs.",
         "meta_url": {"scheme": "https", "netloc": "python.org", "path": ""}, "profile": {"name": "Python.org", "url": "https://www.python.org/"}},
        {"title": "Python (programming language)", "url": "https://en.wikipedia.org/wiki/Python_(programming_language)",
         "description": "Python is a high-level, general-purpose programming language."},
    ]},
    "videos": {"type": "videos", "results": [{"title": "Python in 100 seconds", "url": "https://youtube.com/watch?v=x"}]},
})

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        u = urlparse(self.path); qs = parse_qs(u.query); mode = (qs.get("mode") or [""])[0]
        q = (qs.get("q") or [""])[0]
        if u.path == "/_hits":
            return self._send(json.dumps(HITS), "application/json")
        if u.path == "/_last":
            return self._send(json.dumps(LAST, ensure_ascii=False), "application/json")
        if u.path == "/_reset":
            HITS.clear(); LAST.clear(); return self._send("{}", "application/json")
        HITS[u.path] = HITS.get(u.path, 0) + 1
        LAST[u.path] = {"path": self.path, "accept-language": self.headers.get("Accept-Language", ""),
                        "token": self.headers.get("X-Subscription-Token", "")}
        if u.path == "/brave":
            if self.headers.get("X-Subscription-Token") != "k":
                return self._send('{"error":"bad token"}', "application/json", 401)
            return self._send(BRAVE_JSON, "application/json")
        if u.path == "/google":
            return self._send(GOOGLE_SHELL)
        if u.path == "/bing":
            return self._send({"captcha": BING_CAPTCHA, "empty": BING_EMPTY}.get(mode) or bing_ok(q))
        if u.path == "/ddg":
            return self._send(ddg(q))
        self._send("not found", code=404)
    def do_POST(self):
        u = urlparse(self.path)
        n = int(self.headers.get("Content-Length") or 0)
        body = self.rfile.read(n).decode("utf-8", "replace")
        HITS[u.path] = HITS.get(u.path, 0) + 1
        LAST[u.path] = {"path": self.path, "body": body, "key": self.headers.get("X-API-KEY", "")}
        if u.path == "/serper":
            if self.headers.get("X-API-KEY") != "k":
                return self._send('{"message":"Unauthorized"}', "application/json", 403)
            return self._send(SERPER_JSON, "application/json")
        self._send("not found", code=404)
    def _send(self, body, ctype="text/html; charset=utf-8", code=200):
        b = body.encode(); self.send_response(code)
        self.send_header("Content-Type", ctype); self.send_header("Content-Length", str(len(b)))
        self.end_headers(); self.wfile.write(b)

if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 9101
    ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
