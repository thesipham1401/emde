"""Turn frames into sample pictures plus one list (CSV) to be labelled."""
import csv
import io
import os
from dataclasses import dataclass, field
from datetime import timedelta
from pathlib import Path

import cv2

from .stops import StopFinder, mark_empty

LIST = "danh_sach.csv"
FIELDS = ["tep", "loai", "su_kien", "nguon", "giay", "thoi_diem", "do_net",
          "khung", "do_tin", "bien_so_phieu", "bien_so_may", "cach_gan", "bien_so"]
TRUCK, EMPTY = "co_xe", "nghi_trong"
TICKET_SLACK = 5  # seconds a ticket may lie outside the stop it belongs to


@dataclass
class Result:
    seconds: float = 0.0
    trucks: int = 0
    empty: int = 0
    weighings: int = 0  # tickets looked for
    matched: int = 0    # tickets with a truck standing there at that time


@dataclass
class Segment:
    """One unbroken piece of video. `start` is the clock time of second 0 of its frames."""
    frames: object
    source: str
    prefix: str
    start: object = None
    weighings: list = field(default_factory=list)


@dataclass
class _Found:
    stop: object
    rows: list
    weighings: list = field(default_factory=list)

    @property
    def plate(self):
        return " / ".join(dict.fromkeys(w.plate for w in self.weighings if w.plate))


def save_jpeg(path, frame):
    """cv2.imwrite cannot write to a path with Vietnamese letters on Windows."""
    ok, data = cv2.imencode(".jpg", frame, [cv2.IMWRITE_JPEG_QUALITY, 95])
    if not ok:
        raise OSError(f"không ghi được {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data.tobytes())


def read_list(out):
    path = Path(out) / LIST
    if not path.exists():
        return []
    data = path.read_bytes()
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:  # Excel can save it in the Windows code page
        text = data.decode("cp1258", errors="replace")
    head = text.split("\n", 1)[0]
    # Excel with Vietnamese settings writes semicolons
    return list(csv.DictReader(io.StringIO(text, newline=""), delimiter=max(",;\t", key=head.count)))


def check_writable(out):
    """Raises PermissionError while Excel holds the list open."""
    path = Path(out) / LIST
    if path.exists():
        with open(path, "r+b"):
            pass


def _write_csv(path, rows):
    # written beside it first: a crash half way must not cost the labels
    part = path.with_suffix(".part")
    with open(part, "w", encoding="utf-8-sig", newline="") as f:
        w = csv.DictWriter(f, FIELDS, extrasaction="ignore", lineterminator="\n")
        w.writeheader()
        w.writerows(rows)
    try:
        os.replace(part, path)
    except PermissionError:
        part.unlink()
        raise


def write_list(out, rows):
    _write_csv(Path(out) / LIST, rows)


def _save_list(out, prefix, rows):
    try:
        _write_csv(out / LIST, read_list(out) + rows)
    except PermissionError:
        _write_csv(out / f"danh_sach_{prefix}.csv", rows)


def _give_tickets(segment, found):
    """Each ticket goes to the stop nearest to its time."""
    for w in segment.weighings:
        t = (w.time - segment.start).total_seconds()

        def distance(f):
            return max(f.stop.start - t, t - f.stop.end, 0)
        nearest = min(found, key=distance, default=None)
        if nearest and distance(nearest) <= TICKET_SLACK:
            nearest.weighings.append(w)


def _which_empty(found):
    marks = mark_empty([f.stop for f in found])
    plates = {f.plate for f, empty in zip(found, marks) if empty}
    if len(plates) == 1 and "" not in plates:
        # the scene that came back is one truck weighed twice, not the empty yard
        return [False] * len(found)
    return marks


def run_segments(segments, out, region=None, per_stop=3):
    """Pictures are written as they are found, so an interrupted run keeps its samples.

    region: (x, y, w, h), or a function giving it, for when it is picked on the first frame.
    """
    out = Path(out)
    result = Result()
    found = []

    def store(segment, stop, number):
        event = f"{segment.prefix}_{number:04d}"
        rows = []
        for k, (t, sharp, frame) in enumerate(stop.shots, 1):
            name = f"{TRUCK}/{event}_{k}.jpg"
            save_jpeg(out / name, frame)
            when = ""
            if segment.start:
                when = (segment.start + timedelta(seconds=t)).isoformat(timespec="seconds")
            rows.append({"tep": name, "loai": TRUCK, "su_kien": event, "nguon": segment.source,
                         "giay": f"{t:.1f}", "thoi_diem": when, "do_net": f"{sharp:.0f}"})
        stop.shots = []  # full frames are large; the thumbnail is enough from here on
        found.append(_Found(stop, rows))

    def one(segment):
        finder = StopFinder(per_stop=per_stop)
        before = len(found)
        try:
            for t, frame in segment.frames:
                result.seconds = t
                finder.region = region() if callable(region) else region
                stop = finder.push(t, frame)
                if stop:
                    store(segment, stop, len(found) - before + 1)
        finally:
            stop = finder.finish()
            if stop:
                store(segment, stop, len(found) - before + 1)
            result.weighings += len(segment.weighings)
            _give_tickets(segment, found[before:])

    prefix = "moi"
    try:
        for segment in segments:
            prefix = segment.prefix
            one(segment)
    finally:
        for f, empty in zip(found, _which_empty(found)):
            result.empty += empty
            result.trucks += not empty
            result.matched += 0 if empty else len(f.weighings)
            for r in f.rows:
                if empty:
                    name = r["tep"].replace(TRUCK, EMPTY, 1)
                    (out / EMPTY).mkdir(exist_ok=True)
                    (out / r["tep"]).replace(out / name)
                    r.update(tep=name, loai=EMPTY)
                else:
                    r["bien_so_phieu"] = f.plate
        if found:
            _save_list(out, prefix, [r for f in found for r in f.rows])
    return result


def run(frames, source, prefix, out, start=None, region=None, per_stop=3, weighings=()):
    """One video from start to end."""
    return run_segments([Segment(frames, source, prefix, start, list(weighings))], out, region, per_stop)
