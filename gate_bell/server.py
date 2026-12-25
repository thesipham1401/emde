"""The page with the button. Reachable only through Tailscale and from this computer."""
import ipaddress
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

from . import tailscale
from .bell import TooSoon
from .relay import RelayError

PAGE = Path(__file__).with_name("page.html")
NETWORKS = [ipaddress.ip_network(n) for n in ("127.0.0.0/8", "::1/128", "100.64.0.0/10", "fd7a:115c:a1e0::/48")]
LATE = 5  # seconds; an older press may be meant for a truck that has already left
MAX_BODY = 200


def allowed_peer(ip):
    try:
        ip = ipaddress.ip_address(ip)
    except ValueError:
        return False
    return any(ip in n for n in NETWORKS)


def allowed_host(host):
    """Refuses names a stranger's website could point at this computer."""
    try:
        name = urlsplit("//" + (host or "")).hostname or ""
    except ValueError:
        return False
    if allowed_peer(name):
        return True
    return bool(name) and ("." not in name and ":" not in name or name.endswith(".ts.net"))


class Server(ThreadingHTTPServer):
    allow_reuse_address = False  # on Windows it would let two copies share the port
    daemon_threads = True


def namer(who):
    known = {}

    def name(ip, port):
        if ip.startswith("127."):
            return "máy trạm"
        if ip not in known:
            found = who(ip, port)
            if found == ip:
                return ip
            known[ip] = found
        return known[ip]

    return name


def make_server(bell, port, simulated=False, who=tailscale.who, host="0.0.0.0"):
    name = namer(who)

    class Handler(BaseHTTPRequestHandler):
        timeout = 10

        def do_GET(self):
            if not self._allowed():
                return
            if self.path == "/":
                self._send(200, PAGE.read_bytes(), "text/html; charset=utf-8")
                name(*self.client_address[:2])  # looked up now so that the press does not wait for it
            elif self.path == "/trang-thai":
                self._json(200)
            else:
                self._json(404, "Không có trang này")

        def do_POST(self):
            if not self._allowed():
                return
            if self.path != "/bam":
                return self._json(404, "Không có trang này")
            # other websites cannot add this header without asking first
            if self.headers.get("X-Chuong") != "1":
                return self._json(403, "Không được phép")
            try:
                length = int(self.headers.get("Content-Length") or 0)
                if not 0 < length <= MAX_BODY:
                    raise ValueError
                at = json.loads(self.rfile.read(length))["luc"]
                if type(at) not in (int, float):
                    raise ValueError
            except (ValueError, KeyError, TypeError):
                return self._json(400, "Lệnh bấm không đúng")
            if not abs(bell.status()["now"] - at) <= LATE:  # written so that NaN is refused
                return self._json(409, "Lệnh tới trễ do mạng chậm nên chuông không kêu. Nhìn lại xe rồi bấm lại.")
            try:
                bell.press(name(*self.client_address[:2]))
            except TooSoon:
                return self._json(429, "Chuông vừa kêu, chờ vài giây")
            except RelayError as e:
                return self._json(502, str(e))
            self._json(200)

        def _allowed(self):
            if allowed_peer(self.client_address[0]) and allowed_host(self.headers.get("Host")):
                return True
            self.close_connection = True
            self._send(403, "Chỉ vào được qua Tailscale".encode(), "text/plain; charset=utf-8")
            return False

        def _json(self, code, error=None):
            body = {**bell.status(), "simulated": simulated}
            if error:
                body["error"] = error
            self._send(code, json.dumps(body).encode(), "application/json")

        def _send(self, code, data, kind):
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Frame-Options", "DENY")
            self.end_headers()
            self.wfile.write(data)

        def log_message(self, *args):
            pass

    return Server((host, port), Handler)
