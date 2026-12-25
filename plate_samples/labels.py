"""Giving every truck its plate: two independent hints, and a person who decides.

Hint one is the plate typed on the weigh ticket, hint two what the model reads. Typing
mistakes and reading mistakes are seldom the same, so where both agree the label is
nearly certain, and the person's time goes to the rest.
"""
import json
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import unquote

from . import extract, plates

BY_HAND, AUTOMATIC = "nguoi", "tu_dong"
UNREADABLE, NO_TRUCK = "KHONG_DOC_DUOC", "KHONG_CO_XE"
SAVE_EVERY = 100
UNSURE = 0.5
PAGE = Path(__file__).with_name("label.html")


def pre_read(out, reader, progress=lambda done, total: None):
    """Read the plate on every picture not read before."""
    out = Path(out)
    rows = extract.read_list(out)
    todo = [r for r in rows if not r.get("do_tin")]
    for i, r in enumerate(todo, 1):
        text, sure, box = reader.read_file(out / r["tep"])
        r["bien_so_may"], r["do_tin"] = text, f"{sure:.2f}"
        r["khung"] = ",".join(map(str, box)) if box else ""
        if i % SAVE_EVERY == 0:
            extract.write_list(out, rows)
            progress(i, len(todo))
    if todo:
        extract.write_list(out, rows)
    return len(todo)


def _agree(ticket, machine):
    # one ticket can name truck and trailer: 51C-123.45 / 51R-678.90
    return bool(machine) and machine in [plates.normalise(p) for p in ticket.split("/")]


def events(out):
    """One entry for each truck, in the order of the list."""
    groups = {}
    for r in extract.read_list(out):
        groups.setdefault(r["su_kien"], []).append(r)
    result = []
    for event, rows in groups.items():
        machine, sure = plates.vote([(r.get("bien_so_may") or "", float(r.get("do_tin") or 0)) for r in rows])
        if sure < UNSURE and not plates.is_valid(machine):
            machine = ""  # noise: offering it would only invite a wrong Enter
        ticket = rows[0].get("bien_so_phieu") or ""
        label = rows[0].get("bien_so") or ""
        if rows[0]["loai"] == extract.EMPTY and not plates.is_valid(machine) and not label:
            continue
        if ticket and machine:
            state = "khop" if _agree(ticket, machine) else "khac"
        else:
            state = "chi_may" if machine else "chi_phieu" if ticket else "khong_co"
        rows = sorted(rows, key=lambda r: -float(r.get("do_net") or 0))
        result.append({"id": event, "state": state, "label": label, "how": rows[0].get("cach_gan") or "",
                       "ticket": ticket, "machine": machine, "sure": round(sure, 2),
                       "time": rows[0].get("thoi_diem") or "", "empty": rows[0]["loai"] == extract.EMPTY,
                       "shots": [{"file": r["tep"], "box": r.get("khung") or ""} for r in rows]})
    return result


def _set(rows, event, plate, how):
    hit = False
    for r in rows:
        if r["su_kien"] == event:
            r["bien_so"], r["cach_gan"] = plate, how if plate else ""
            hit = True
    return hit


def save(out, event, plate, how=BY_HAND):
    if plate not in (UNREADABLE, NO_TRUCK):
        plate = plates.normalise(plate)
    rows = extract.read_list(out)
    if not _set(rows, event, plate, how):
        raise KeyError(event)
    extract.write_list(out, rows)


def accept_agreeing(out):
    """Label the trucks on which ticket and model agree. Marked, so they can be told from
    labels a person gave: a test set must not hold labels the model had a part in."""
    rows = extract.read_list(out)
    chosen = [e for e in events(out) if e["state"] == "khop" and not e["label"]]
    for e in chosen:
        _set(rows, e["id"], e["machine"], AUTOMATIC)
    if chosen:
        extract.write_list(out, rows)
    return len(chosen)


def make_server(out, port):
    out = Path(out)
    lock = threading.Lock()

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def _send(self, code, body, kind="application/json; charset=utf-8"):
            if not isinstance(body, bytes):
                body = json.dumps(body, ensure_ascii=False).encode()
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def _from_here(self):
            """Only this page may talk to the server, not some web site open in the same browser."""
            own = {f"{h}:{self.server.server_address[1]}" for h in ("127.0.0.1", "localhost")}
            origin = self.headers.get("Origin")
            return self.headers.get("Host") in own and (not origin or origin.removeprefix("http://") in own)

        def do_GET(self):
            if not self._from_here():
                return self._send(403, {"error": "không được phép"})
            if self.path == "/":
                return self._send(200, PAGE.read_bytes(), "text/html; charset=utf-8")
            if self.path == "/api/events":
                with lock:
                    return self._send(200, events(out))
            if self.path.startswith("/anh/"):
                name = unquote(self.path[5:])
                with lock:
                    known = any(r["tep"] == name for r in extract.read_list(out))
                if known and (out / name).is_file():
                    return self._send(200, (out / name).read_bytes(), "image/jpeg")
            self._send(404, {"error": "không có"})

        def do_POST(self):
            if not self._from_here():
                return self._send(403, {"error": "không được phép"})
            try:
                body = json.loads(self.rfile.read(min(int(self.headers.get("Content-Length") or 0), 10000)) or "{}")
                with lock:
                    if self.path == "/api/label":
                        save(out, body["id"], str(body["plate"])[:20])
                        return self._send(200, {"ok": True})
                    if self.path == "/api/accept":
                        return self._send(200, {"count": accept_agreeing(out)})
            except PermissionError:
                return self._send(409, {"error": "Chưa lưu được: danh_sach.csv đang mở trong Excel, hãy đóng lại"})
            except (KeyError, TypeError, ValueError):
                return self._send(400, {"error": "yêu cầu sai"})
            self._send(404, {"error": "không có"})

    return ThreadingHTTPServer(("127.0.0.1", port), Handler)
