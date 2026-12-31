#!/usr/bin/env python3
"""miniDuo 的範例伺服器：全部是假資料，只用 Python 標準函式庫。
  python3 server/demo_server.py                 # 埠 8787
  python3 server/demo_server.py --key 1234      # 要密碼（App 會跳出輸入框，之後用 cookie 記住）
接自己的設備時，把 handle_get／handle_post 裡的假資料換成真的就好。格式見 docs/API.md。"""
import argparse, hmac, json, secrets, struct, time, zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

STATE = {"vol": 35, "lamp": False, "playing": True, "song": 0, "scene": "work", "at": time.time()}
SONGS = [("Paper Lanterns", "Demo Trio", (232, 112, 84), (92, 40, 110)), ("Slow Tide", "Example Band", (52, 140, 190), (18, 40, 90)),
         ("Night Market", "Sample Quartet", (236, 176, 70), (150, 44, 60)), ("Green Room", "Demo Trio", (96, 176, 120), (20, 70, 80))]
CARDS = [("平面", "留白海報：一個圓就撐起整張"), ("動態", "圓形遮罩轉場：前後畫面共用同一個中心"), ("攝影", "側光靜物：只留一條亮邊"),
         ("剪輯", "形狀剪接：圓盤接到車輪"), ("平面", "雙色套印：錯位當成紋理"), ("手作", "紙雕燈罩：影子也是設計")]


def png(w, h, f):
    """f(x, y) 回傳 (r, g, b)，x、y 是 0–1。純 Python 產生 PNG，不用另外放圖檔。"""
    raw = b"".join(b"\0" + b"".join(bytes(max(0, min(255, int(c))) for c in f(x / w, y / h)) for x in range(w)) for y in range(h))
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b"")


def picture(n, w=240, h=240):
    _, _, a, b = SONGS[n % len(SONGS)]
    cx, cy, r = 0.3 + 0.13 * (n % 4), 0.35 + 0.1 * (n % 3), 0.2 + 0.04 * (n % 3)
    def f(x, y):
        k = (x + y) / 2
        base = [a[i] * (1 - k) + b[i] * k for i in range(3)]
        return [min(255, c * 1.1 + 50) for c in base] if (x - cx) ** 2 + ((y - cy) * h / w) ** 2 < r * r else base
    return png(w, h, f)


def track(i):
    t, a, _, _ = SONGS[i % len(SONGS)]
    return {"id": f"demo{i}", "title": t, "artist": a, "album": "Demo Album", "cover": ""}


PAGE = """<!doctype html><html lang="zh-Hant"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="miniduo" content="1"><title>範例面板</title>
<style>
/* iOS 12 沒有 flex gap、inset、min()，這裡都用 margin */
body{margin:0;background:#15161c;color:#fff;font:17px -apple-system,sans-serif}
.miniduo,.miniduo body{background:transparent}.miniduo body{padding-right:104px}
main{padding:44px 24px 24px 53px}h1{font-size:34px;margin:0 0 20px}
.row{display:flex}.card{flex:1;padding:24px;border-radius:28px;background:rgba(255,255,255,.14);margin-right:16px}.card:last-child{margin-right:0}
h2{font-size:15px;margin:0 0 14px;opacity:.7}b{font-size:44px;font-weight:600}
button{display:block;width:100%;min-height:56px;margin-top:16px;border:0;border-radius:20px;background:rgba(255,255,255,.18);color:#fff;font:600 17px -apple-system,sans-serif}
button:active{background:rgba(255,255,255,.34)}
</style><main><h1>範例面板</h1><div class="row">
<div class="card"><h2>時間</h2><b id="t"></b></div>
<div class="card"><h2>音量</h2><b id="v">–</b><button onclick="vol(-5)">小聲</button><button onclick="vol(5)">大聲</button></div>
<div class="card"><h2>檯燈</h2><b id="l">–</b><button onclick="lamp()">切換</button></div></div></main>
<script>
function $(i){return document.getElementById(i)}
function show(j){$('v').textContent=j.vol+'%';$('l').textContent=j.lamp?'開':'關'}
function api(u,m){return fetch(u,{method:m||'GET',credentials:'same-origin'}).then(function(r){return r.json()}).then(show).catch(function(){$('v').textContent=$('l').textContent='連不到'})}
var cur=35;function vol(d){cur=Math.max(0,Math.min(100,parseInt($('v').textContent,10)+d||cur));api('/api/ctl?vol='+cur,'POST')}
function lamp(){api('/api/lamp?toggle=1','POST')}
function tick(){var d=new Date();$('t').textContent=d.getHours()+':'+('0'+d.getMinutes()).slice(-2)}
tick();setInterval(tick,1000);api('/api/ctl');
</script></html>"""


class Handler(BaseHTTPRequestHandler):
    key, token = None, secrets.token_urlsafe(24)
    protocol_version = "HTTP/1.1"

    def send(self, code, body, kind="application/json; charset=utf-8", head=()):
        d = body if isinstance(body, bytes) else (body if isinstance(body, str) else json.dumps(body, ensure_ascii=False)).encode()
        self.send_response(code)
        for k, v in [("Content-Type", kind), ("Content-Length", str(len(d))), ("Cache-Control", "no-store"), *head]:
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(d)

    def allowed(self):
        if not self.key:
            return True
        got = [c.strip()[5:] for c in self.headers.get("Cookie", "").split(";") if c.strip().startswith("desk=")]
        return any(hmac.compare_digest(g, self.token) for g in got)

    def do_GET(self):
        u = urlparse(self.path)
        if not self.allowed() and u.path != "/api/state":   # 正在播什麼不用密碼，其他都要
            return self.send(401, {"error": "locked"}) if u.path.startswith("/api/") else self.send(401, "先在主畫面輸入面板密碼", "text/html; charset=utf-8")
        self.handle_get(u.path, {k: v[0] for k, v in parse_qs(u.query).items()})

    def do_POST(self):
        u = urlparse(self.path)
        body = self.rfile.read(min(int(self.headers.get("Content-Length") or 0), 4096)).decode("utf-8", "replace")
        if u.path == "/unlock":
            ok = not self.key or hmac.compare_digest(parse_qs(body).get("key", [""])[0].encode(), self.key.encode())
            if not ok:
                time.sleep(1)   # 擋一下亂猜
                return self.send(403, {"ok": False})
            return self.send(200, {"ok": True}, head=[("Set-Cookie", f"desk={self.token}; Path=/; Max-Age=31536000")])
        if not self.allowed():
            return self.send(401, {"error": "locked"})
        self.handle_post(u.path, {k: v[0] for k, v in parse_qs(u.query).items()})

    # ---- 下面換成自己的資料 ----
    def handle_get(self, p, q):
        now = time.time()
        if p == "/api/state":
            t, a, _, _ = SONGS[STATE["song"]]
            return self.send(200, {"source": "客廳", "title": t, "artist": a, "playing": STATE["playing"], "idle": False, "cover": f"/cover/{STATE['song']}.png"})
        if p == "/api/ctl":
            return self.send(200, {"vol": STATE["vol"], "muted": STATE["vol"] == 0, "lamp": STATE["lamp"]})
        if p == "/api/news":
            return self.send(200, {"market": [{"name": "範例甲", "pct": 0.8}, {"name": "範例乙", "pct": -0.4}, {"name": "範例丙", "pct": 1.6}],
                                   "stories": [{"title": "這是範例標題，換成自己的新聞來源"}, {"title": "每五分鐘更新一次，最多顯示三則"}, {"title": "格式寫在 docs/API.md"}]})
        if p == "/api/devices":
            return self.send(200, {"items": [{"id": "mac", "name": "Mac", "ok": True, "bat": 82, "ac": True, "note": "充電中"},
                                             {"id": "host", "name": "伺服器", "ok": True, "short": "開著", "note": "已開機 12 天", "host": True},
                                             {"id": "phone", "name": "備用機", "ok": True, "bat": 18, "ac": False, "note": "使用電池"}]})
        if p == "/api/usage":
            return self.send(200, {"t": now, "items": [
                {"name": "服務甲", "color": "#D97757", "short": {"pct": 42, "at": now + 7200}, "week": {"pct": 61, "at": now + 260000}},
                {"name": "服務乙", "color": "#0A84FF", "short": {"pct": 15, "at": now + 9000}, "week": {"pct": 33, "at": now + 400000}}]})
        if p == "/api/wall":
            return self.send(200, {"cards": [{"id": f"demo-{i}", "title": t, "cat": c, "date": f"2030-01-0{i + 1}", "imgs": [f"demo-{i}.png"],
                                              "body": "## 好在哪\n- 主體只有一個，視線不會跑掉\n- 顏色兩種，對比夠大\n\n## 可以用在\n- 片頭、封面"} for i, (c, t) in enumerate(CARDS)]})
        if p.startswith("/api/wall/demo-") or p.startswith("/cover/"):
            n = "".join(c for c in p.rsplit("/", 1)[1] if c.isdigit())
            return self.send(200, picture(int(n or 0) % 100, 360 if "wall" in p else 240, 270 if "wall" in p else 240), "image/png")
        if p.startswith("/api/sp/"):   # 音樂服務頁：接 Spotify Web API 的地方
            k, t = p[8:], [track(i) for i in range(4)]
            if k == "home":
                return self.send(200, {"recent": t, "artists": [], "tracks": t})
            if k == "now":
                return self.send(200, {**t[STATE["song"]], "playing": STATE["playing"], "progress": 42000, "duration": 210000, "device": "範例"})
            return self.send(200, {"items": t if q.get("kind") in ("track", "tracks") else [], "tracks": t if k == "queue" else [], "next": ""})
        if p in ("/", "/index.html", "/lights.html", "/chart.html"):
            return self.send(200, PAGE, "text/html; charset=utf-8")
        self.send(404, {"error": "not found"})

    def handle_post(self, p, q):
        if p == "/api/ctl":
            try:
                STATE["vol"] = max(0, min(100, int(q.get("vol", ""))))
            except ValueError:
                return self.send(400, {"error": "vol 要是 0–100"})
        elif p == "/api/lamp":
            STATE["lamp"] = not STATE["lamp"]
        elif p in ("/api/next", "/api/prev"):
            STATE["song"] = (STATE["song"] + (1 if p.endswith("next") else -1)) % len(SONGS)
        elif p == "/api/toggle":
            STATE["playing"] = not STATE["playing"]
        elif p == "/api/scene":
            if q.get("name") not in ("movie", "work", "sleep"):
                return self.send(400, {"error": "沒有這個情境"})
            STATE["scene"] = q["name"]
        elif p.startswith("/api/sp/"):
            return self.send(200, {"error": "範例伺服器沒有接音樂服務"})
        else:
            return self.send(404, {"error": "not found"})
        self.send(200, {"ok": True, "vol": STATE["vol"], "lamp": STATE["lamp"]})

    def log_message(self, f, *a):
        print(time.strftime("%H:%M:%S"), self.command, urlparse(self.path).path, flush=True)


class Server(ThreadingHTTPServer):
    daemon_threads = True

    def handle_error(self, request, client_address):   # iPad 睡著或離線時會直接斷線，不用印一大串
        import sys
        if not isinstance(sys.exc_info()[1], (ConnectionError, TimeoutError)):
            super().handle_error(request, client_address)


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("--port", type=int, default=8787)
    a.add_argument("--host", default="0.0.0.0", help="只給本機用就寫 127.0.0.1")
    a.add_argument("--key", help="面板密碼；不寫就不用密碼")
    a = a.parse_args()
    Handler.key = a.key
    print(f"範例伺服器在 http://{a.host}:{a.port}（假資料）")
    Server((a.host, a.port), Handler).serve_forever()
