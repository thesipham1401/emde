"""One bell: rings once per press, rests in between, writes down who pressed."""
import csv
import sys
import threading
import time
from datetime import datetime
from pathlib import Path

from .relay import RelayError

COLUMNS = ["thoi_diem", "nguoi_bam", "ket_qua"]


class TooSoon(Exception):
    pass


class Bell:
    def __init__(self, relay, seconds, rest, log, clock=time.monotonic):
        self.relay, self.seconds, self.rest = relay, seconds, rest
        self.log, self.clock = Path(log), clock
        self._ringing = threading.Lock()
        self._ready_at = clock()
        self._last = self._last_by = self._error = None

    def press(self, who):
        if not self._ringing.acquire(blocking=False):
            raise TooSoon
        try:
            if self.clock() < self._ready_at:
                raise TooSoon
            at = datetime.now()
            try:
                self.relay.pulse(self.seconds)
            except RelayError as e:
                self._error = str(e)
                self._write(at, who, str(e))
                raise
            self._error = None
            self._last, self._last_by = at.strftime("%H:%M:%S"), who
            self._ready_at = self.clock() + self.rest
            self._write(at, who, "đã kêu")
        finally:
            self._ringing.release()

    def status(self):
        now = self.clock()
        wait = self.rest if self._ringing.locked() else max(0, self._ready_at - now)
        return {"now": now, "wait": wait, "last": self._last, "last_by": self._last_by, "error": self._error}

    def _write(self, at, who, result):
        if who[:1] in "=+-@":
            who = "'" + who
        try:
            new = not self.log.exists()
            with open(self.log, "a", encoding="utf-8-sig" if new else "utf-8", newline="") as f:
                w = csv.writer(f)
                if new:
                    w.writerow(COLUMNS)
                w.writerow([at.isoformat(sep=" ", timespec="seconds"), who, result])
        except OSError as e:  # Excel locks an open file; the bell matters more
            print(f"Không ghi được nhật ký {self.log}: {e}", file=sys.stderr)
