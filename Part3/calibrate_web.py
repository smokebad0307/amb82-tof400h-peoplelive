"""Serve the updated calibration UI locally with an existing PeopleLive board."""
import http.client
import ipaddress
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit, parse_qs

PAGE = Path(__file__).with_name('PeopleLive').joinpath('Page.h').read_text(
    encoding='utf-8').split('R"PEOPLE(')[1].split(')PEOPLE"')[0]
HOME = """<!doctype html><meta charset=utf-8><title>PeopleLive 校正</title>
<style>body{background:#0b1116;color:#ecf3f6;font:18px/1.7 system-ui;
max-width:640px;margin:12vh auto;padding:24px}input,button{padding:14px;
font-size:17px;border-radius:8px;border:none}input{width:60%}
button{background:#94f6bc;cursor:pointer}strong{color:#94f6bc}</style>
<strong>PeopleLive　/　AMB82 MINI</strong><h1>鏡頭六點校正</h1>
<p>貼上目前能看到影像的開發板網址，再關閉原影像分頁，讓這個視窗接收影像。</p>
<form action="/view"><input name="ip" required placeholder="例如 http://192.168.1.105/">
<button>開啟校正畫面</button></form><p>鏡頭高度已設為 100 公分。請先準備捲尺，並讓鏡頭保持水平。</p>"""


class Handler(BaseHTTPRequestHandler):
    def reply(self, payload, meta=None, perf=None):
        self.send_response(200)
        self.send_header('Content-Type', 'image/jpeg' if meta else 'text/html; charset=utf-8')
        self.send_header('Cache-Control', 'no-store')
        self.send_header('Content-Length', str(len(payload)))
        if meta:
            self.send_header('X-People', meta)
        if perf:
            self.send_header('X-Perf', perf)
        self.end_headers()
        self.wfile.write(payload)

    def do_GET(self):
        url = urlsplit(self.path)
        if url.path == '/':
            return self.reply(HOME.encode())
        if url.path not in ('/view', '/frame'):
            return self.send_error(404)
        raw = parse_qs(url.query).get('ip', [''])[0].strip()
        try:
            ip = ipaddress.IPv4Address(urlsplit(raw if '://' in raw else 'http://' + raw).hostname)
            if not any(ip in ipaddress.ip_network(net)
                       for net in ['10.0.0.0/8', '172.16.0.0/12', '192.168.0.0/16']):
                raise ValueError
        except ValueError:
            return self.reply('<meta charset=utf-8>請返回並輸入開發板的區域網路 IPv4 網址。'.encode())
        if url.path == '/view':
            return self.reply(PAGE.replace("fetch('/frame'", f"fetch('/frame?ip={ip}'").encode())
        conn = http.client.HTTPConnection(str(ip), 80, timeout=3)
        try:
            conn.request('GET', '/frame', headers={'Connection': 'close'})
            response = conn.getresponse()
            meta = response.getheader('X-People')
            data = response.read(1000001)
            if response.status != 200 or not meta or len(data) > 1000000 or not data.startswith(b'\xff\xd8') or not data.endswith(b'\xff\xd9'):
                return self.send_error(502)
            self.reply(data, meta, response.getheader('X-Perf'))
        except (OSError, http.client.HTTPException):
            self.send_error(502)
        finally:
            conn.close()


if __name__ == '__main__':
    ThreadingHTTPServer(('127.0.0.1', 8766), Handler).serve_forever()
