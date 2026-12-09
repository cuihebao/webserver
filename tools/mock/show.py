import sys, json, re
for line in sys.stdin:
    line = line.rstrip()
    if line.startswith("{"):
        try:
            d = json.loads(line)
            if "items" in d:
                d["items"] = [f'{i["title"][:34]} -> {i["url"][:48]}' for i in d["items"]]
            print(json.dumps(d, ensure_ascii=False)); continue
        except Exception:
            pass
    print(line)
