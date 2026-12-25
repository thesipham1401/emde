"""Weigh tickets: when each truck was weighed, and the plate typed at that time.

Every weighing program exports its own layout, so columns are recognised by what is in
them, not by their names. The names can still be given when the guess is wrong.
"""
import csv
import io
import re
from dataclasses import dataclass, replace
from datetime import datetime, time, timedelta
from pathlib import Path

ENOUGH = 0.3  # share of a column's cells that must fit for it to count as that kind

_DATE = re.compile(r"(\d{1,4})[/.-](\d{1,2})[/.-](\d{4}|\d{1,2})(?!\d)")
_TIME = re.compile(r"(\d{1,2})[:hH](\d{2})(?::(\d{2}))?(?:\.\d+)?\s*(SA|CH|AM|PM)?", re.I)
_PLATE = re.compile(r"\d{2}[A-Z][A-Z0-9]?\d{4,5}")


@dataclass(frozen=True)
class Weighing:
    time: datetime
    plate: str = ""


@dataclass
class Tickets:
    weighings: list
    time_columns: list
    plate_column: str
    unread: int  # rows with a plate but no time that could be read


@dataclass
class Window:
    start: datetime
    end: datetime
    weighings: list


def _split(value):
    """(date or None, time or None) of one cell. Midnight counts as a date without a time."""
    if isinstance(value, datetime):
        return value.date(), value.time().replace(microsecond=0) if value.time() != time() else None
    if isinstance(value, time):
        return None, value.replace(microsecond=0)
    if not isinstance(value, str):
        return None, None
    text, day, clock = value.strip(), None, None
    try:
        m = _DATE.search(text)
        if m:
            a, b, c = map(int, m.groups())
            day = datetime(a, b, c).date() if len(m[1]) == 4 else datetime(c, b, a).date()
            if day.year < 2000:
                return None, None
            text = (text[:m.start()] + text[m.end():]).strip(" ,-T")
        if text:
            m = _TIME.fullmatch(text)
            if not m:
                return None, None
            h = int(m[1])
            if m[4] and h <= 12:
                h = h % 12 + (12 if m[4].upper() in ("CH", "PM") else 0)
            clock = time(h, int(m[2]), int(m[3] or 0))
    except ValueError:
        return None, None
    return day, clock


def parse_when(value):
    day, clock = _split(value)
    return datetime.combine(day, clock) if day and clock else None


def _is_plate(value):
    return isinstance(value, str) and bool(_PLATE.match(re.sub(r"[^0-9A-Z]", "", value.upper())))


def _cells(path):
    path = Path(path)
    kind = path.suffix.lower()
    if kind == ".xls":
        raise ValueError(f"{path.name}: hãy mở bằng Excel rồi lưu lại (Save As) thành .xlsx")
    if kind in (".xlsx", ".xlsm"):
        import openpyxl
        book = openpyxl.load_workbook(path, read_only=True, data_only=True)
        try:
            return [list(r) for r in book.active.iter_rows(values_only=True)]
        finally:
            book.close()
    data = path.read_bytes()
    if data[:2] in (b"\xff\xfe", b"\xfe\xff"):
        text = data.decode("utf-16")
    else:
        try:
            text = data.decode("utf-8-sig")
        except UnicodeDecodeError:
            text = data.decode("cp1258", errors="replace")
    sep = max(",;\t", key=text.count)
    return list(csv.reader(io.StringIO(text, newline=""), delimiter=sep))


def _filled(value):
    return value is not None and value != ""


def read(path, time_columns=None, plate_column=None):
    rows = _cells(path)
    width = max(map(len, rows), default=0)
    rows = [r + [None] * (width - len(r)) for r in rows]
    parts = [[_split(v) for v in r] for r in rows]
    first = next((i for i, r in enumerate(parts) if any(d or c for d, c in r)), len(rows))

    def name(col):
        for r in reversed(rows[:first]):
            if _filled(r[col]):
                return str(r[col]).strip()
        return f"cột {col + 1}"

    def find(wanted):
        for r in reversed(rows[:first]):
            for col, v in enumerate(r):
                if _filled(v) and str(v).strip().casefold() == wanted.strip().casefold():
                    return col
        there = ", ".join(name(c) for c in range(width))
        raise ValueError(f'không có cột "{wanted}". Các cột trong tệp: {there}')

    def share(col, fits):
        filled = [i for i in range(first, len(rows)) if _filled(rows[i][col])]
        return sum(bool(fits(i, col)) for i in filled) / len(filled) if filled else 0

    cols = range(width)
    full = [c for c in cols if share(c, lambda i, c: all(parts[i][c])) >= ENOUGH]
    dates = [c for c in cols if share(c, lambda i, c: parts[i][c][0] and not parts[i][c][1]) >= ENOUGH]
    clocks = [c for c in cols if share(c, lambda i, c: parts[i][c][1] and not parts[i][c][0]) >= ENOUGH]
    if time_columns:
        chosen = [find(n) for n in time_columns]
    else:
        chosen = full or (clocks if dates else [])
    if not chosen:
        raise ValueError(f"{Path(path).name}: không thấy cột nào có đủ ngày và giờ cân")

    if plate_column:
        plate_at = find(plate_column)
    else:
        plate_at = max(cols, key=lambda c: share(c, lambda i, c: _is_plate(rows[i][c])))
        if share(plate_at, lambda i, c: _is_plate(rows[i][c])) < ENOUGH:
            plate_at = None

    def when(i, col):
        day, clock = parts[i][col]
        if clock and not day and dates:
            near = max((c for c in dates if c < col), default=dates[0])
            day = parts[i][near][0]
        return datetime.combine(day, clock) if day and clock else None

    found, unread = {}, 0
    for i in range(first, len(rows)):
        plate = str(rows[i][plate_at]).strip() if plate_at is not None and _filled(rows[i][plate_at]) else ""
        times = [t for t in (when(i, c) for c in chosen) if t]
        unread += bool(plate) and not times
        for t in times:
            found[Weighing(t, plate)] = None  # a dict keeps the order and drops repeats
    if not found:
        raise ValueError(f"{Path(path).name}: không đọc được giờ cân nào")
    return Tickets(sorted(found, key=lambda w: w.time), [name(c) for c in chosen],
                   name(plate_at) if plate_at is not None else "", unread)


def shifted(weighings, seconds):
    return [replace(w, time=w.time + timedelta(seconds=seconds)) for w in weighings]


def thin_out(weighings, limit):
    """At most `limit` weighings, spread evenly so day and night both stay in."""
    n = len(weighings)
    if not limit or n <= limit:
        return weighings
    if limit == 1:
        return [weighings[n // 2]]
    return [weighings[round(i * (n - 1) / (limit - 1))] for i in range(limit)]


def windows(weighings, before, after, shift=0):
    """Stretches of time to look at. Those that overlap are joined."""
    out = []
    for w in sorted(shifted(weighings, shift), key=lambda w: w.time):
        start, end = w.time - timedelta(seconds=before), w.time + timedelta(seconds=after)
        if out and start <= out[-1].end:
            out[-1].end = max(end, out[-1].end)
            out[-1].weighings.append(w)
        else:
            out.append(Window(start, end, [w]))
    return out
