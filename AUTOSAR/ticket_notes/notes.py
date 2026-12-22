#!/usr/bin/env python3
"""Tìm và tổng kết ghi chú ticket. Chỉ dùng thư viện chuẩn, không gửi gì ra ngoài.

  python notes.py find <từ khóa...>     ghi chú khớp nhiều từ nhất đứng trước, kèm Lesson
  python notes.py review [YYYY-MM]      việc cần theo dõi, thống kê, Ask first, Reuse còn trống
"""
import re
import sys
import unicodedata
from collections import Counter
from datetime import date
from pathlib import Path

HERE = Path(__file__).resolve().parent
LISTS = ("module", "tags", "root_cause_type")
ALLOWED = {
    "role": {"driver", "integration", "support"},
    "root_cause_type": {"code", "config", "hw", "customer-usage", "spec", "tool", "unknown"},
    "status": {"open", "workaround", "watching", "closed"},
}
REQUIRED = ("id", "opened", "role", "module", "root_cause_type", "hours", "status")
MUST_WRITE = ("Root cause", "Ask first", "Lesson")
UNITS = {"hours": "h", "wait_days": "d"}
STOP_WORDS = {"a", "an", "the", "on", "in", "is", "of", "to", "has", "and", "at", "by"}
MAX_HITS = 10


def as_number(text, unit):
    m = re.fullmatch(rf"(\d+(?:[.,]\d+)?)\s*{unit}?", text)
    return float(m.group(1).replace(",", ".")) if m else None


def as_date(text):
    if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", text):   # Python mới nhận cả 20270119
        return None
    try:
        return date.fromisoformat(text)
    except ValueError:
        return None


def read(path):
    """Nội dung file và cảnh báo. File sai encoding vẫn đọc được phần lớn, không làm hỏng cả lệnh."""
    raw = path.read_bytes()
    if raw[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return raw.decode("utf-16", "replace"), ["lưu bằng UTF-16, hãy lưu lại bằng UTF-8"]
    try:
        return raw.decode("utf-8-sig"), []
    except UnicodeDecodeError:
        return raw.decode("cp1252", "replace"), ["không phải UTF-8, chữ có dấu bị hỏng, hãy lưu lại bằng UTF-8"]


class Note:
    def __init__(self, path):
        self.path = path
        text, self.problems = read(path)
        self.text = text.replace("\r\n", "\n")
        self.meta = {}
        body = self.text
        m = re.match(r"---\s*\n(.*?)\n---\s*(?:\n|$)", self.text, re.S)
        if m:
            body = self.text[m.end():]
            for line in m.group(1).splitlines():
                k = re.match(r"(\w+):(.*)", line)
                if k:
                    # Chú thích là "# " có dấu cách; "ticket #88" là nội dung
                    self.meta[k.group(1)] = re.sub(r"(^|\s)#(\s.*|$)", "", k.group(2)).strip().strip("\"'")
                elif line.strip() and not line.startswith("# "):
                    self.problems.append(f"dòng lạ trong YAML, có thể thiếu dòng --- đóng: '{line.strip()[:40]}'")
                    break
        else:
            self.problems.append("không có phần YAML giữa hai dòng ---")
        for key in LISTS:
            raw = self.meta.get(key, "").strip("[]")
            self.meta[key] = [v.strip(" \"'") for v in raw.split(",") if v.strip(" \"'")]
        body = re.sub(r"<!--.*?-->", "", body, flags=re.S)
        t = re.search(r"^# (.+)", body, re.M)
        self.title = t.group(1).strip() if t else "(không có tiêu đề)"
        if not t:
            self.problems.append("không có tiêu đề")
        self.sections = {}
        for part in re.split(r"^## ", body, flags=re.M)[1:]:
            name, _, content = part.partition("\n")
            self.sections[name.strip().lower()] = content.strip()
        self.check()

    def check(self):
        for key in REQUIRED:
            if not self.meta.get(key):
                self.problems.append(f"thiếu {key}")
        for key, allowed in ALLOWED.items():
            v = self.meta.get(key) or []
            for x in v if isinstance(v, list) else [v]:
                if x not in allowed:
                    self.problems.append(f"{key}: '{x}' không có trong {' | '.join(sorted(allowed))}")
        for key in ("opened", "closed"):
            if self.meta.get(key) and not as_date(self.meta[key]):
                self.problems.append(f"{key}: '{self.meta[key]}' không phải YYYY-MM-DD")
        opened, closed = (as_date(self.meta.get(k, "")) for k in ("opened", "closed"))
        if opened and closed and closed < opened:
            self.problems.append("closed trước opened")
        for key, unit in UNITS.items():
            if self.meta.get(key) and as_number(self.meta[key], unit) is None:
                self.problems.append(f"{key}: '{self.meta[key]}' phải là một số, đơn vị {unit}")
        follow = self.meta.get("follow_up", "")
        if re.search(r"\d{4}[-/.]\d{1,2}[-/.]\d{1,2}|\b\d{1,2}/\d{1,2}\b|\b\d{1,2}[-.]\d{1,2}[-.]\d{4}\b", follow) and not as_date(follow[:10]):
            self.problems.append("follow_up: hạn phải đứng đầu, dạng YYYY-MM-DD")
        status = self.meta.get("status")
        if status in ("closed", "watching") and not self.meta.get("closed"):
            self.problems.append(f"status {status} nhưng chưa có ngày closed")
        if status in ("open", "workaround", "watching") and not self.meta.get("follow_up"):
            self.problems.append(f"status {status} nhưng chưa có follow_up")
        for name in MUST_WRITE:
            if not self.section(name):
                self.problems.append(f"chưa có {name}")
        if self.section("Ask first") and not self.bullets("Ask first"):
            self.problems.append("Ask first: mỗi ý phải bắt đầu bằng '- '")

    def section(self, name):
        return self.sections.get(name.lower(), "")

    def number(self, key):
        return as_number(self.meta.get(key, ""), UNITS[key]) or 0

    def bullets(self, section):
        found = (re.match(r"\s*(?:[-*•]|\d+[.)])\s+(.*)", ln) for ln in self.section(section).splitlines())
        return [m.group(1).strip() for m in found if m]

    def wrong_tracks(self):
        """(giờ, nội dung) của các dòng 'Hướng sai (3h): ...'."""
        out = []
        for line in self.bullets("How it was found"):
            m = re.match(r"hướng sai\s*\(([^)]*)\)\s*:?\s*(.*)", unicodedata.normalize("NFC", line), re.I)
            hours = re.search(r"(\d+(?:[.,]\d+)?)\s*h", m.group(1)) if m else None
            if hours:
                out.append((float(hours.group(1).replace(",", ".")), m.group(2)))
        return out

    def searchable(self):
        """Không gồm giá trị như status hay chú thích của mẫu, vì chúng trúng nhầm."""
        m = self.meta
        return "\n".join([self.path.stem, m.get("id", ""), *m["module"], *m["tags"], self.title,
                          *self.sections.values()])


def load(folder=None):
    skip = ("README", "TEMPLATE", "EXAMPLE-")
    return [Note(p) for p in sorted((folder or HERE).rglob("*.md")) if not p.name.startswith(skip)]


def plain(text):
    """Chữ thường, bỏ dấu tiếng Việt."""
    text = unicodedata.normalize("NFD", text.lower().replace("đ", "d").replace("Đ", "d"))
    return "".join(c for c in text if not unicodedata.combining(c))


def matches(word, note):
    if word.isdigit():
        return re.search(rf"(?<![\w-]){word}(?![\w-])", note.searchable()) is not None
    # Từ viết HOA (CAN, SPI) là tên riêng: khớp nguyên từ, giữ dấu, để CAN không trúng "cần"
    if len(word) > 1 and word.isupper():
        return re.search(rf"(?<![^\W\d_]){re.escape(word)}(?![^\W\d_])",
                         unicodedata.normalize("NFC", note.searchable()), re.I) is not None
    return plain(word) in plain(note.searchable())


def find(words):
    words = [w for w in words if w.lower() not in STOP_WORDS] or words
    notes = load()
    bad = sum(bool(n.problems) for n in notes)
    print(f"Tìm trong {len(notes)} ghi chú" + (f", {bad} ghi chú có lỗi, chạy review để xem" if bad else ""))
    hits = [(sum(matches(w, n) for w in words), n) for n in notes]
    best = max((h[0] for h in hits), default=0)
    hits = sorted((h for h in hits if h[0] and h[0] * 2 >= best), key=lambda h: (-h[0], h[1].path.name))
    if not hits:
        print("Không có ghi chú nào khớp. Thử từ khác: tên API, tên module, hoặc triệu chứng bằng ngôn ngữ kia.")
        return
    for count, n in hits[:MAX_HITS]:
        missing = [w for w in words if not matches(w, n)]
        print(f"\n{n.path.name}  [{n.meta.get('status') or '?'}]  khớp {count}/{len(words)}"
              + (f", thiếu: {' '.join(missing)}" if missing else ""))
        print(f"  {n.title}")
        for line in filter(str.strip, n.section("Lesson").splitlines()):
            print(f"  → {line.strip()}")
    if len(hits) > MAX_HITS:
        print(f"\nCòn {len(hits) - MAX_HITS} ghi chú nữa. Thêm từ khóa để thu hẹp.")


def table(title, counter, hours):
    print(f"\n{title}")
    for key, c in counter.most_common():
        print(f"  {key:<16}{c:>3} ticket  {hours[key]:g}h")


def review(month):
    everything = load()
    print(f"# Tổng kết {month or 'tất cả'}")

    print("\n## Cần theo dõi (mọi tháng)")
    pending = [n for n in everything if n.meta.get("status") != "closed" or n.meta.get("follow_up")]
    def due(n):
        return as_date(n.meta.get("follow_up", "")[:10])
    for n in sorted(pending, key=lambda n: due(n) or date.max):
        late = "  QUÁ HẠN" if due(n) and due(n) < date.today() else ""
        print(f"- [{n.meta.get('status') or '?'}] {n.meta.get('id')}: {n.meta.get('follow_up') or '(chưa ghi follow_up)'}{late}")

    # Tháng của ghi chú là tháng đóng; chưa đóng thì là tháng mở
    notes = [n for n in everything if not month or (n.meta.get("closed") or n.meta.get("opened", "")).startswith(month)]
    print(f"\n## Thống kê: {len(notes)} ticket, {sum(n.number('hours') for n in notes):g}h làm, "
          f"{sum(n.number('wait_days') for n in notes):g} ngày chờ")
    tracks = sorted(((h, n, what) for n in notes for h, what in n.wrong_tracks()), key=lambda t: -t[0])
    print(f"\nHướng sai có ghi giờ: {sum(t[0] for t in tracks):g}h")
    for h, n, what in tracks:
        print(f"  {h:g}h  {n.meta.get('id')}: {what}")
    groups = (("Loại nguyên nhân chính", "root_cause_type"), ("Module phải sửa", "module"), ("Vai trò", "role"))
    for title, key in groups:
        counter, hours, shown = Counter(), Counter(), {}
        for n in notes:
            v = n.meta.get(key) or "(trống)"
            v = v[0] if isinstance(v, list) else v
            v = shown.setdefault(v.lower(), v)      # port và Port là một
            counter[v] += 1
            hours[v] += n.number("hours")
        table(title, counter, hours)

    print("\n## Ask first: đưa vào mẫu tiếp nhận lỗi")
    for n in notes:
        for q in n.bullets("Ask first"):
            print(f"- ({', '.join(n.meta['module'])}) {q}")

    print("\n## Reuse còn trống (mọi tháng)")
    for n in everything:
        for item in n.bullets("Reuse"):
            m = re.match(r"\[ \]\s*(.*)", item)
            if m and not re.fullmatch(r"[^:]*:\s*", m.group(1)):
                print(f"- {n.meta.get('id')}: {m.group(1)}")

    if bad := [n for n in everything if n.problems]:
        print("\n## Ghi chú cần bổ sung")
        for n in bad:
            print(f"- {n.path.name}: {'; '.join(n.problems)}")


def main(argv):
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8")
    if len(argv) >= 2 and argv[0] == "find":
        find([w for a in argv[1:] for w in a.split()])
    elif argv and argv[0] == "review" and len(argv) <= 2:
        if len(argv) == 2 and not re.fullmatch(r"\d{4}-(0[1-9]|1[0-2])", argv[1]):
            raise SystemExit("Tháng phải có dạng YYYY-MM, ví dụ 2027-02")
        review(argv[1] if len(argv) == 2 else "")
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
