# The page under work (web/index.html), with the machines from the installed mod (8787) and the ground from preview.exe
# (8791). Commands are refused, so nothing clicked here reaches the game.   python preview.py  ->  http://127.0.0.1:8790/
import http.server, os, urllib.request
PAGE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "web", "index.html")
class H(http.server.BaseHTTPRequestHandler):
    def send(self, code, typ, body):
        self.send_response(code); self.send_header("Content-Type", typ); self.send_header("Content-Length", str(len(body))); self.send_header("Cache-Control", "no-store"); self.end_headers(); self.wfile.write(body)
    def do_GET(self):
        if self.path.split("?")[0] == "/": return self.send(200, "text/html; charset=utf-8", open(PAGE, "rb").read())
        port = 8791 if self.path.startswith(("/api/terrain", "/api/trees", "/api/features")) else 8787
        try:
            with urllib.request.urlopen("http://127.0.0.1:%d%s" % (port, self.path), timeout=10) as r: self.send(r.status, r.headers.get("Content-Type", ""), r.read())
        except Exception as e: self.send(502, "text/plain", str(e).encode())
    def do_POST(self): self.send(200, "application/json", b'{"ok":false,"error":"preview: commands are off"}')
    def log_message(self, *a): pass
http.server.ThreadingHTTPServer(("127.0.0.1", 8790), H).serve_forever()
