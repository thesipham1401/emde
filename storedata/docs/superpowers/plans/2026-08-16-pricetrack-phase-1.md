# Price History Tracker — Kế hoạch triển khai Giai đoạn 1

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Dựng đường ống hoàn chỉnh từ URL Tiki đến phán quyết "nên mua hay không", chạy qua CLI, có bộ test đầy đủ cho phần logic phân tích.

**Architecture:** Bốn lớp tách biệt — `adapters` biến response thành `Quote`, `fetch` lo việc lấy nội dung, `db` lưu trữ theo quy tắc chỉ-ghi-khi-đổi, `analysis` nhận chuỗi giá và trả về phán quyết. `runner` nối chúng lại cho một sản phẩm; `cli` là giao diện tạm cho giai đoạn 1, sẽ được Telegram bot thay ở giai đoạn 2.

**Tech Stack:** Python 3.13, SQLite (thư viện chuẩn), `curl_cffi` (HTTP giả TLS Chrome), `python-dotenv`, `pytest`.

**Spec:** `docs/superpowers/specs/2026-08-16-price-history-tracker-design.md`

## Global Constraints

- Python >= 3.11. Mọi module bắt đầu bằng `from __future__ import annotations`.
- **Lớp fetch là đồng bộ (sync), không dùng async.** Giai đoạn 2 sẽ gọi nó từ bot bằng `asyncio.to_thread`. Không viết `async def` trong giai đoạn này.
- Mọi thư mục làm việc trong lệnh đều là `d:\Embedded\storedata`.
- Tiền tệ mặc định `VND`. Giá lưu dưới dạng `float` trong SQLite, `Decimal` trong `Quote`.
- Mốc thời gian là **unix epoch giây, UTC**, kiểu `int`.
- **Thu thập thất bại thì tuyệt đối không ghi vào `price_points`.**
- **Chỉ chèn `price_points` khi `price`, `list_price` hoặc `in_stock` khác điểm gần nhất.**
- **Mọi thống kê đều có trọng số theo thời gian**, không theo số điểm.
- Hằng số phán quyết, sao nguyên từ spec: `MIN_POINTS = 10`, `MIN_DAYS = 7.0`, `ATL_TOLERANCE = 0.005`, `GOOD_DEAL_PERCENTILE = 0.30`, cửa sổ trung vị `90` ngày.
- Thứ tự phán quyết, sao nguyên từ spec: `CHƯA_ĐỦ_DỮ_LIỆU` → `SALE_ẢO` → `ĐÁY_THẬT` → `GIÁ_TỐT` → `BÌNH_THƯỜNG`.
- Chuỗi hiển thị cho người dùng viết bằng tiếng Việt; tên hàm/biến viết bằng tiếng Anh.

### Làm rõ so với spec

Spec không định nghĩa phán quyết khi sản phẩm **đang hết hàng**. Quyết định cho bản triển khai này: `assess()` lấy **điểm giá còn hàng gần nhất** làm "giá hiện tại". Nếu không có điểm còn hàng nào thì trả `CHƯA_ĐỦ_DỮ_LIỆU`. Lý do: giá hiển thị lúc hết hàng không phản ánh giao dịch thực, đúng tinh thần mục 7.1 của spec.

---

### Task 1: Khung dự án, cấu hình, kiểu dữ liệu

**Files:**
- Create: `pyproject.toml`
- Create: `.gitignore`
- Create: `.env.example`
- Create: `pricetrack/__init__.py`
- Create: `pricetrack/config.py`
- Create: `pricetrack/models.py`
- Test: `tests/test_config.py`

**Interfaces:**
- Consumes: không có (task đầu tiên)
- Produces:
  - `config.db_path() -> pathlib.Path`
  - `config.debug_raw() -> bool`
  - `config.delay_range() -> tuple[int, int]`
  - `models.ProductRef(platform: str, external_id: str, url: str)` — frozen dataclass
  - `models.Quote(price: Decimal, list_price: Decimal | None, name: str, in_stock: bool, image_url: str | None, raw: dict)` — frozen dataclass
  - `models.PricePoint(ts: int, price: float, list_price: float | None, in_stock: bool)` — frozen dataclass
  - `models.WindowStats(min: float, max: float, median: float, percentile: float, days: float, points: int)` — frozen dataclass
  - `models.Verdict` — `str, Enum` với 5 thành viên `NOT_ENOUGH_DATA`, `FAKE_SALE`, `ALL_TIME_LOW`, `GOOD_DEAL`, `NORMAL`
  - `models.Assessment(verdict: Verdict, price: float, list_price: float | None, stats_90d: WindowStats | None, stats_all: WindowStats | None, days_tracked: float, points: int)` — frozen dataclass

- [ ] **Step 1: Tạo `pyproject.toml`**

```toml
[project]
name = "pricetrack"
version = "0.1.0"
description = "Theo dõi lịch sử giá sàn thương mại điện tử"
requires-python = ">=3.11"
dependencies = [
    "curl_cffi>=0.7",
    "python-dotenv>=1.0",
]

[project.optional-dependencies]
dev = ["pytest>=8.0"]

[tool.pytest.ini_options]
testpaths = ["tests"]
markers = [
    "network: test cần Internet thật, không chạy trong bộ mặc định",
]
addopts = "-m 'not network'"
```

- [ ] **Step 2: Tạo `.gitignore`**

```
__pycache__/
*.py[cod]
.env
.pytest_cache/
data/
*.egg-info/
```

- [ ] **Step 3: Tạo `.env.example`**

```
# Sao chép thành .env rồi điền giá trị thật. File .env không được commit.
DB_PATH=data/pricetrack.db
DEBUG_RAW=0
PER_PRODUCT_DELAY_SECONDS=5,20
```

- [ ] **Step 4: Cài phụ thuộc**

Chạy: `python -m pip install -e ".[dev]"`
Kỳ vọng: kết thúc bằng `Successfully installed ... curl-cffi ... pytest ...`

- [ ] **Step 5: Viết test thất bại cho `config`**

Tạo `tests/test_config.py`:

```python
from __future__ import annotations

from pathlib import Path

from pricetrack import config


def test_delay_range_doc_default(monkeypatch):
    monkeypatch.delenv("PER_PRODUCT_DELAY_SECONDS", raising=False)
    assert config.delay_range() == (5, 20)


def test_delay_range_reads_env(monkeypatch):
    monkeypatch.setenv("PER_PRODUCT_DELAY_SECONDS", "2,7")
    assert config.delay_range() == (2, 7)


def test_debug_raw_off_by_default(monkeypatch):
    monkeypatch.delenv("DEBUG_RAW", raising=False)
    assert config.debug_raw() is False


def test_debug_raw_on(monkeypatch):
    monkeypatch.setenv("DEBUG_RAW", "1")
    assert config.debug_raw() is True


def test_db_path_is_absolute(monkeypatch):
    monkeypatch.setenv("DB_PATH", "data/test.db")
    p = config.db_path()
    assert isinstance(p, Path)
    assert p.is_absolute()
    assert p.name == "test.db"
```

- [ ] **Step 6: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_config.py -v`
Kỳ vọng: FAIL với `ModuleNotFoundError: No module named 'pricetrack'` hoặc `ImportError`

- [ ] **Step 7: Tạo `pricetrack/__init__.py`**

```python
"""Theo dõi lịch sử giá sàn thương mại điện tử."""

__version__ = "0.1.0"
```

- [ ] **Step 8: Viết `pricetrack/config.py`**

Đọc biến môi trường tại thời điểm gọi hàm, không tại thời điểm import — nhờ vậy test đổi env được mà không phải nạp lại module.

```python
from __future__ import annotations

import os
from pathlib import Path

from dotenv import load_dotenv

load_dotenv()

ROOT = Path(__file__).resolve().parent.parent


def db_path() -> Path:
    raw = os.getenv("DB_PATH", "data/pricetrack.db")
    p = Path(raw)
    return p if p.is_absolute() else ROOT / p


def debug_raw() -> bool:
    return os.getenv("DEBUG_RAW", "0") == "1"


def delay_range() -> tuple[int, int]:
    raw = os.getenv("PER_PRODUCT_DELAY_SECONDS", "5,20")
    lo, hi = (int(x.strip()) for x in raw.split(","))
    return lo, hi
```

- [ ] **Step 9: Viết `pricetrack/models.py`**

```python
from __future__ import annotations

from dataclasses import dataclass
from decimal import Decimal
from enum import Enum


@dataclass(frozen=True)
class ProductRef:
    """Định danh một sản phẩm trên một sàn cụ thể."""

    platform: str
    external_id: str
    url: str


@dataclass(frozen=True)
class Quote:
    """Một lần đo giá vừa lấy về từ sàn, chưa qua lưu trữ."""

    price: Decimal
    list_price: Decimal | None
    name: str
    in_stock: bool
    image_url: str | None
    raw: dict


@dataclass(frozen=True)
class PricePoint:
    """Một điểm giá đã lưu trong lịch sử."""

    ts: int
    price: float
    list_price: float | None
    in_stock: bool


@dataclass(frozen=True)
class WindowStats:
    """Thống kê có trọng số thời gian trên một cửa sổ thời gian."""

    min: float
    max: float
    median: float
    percentile: float
    days: float
    points: int


class Verdict(str, Enum):
    NOT_ENOUGH_DATA = "CHƯA_ĐỦ_DỮ_LIỆU"
    FAKE_SALE = "SALE_ẢO"
    ALL_TIME_LOW = "ĐÁY_THẬT"
    GOOD_DEAL = "GIÁ_TỐT"
    NORMAL = "BÌNH_THƯỜNG"


@dataclass(frozen=True)
class Assessment:
    """Kết quả phân tích một sản phẩm tại một thời điểm."""

    verdict: Verdict
    price: float
    list_price: float | None
    stats_90d: WindowStats | None
    stats_all: WindowStats | None
    days_tracked: float
    points: int
```

- [ ] **Step 10: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_config.py -v`
Kỳ vọng: PASS, 5 passed

- [ ] **Step 11: Commit**

```bash
git add pyproject.toml .gitignore .env.example pricetrack/__init__.py pricetrack/config.py pricetrack/models.py tests/test_config.py
git commit -m "feat: khung dự án pricetrack, cấu hình và kiểu dữ liệu"
```

---

### Task 2: Lược đồ CSDL và thao tác sản phẩm

**Files:**
- Create: `pricetrack/db.py`
- Test: `tests/test_db_products.py`

**Interfaces:**
- Consumes: `models.ProductRef` (Task 1)
- Produces:
  - `db.connect(path: str | Path) -> sqlite3.Connection`
  - `db.init_schema(conn: sqlite3.Connection) -> None`
  - `db.upsert_product(conn, ref: ProductRef, name: str | None = None, image_url: str | None = None, selector_json: str | None = None, currency: str = "VND") -> int`
  - `db.list_products(conn, active_only: bool = True) -> list[sqlite3.Row]`
  - `db.get_product(conn, product_id: int) -> sqlite3.Row | None`
  - `db.deactivate_product(conn, product_id: int) -> None`

- [ ] **Step 1: Viết test thất bại**

Tạo `tests/test_db_products.py`:

```python
from __future__ import annotations

import pytest

from pricetrack import db
from pricetrack.models import ProductRef


@pytest.fixture()
def conn():
    c = db.connect(":memory:")
    db.init_schema(c)
    yield c
    c.close()


REF = ProductRef("tiki", "275667208", "https://tiki.vn/ban-phim-p275667208.html")


def test_init_schema_creates_all_tables(conn):
    rows = conn.execute(
        "SELECT name FROM sqlite_master WHERE type='table'"
    ).fetchall()
    names = {r["name"] for r in rows}
    assert {"products", "watches", "price_points", "alerts_sent", "fetch_failures"} <= names


def test_foreign_keys_enabled(conn):
    assert conn.execute("PRAGMA foreign_keys").fetchone()[0] == 1


def test_upsert_product_inserts_and_returns_id(conn):
    pid = db.upsert_product(conn, REF, name="Bàn phím")
    assert pid > 0
    row = db.get_product(conn, pid)
    assert row["platform"] == "tiki"
    assert row["external_id"] == "275667208"
    assert row["name"] == "Bàn phím"
    assert row["currency"] == "VND"
    assert row["active"] == 1
    assert row["fail_streak"] == 0


def test_upsert_product_is_idempotent(conn):
    first = db.upsert_product(conn, REF, name="Bàn phím")
    second = db.upsert_product(conn, REF, name="Bàn phím cơ Keychron")
    assert first == second
    assert db.get_product(conn, first)["name"] == "Bàn phím cơ Keychron"


def test_upsert_product_keeps_old_name_when_new_is_none(conn):
    pid = db.upsert_product(conn, REF, name="Bàn phím")
    db.upsert_product(conn, REF, name=None)
    assert db.get_product(conn, pid)["name"] == "Bàn phím"


def test_upsert_product_reactivates(conn):
    pid = db.upsert_product(conn, REF, name="Bàn phím")
    db.deactivate_product(conn, pid)
    assert db.get_product(conn, pid)["active"] == 0
    db.upsert_product(conn, REF)
    assert db.get_product(conn, pid)["active"] == 1


def test_list_products_filters_inactive(conn):
    pid = db.upsert_product(conn, REF, name="Bàn phím")
    other = db.upsert_product(
        conn, ProductRef("tiki", "999", "https://tiki.vn/x-p999.html"), name="Chuột"
    )
    db.deactivate_product(conn, other)
    assert [r["id"] for r in db.list_products(conn)] == [pid]
    assert len(db.list_products(conn, active_only=False)) == 2


def test_get_product_missing_returns_none(conn):
    assert db.get_product(conn, 4242) is None
```

- [ ] **Step 2: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_db_products.py -v`
Kỳ vọng: FAIL với `ModuleNotFoundError: No module named 'pricetrack.db'`

- [ ] **Step 3: Viết `pricetrack/db.py`**

```python
from __future__ import annotations

import sqlite3
import time
from pathlib import Path

from .models import ProductRef

SCHEMA = """
CREATE TABLE IF NOT EXISTS products (
    id              INTEGER PRIMARY KEY,
    platform        TEXT    NOT NULL,
    external_id     TEXT    NOT NULL,
    url             TEXT    NOT NULL,
    name            TEXT,
    image_url       TEXT,
    selector_json   TEXT,
    currency        TEXT    NOT NULL DEFAULT 'VND',
    active          INTEGER NOT NULL DEFAULT 1,
    created_at      INTEGER NOT NULL,
    last_checked_at INTEGER,
    fail_streak     INTEGER NOT NULL DEFAULT 0,
    UNIQUE (platform, external_id)
);

CREATE TABLE IF NOT EXISTS watches (
    id           INTEGER PRIMARY KEY,
    product_id   INTEGER NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    chat_id      INTEGER NOT NULL,
    target_price REAL,
    target_armed INTEGER NOT NULL DEFAULT 1,
    created_at   INTEGER NOT NULL,
    UNIQUE (product_id, chat_id)
);

CREATE TABLE IF NOT EXISTS price_points (
    id         INTEGER PRIMARY KEY,
    product_id INTEGER NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    ts         INTEGER NOT NULL,
    price      REAL    NOT NULL,
    list_price REAL,
    in_stock   INTEGER NOT NULL DEFAULT 1,
    raw_json   TEXT
);
CREATE INDEX IF NOT EXISTS idx_pp_product_ts ON price_points (product_id, ts);

CREATE TABLE IF NOT EXISTS alerts_sent (
    id         INTEGER PRIMARY KEY,
    product_id INTEGER NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    chat_id    INTEGER NOT NULL,
    kind       TEXT    NOT NULL,
    price      REAL,
    ts         INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_alerts_lookup
    ON alerts_sent (product_id, chat_id, kind, ts);

CREATE TABLE IF NOT EXISTS fetch_failures (
    id         INTEGER PRIMARY KEY,
    product_id INTEGER NOT NULL REFERENCES products(id) ON DELETE CASCADE,
    ts         INTEGER NOT NULL,
    stage      TEXT    NOT NULL,
    error      TEXT    NOT NULL
);
"""


def connect(path: str | Path) -> sqlite3.Connection:
    if str(path) != ":memory:":
        Path(path).parent.mkdir(parents=True, exist_ok=True)
    conn = sqlite3.connect(str(path))
    conn.row_factory = sqlite3.Row
    conn.execute("PRAGMA journal_mode=WAL")
    conn.execute("PRAGMA foreign_keys=ON")
    return conn


def init_schema(conn: sqlite3.Connection) -> None:
    conn.executescript(SCHEMA)
    conn.commit()


def upsert_product(
    conn: sqlite3.Connection,
    ref: ProductRef,
    name: str | None = None,
    image_url: str | None = None,
    selector_json: str | None = None,
    currency: str = "VND",
) -> int:
    row = conn.execute(
        "SELECT id FROM products WHERE platform = ? AND external_id = ?",
        (ref.platform, ref.external_id),
    ).fetchone()
    if row is not None:
        conn.execute(
            """UPDATE products
               SET url = ?,
                   name = COALESCE(?, name),
                   image_url = COALESCE(?, image_url),
                   selector_json = COALESCE(?, selector_json),
                   active = 1
               WHERE id = ?""",
            (ref.url, name, image_url, selector_json, row["id"]),
        )
        conn.commit()
        return int(row["id"])

    cur = conn.execute(
        """INSERT INTO products
               (platform, external_id, url, name, image_url,
                selector_json, currency, created_at)
           VALUES (?, ?, ?, ?, ?, ?, ?, ?)""",
        (
            ref.platform,
            ref.external_id,
            ref.url,
            name,
            image_url,
            selector_json,
            currency,
            int(time.time()),
        ),
    )
    conn.commit()
    return int(cur.lastrowid)


def get_product(conn: sqlite3.Connection, product_id: int) -> sqlite3.Row | None:
    return conn.execute(
        "SELECT * FROM products WHERE id = ?", (product_id,)
    ).fetchone()


def list_products(
    conn: sqlite3.Connection, active_only: bool = True
) -> list[sqlite3.Row]:
    sql = "SELECT * FROM products"
    if active_only:
        sql += " WHERE active = 1"
    sql += " ORDER BY id"
    return list(conn.execute(sql).fetchall())


def deactivate_product(conn: sqlite3.Connection, product_id: int) -> None:
    conn.execute("UPDATE products SET active = 0 WHERE id = ?", (product_id,))
    conn.commit()
```

- [ ] **Step 4: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_db_products.py -v`
Kỳ vọng: PASS, 8 passed

- [ ] **Step 5: Commit**

```bash
git add pricetrack/db.py tests/test_db_products.py
git commit -m "feat(db): lược đồ SQLite và thao tác sản phẩm"
```

---

### Task 3: Ghi giá theo quy tắc chỉ-ghi-khi-đổi

**Files:**
- Modify: `pricetrack/db.py` (thêm hàm vào cuối file)
- Test: `tests/test_db_prices.py`

**Interfaces:**
- Consumes: `db.connect`, `db.init_schema`, `db.upsert_product` (Task 2); `models.Quote`, `models.PricePoint` (Task 1); `config.debug_raw` (Task 1)
- Produces:
  - `db.record_quote(conn, product_id: int, quote: Quote, ts: int) -> bool` — trả `True` nếu có chèn dòng mới, `False` nếu trùng điểm trước. Trùng nghĩa là `price`, `list_price` và `in_stock` đều không đổi
  - `db.get_price_points(conn, product_id: int) -> list[PricePoint]` — sắp xếp tăng dần theo `ts`
  - `db.record_failure(conn, product_id: int, ts: int, stage: str, error: str) -> int` — trả `fail_streak` mới
  - `db.add_watch(conn, product_id: int, chat_id: int, target_price: float | None = None) -> None`
  - `db.list_watches(conn, product_id: int) -> list[sqlite3.Row]`

- [ ] **Step 1: Viết test thất bại**

Tạo `tests/test_db_prices.py`:

```python
from __future__ import annotations

from decimal import Decimal

import pytest

from pricetrack import db
from pricetrack.models import ProductRef, Quote


@pytest.fixture()
def conn():
    c = db.connect(":memory:")
    db.init_schema(c)
    yield c
    c.close()


@pytest.fixture()
def pid(conn):
    return db.upsert_product(
        conn,
        ProductRef("tiki", "275667208", "https://tiki.vn/x-p275667208.html"),
        name="Bàn phím",
    )


def quote(price: str, list_price: str | None = None, in_stock: bool = True) -> Quote:
    return Quote(
        price=Decimal(price),
        list_price=Decimal(list_price) if list_price is not None else None,
        name="Bàn phím",
        in_stock=in_stock,
        image_url=None,
        raw={"price": price},
    )


def test_record_quote_inserts_first_point(conn, pid):
    assert db.record_quote(conn, pid, quote("2490000"), 1000) is True
    points = db.get_price_points(conn, pid)
    assert len(points) == 1
    assert points[0].price == 2490000.0
    assert points[0].ts == 1000
    assert points[0].in_stock is True


def test_record_quote_skips_unchanged_price(conn, pid):
    db.record_quote(conn, pid, quote("2490000"), 1000)
    assert db.record_quote(conn, pid, quote("2490000"), 2000) is False
    assert len(db.get_price_points(conn, pid)) == 1


def test_record_quote_inserts_when_price_changes(conn, pid):
    db.record_quote(conn, pid, quote("2490000"), 1000)
    assert db.record_quote(conn, pid, quote("2190000"), 2000) is True
    assert [p.price for p in db.get_price_points(conn, pid)] == [2490000.0, 2190000.0]


def test_record_quote_inserts_when_stock_changes(conn, pid):
    db.record_quote(conn, pid, quote("2490000"), 1000)
    assert db.record_quote(conn, pid, quote("2490000", in_stock=False), 2000) is True
    points = db.get_price_points(conn, pid)
    assert len(points) == 2
    assert points[1].in_stock is False


def test_record_quote_stores_list_price(conn, pid):
    db.record_quote(conn, pid, quote("2490000", "3190000"), 1000)
    assert db.get_price_points(conn, pid)[0].list_price == 3190000.0


def test_record_quote_inserts_when_sale_banner_appears(conn, pid):
    # Kịch bản sale ảo trắng trợn: giá bán y nguyên, chỉ dựng thêm giá gạch ngang.
    db.record_quote(conn, pid, quote("2490000"), 1000)
    assert db.record_quote(conn, pid, quote("2490000", "3190000"), 2000) is True
    points = db.get_price_points(conn, pid)
    assert len(points) == 2
    assert points[1].list_price == 3190000.0


def test_record_quote_inserts_when_sale_banner_disappears(conn, pid):
    db.record_quote(conn, pid, quote("2490000", "3190000"), 1000)
    assert db.record_quote(conn, pid, quote("2490000"), 2000) is True
    assert db.get_price_points(conn, pid)[1].list_price is None


def test_record_quote_inserts_when_list_price_changes(conn, pid):
    db.record_quote(conn, pid, quote("2490000", "3190000"), 1000)
    assert db.record_quote(conn, pid, quote("2490000", "4000000"), 2000) is True
    assert [p.list_price for p in db.get_price_points(conn, pid)] == [
        3190000.0,
        4000000.0,
    ]


def test_record_quote_skips_when_list_price_also_unchanged(conn, pid):
    db.record_quote(conn, pid, quote("2490000", "3190000"), 1000)
    assert db.record_quote(conn, pid, quote("2490000", "3190000"), 2000) is False
    assert len(db.get_price_points(conn, pid)) == 1


def test_record_quote_updates_last_checked_even_when_deduped(conn, pid):
    db.record_quote(conn, pid, quote("2490000"), 1000)
    db.record_quote(conn, pid, quote("2490000"), 5000)
    assert db.get_product(conn, pid)["last_checked_at"] == 5000


def test_record_quote_resets_fail_streak(conn, pid):
    db.record_failure(conn, pid, 500, "http", "HTTP 403")
    assert db.get_product(conn, pid)["fail_streak"] == 1
    db.record_quote(conn, pid, quote("2490000"), 1000)
    assert db.get_product(conn, pid)["fail_streak"] == 0


def test_record_quote_omits_raw_when_debug_off(conn, pid, monkeypatch):
    monkeypatch.setenv("DEBUG_RAW", "0")
    db.record_quote(conn, pid, quote("2490000"), 1000)
    assert conn.execute("SELECT raw_json FROM price_points").fetchone()[0] is None


def test_record_quote_stores_raw_when_debug_on(conn, pid, monkeypatch):
    monkeypatch.setenv("DEBUG_RAW", "1")
    db.record_quote(conn, pid, quote("2490000"), 1000)
    assert conn.execute("SELECT raw_json FROM price_points").fetchone()[0] is not None


def test_record_failure_increments_streak(conn, pid):
    assert db.record_failure(conn, pid, 100, "http", "HTTP 403") == 1
    assert db.record_failure(conn, pid, 200, "browser", "timeout") == 2
    rows = conn.execute("SELECT stage, error FROM fetch_failures ORDER BY ts").fetchall()
    assert [r["stage"] for r in rows] == ["http", "browser"]


def test_record_failure_writes_no_price_point(conn, pid):
    db.record_failure(conn, pid, 100, "http", "HTTP 403")
    assert db.get_price_points(conn, pid) == []


def test_get_price_points_sorted_by_ts(conn, pid):
    db.record_quote(conn, pid, quote("100"), 3000)
    db.record_quote(conn, pid, quote("200"), 1000)
    assert [p.ts for p in db.get_price_points(conn, pid)] == [1000, 3000]


def test_add_watch_is_idempotent_and_updates_target(conn, pid):
    db.add_watch(conn, pid, chat_id=42, target_price=2000000.0)
    db.add_watch(conn, pid, chat_id=42, target_price=1800000.0)
    watches = db.list_watches(conn, pid)
    assert len(watches) == 1
    assert watches[0]["target_price"] == 1800000.0
    assert watches[0]["target_armed"] == 1


def test_deleting_product_cascades_to_points(conn, pid):
    db.record_quote(conn, pid, quote("100"), 1000)
    conn.execute("DELETE FROM products WHERE id = ?", (pid,))
    conn.commit()
    assert conn.execute("SELECT COUNT(*) FROM price_points").fetchone()[0] == 0
```

- [ ] **Step 2: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_db_prices.py -v`
Kỳ vọng: FAIL với `AttributeError: module 'pricetrack.db' has no attribute 'record_quote'`

- [ ] **Step 3: Thêm import vào đầu `pricetrack/db.py`**

Sửa dòng import hiện có thành:

```python
from __future__ import annotations

import json
import sqlite3
import time
from pathlib import Path

from . import config
from .models import PricePoint, ProductRef, Quote
```

- [ ] **Step 4: Thêm các hàm vào cuối `pricetrack/db.py`**

Ngưỡng `0.005` khi so sánh giá là để tránh sai số dấu phẩy động của `float`; giá VND luôn là số nguyên nên nửa xu là ngưỡng an toàn.

```python
def record_quote(
    conn: sqlite3.Connection, product_id: int, quote: Quote, ts: int
) -> bool:
    """Ghi một lần đo giá. Chỉ chèn dòng mới khi giá, giá gạch ngang hoặc
    tình trạng hàng đổi.

    list_price nằm trong điều kiện vì dạng khuyến mãi giả trắng trợn nhất là
    giữ nguyên giá bán và chỉ dựng thêm một mức giá gạch ngang cao hơn. Bỏ nó
    ra thì lần đo đó bị coi là trùng và tool mù trước đúng kịch bản nó sinh ra
    để bắt.

    Trả True nếu có chèn dòng mới vào price_points.
    """
    price = float(quote.price)
    in_stock = 1 if quote.in_stock else 0

    conn.execute(
        "UPDATE products SET last_checked_at = ?, fail_streak = 0 WHERE id = ?",
        (ts, product_id),
    )

    list_price = float(quote.list_price) if quote.list_price is not None else None

    last = conn.execute(
        """SELECT price, list_price, in_stock FROM price_points
           WHERE product_id = ? ORDER BY ts DESC LIMIT 1""",
        (product_id,),
    ).fetchone()

    unchanged = (
        last is not None
        and abs(last["price"] - price) < 0.005
        and last["in_stock"] == in_stock
        and _same_price(last["list_price"], list_price)
    )
    if unchanged:
        conn.commit()
        return False

    conn.execute(
        """INSERT INTO price_points
               (product_id, ts, price, list_price, in_stock, raw_json)
           VALUES (?, ?, ?, ?, ?, ?)""",
        (
            product_id,
            ts,
            price,
            list_price,
            in_stock,
            json.dumps(quote.raw, ensure_ascii=False) if config.debug_raw() else None,
        ),
    )
    conn.commit()
    return True


def _same_price(old: float | None, new: float | None) -> bool:
    """So sánh hai giá có thể vắng mặt. Vắng mặt và có giá là hai trạng thái khác nhau."""
    if old is None or new is None:
        return old is None and new is None
    return abs(old - new) < 0.005


def get_price_points(conn: sqlite3.Connection, product_id: int) -> list[PricePoint]:
    rows = conn.execute(
        """SELECT ts, price, list_price, in_stock FROM price_points
           WHERE product_id = ? ORDER BY ts""",
        (product_id,),
    ).fetchall()
    return [
        PricePoint(
            ts=int(r["ts"]),
            price=float(r["price"]),
            list_price=float(r["list_price"]) if r["list_price"] is not None else None,
            in_stock=bool(r["in_stock"]),
        )
        for r in rows
    ]


def record_failure(
    conn: sqlite3.Connection, product_id: int, ts: int, stage: str, error: str
) -> int:
    """Ghi một lần thu thập thất bại. Không bao giờ chạm vào price_points."""
    conn.execute(
        """INSERT INTO fetch_failures (product_id, ts, stage, error)
           VALUES (?, ?, ?, ?)""",
        (product_id, ts, stage, error[:500]),
    )
    conn.execute(
        """UPDATE products
           SET fail_streak = fail_streak + 1, last_checked_at = ?
           WHERE id = ?""",
        (ts, product_id),
    )
    conn.commit()
    row = conn.execute(
        "SELECT fail_streak FROM products WHERE id = ?", (product_id,)
    ).fetchone()
    return int(row["fail_streak"])


def add_watch(
    conn: sqlite3.Connection,
    product_id: int,
    chat_id: int,
    target_price: float | None = None,
) -> None:
    conn.execute(
        """INSERT INTO watches (product_id, chat_id, target_price, created_at)
           VALUES (?, ?, ?, ?)
           ON CONFLICT (product_id, chat_id) DO UPDATE
               SET target_price = excluded.target_price, target_armed = 1""",
        (product_id, chat_id, target_price, int(time.time())),
    )
    conn.commit()


def list_watches(conn: sqlite3.Connection, product_id: int) -> list[sqlite3.Row]:
    return list(
        conn.execute(
            "SELECT * FROM watches WHERE product_id = ? ORDER BY id", (product_id,)
        ).fetchall()
    )
```

- [ ] **Step 5: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_db_prices.py -v`
Kỳ vọng: PASS, 18 passed

- [ ] **Step 6: Chạy toàn bộ bộ test**

Chạy: `python -m pytest -v`
Kỳ vọng: PASS, 31 passed

- [ ] **Step 7: Commit**

```bash
git add pricetrack/db.py tests/test_db_prices.py
git commit -m "feat(db): ghi giá theo quy tắc chỉ-ghi-khi-đổi, ghi nhận thất bại và watch"
```

---

### Task 4: Thống kê có trọng số thời gian

**Files:**
- Create: `pricetrack/analysis.py`
- Test: `tests/test_analysis_stats.py`

**Interfaces:**
- Consumes: `models.PricePoint`, `models.WindowStats` (Task 1)
- Produces:
  - `analysis.weighted_intervals(points: Sequence[PricePoint], now: int, window_start: int | None = None) -> list[tuple[float, int]]` — danh sách `(giá, số giây)`, đã loại các khoảng hết hàng
  - `analysis.weighted_median(intervals: Sequence[tuple[float, int]]) -> float | None`
  - `analysis.weighted_percentile_of(intervals: Sequence[tuple[float, int]], price: float) -> float | None` — tỉ lệ thời gian sản phẩm được bán ở mức nhỏ hơn hoặc bằng `price`
  - `analysis.window_stats(points: Sequence[PricePoint], current_price: float, now: int, window_days: int | None = None) -> WindowStats | None`
  - `analysis.DAY = 86400`

Vì sao trọng số thời gian: `price_points` chỉ ghi khi giá đổi, nên một mức giá đứng yên 60 ngày và một đợt flash sale 2 giờ đều là **một dòng**. Tính trung vị theo số dòng sẽ cho đợt sale ngắn sức nặng ngang mức giá thường ngày và làm sai lệch mọi kết luận.

- [ ] **Step 1: Viết test thất bại**

Tạo `tests/test_analysis_stats.py`:

```python
from __future__ import annotations

from pricetrack import analysis
from pricetrack.analysis import DAY
from pricetrack.models import PricePoint

NOW = 100 * DAY


def pp(day: float, price: float, in_stock: bool = True) -> PricePoint:
    return PricePoint(
        ts=int(day * DAY), price=price, list_price=None, in_stock=in_stock
    )


def test_intervals_empty_input():
    assert analysis.weighted_intervals([], NOW) == []


def test_single_point_runs_until_now():
    points = [pp(90, 1000.0)]
    assert analysis.weighted_intervals(points, NOW) == [(1000.0, 10 * DAY)]


def test_intervals_end_at_next_point():
    points = [pp(90, 1000.0), pp(95, 800.0)]
    assert analysis.weighted_intervals(points, NOW) == [
        (1000.0, 5 * DAY),
        (800.0, 5 * DAY),
    ]


def test_intervals_skip_out_of_stock_but_keep_boundaries():
    points = [pp(90, 1000.0, in_stock=False), pp(95, 800.0)]
    assert analysis.weighted_intervals(points, NOW) == [(800.0, 5 * DAY)]


def test_intervals_clipped_to_window_start():
    points = [pp(50, 1000.0), pp(95, 800.0)]
    window_start = NOW - 10 * DAY
    assert analysis.weighted_intervals(points, NOW, window_start) == [
        (1000.0, 5 * DAY),
        (800.0, 5 * DAY),
    ]


def test_intervals_drop_points_entirely_before_window():
    points = [pp(10, 5000.0), pp(95, 800.0)]
    window_start = NOW - 2 * DAY
    assert analysis.weighted_intervals(points, NOW, window_start) == [
        (800.0, 2 * DAY)
    ]


def test_intervals_unsorted_input_is_sorted():
    points = [pp(95, 800.0), pp(90, 1000.0)]
    assert analysis.weighted_intervals(points, NOW) == [
        (1000.0, 5 * DAY),
        (800.0, 5 * DAY),
    ]


def test_weighted_median_none_when_empty():
    assert analysis.weighted_median([]) is None


def test_weighted_median_ignores_point_count_uses_duration():
    # Giá 1000 giữ 60 ngày; ba đợt sale ngắn mỗi đợt 2 giờ.
    # Trung vị theo số điểm sẽ ra 500. Theo thời gian phải ra 1000.
    intervals = [
        (1000.0, 60 * DAY),
        (500.0, 7200),
        (500.0, 7200),
        (500.0, 7200),
    ]
    assert analysis.weighted_median(intervals) == 1000.0


def test_weighted_median_simple_split():
    assert analysis.weighted_median([(100.0, 10), (300.0, 10)]) == 100.0


def test_percentile_none_when_empty():
    assert analysis.weighted_percentile_of([], 100.0) is None


def test_percentile_all_time_low_is_small():
    intervals = [(1000.0, 90 * DAY), (800.0, 1 * DAY)]
    result = analysis.weighted_percentile_of(intervals, 800.0)
    assert abs(result - 1 / 91) < 1e-9


def test_percentile_long_standing_price_is_large():
    intervals = [(1000.0, 90 * DAY), (800.0, 1 * DAY)]
    assert analysis.weighted_percentile_of(intervals, 1000.0) == 1.0


def test_percentile_is_inclusive_of_equal_prices():
    assert analysis.weighted_percentile_of([(100.0, 5), (200.0, 5)], 100.0) == 0.5


def test_window_stats_none_when_no_data():
    assert analysis.window_stats([], 100.0, NOW, 90) is None


def test_window_stats_fields():
    points = [pp(90, 1000.0), pp(95, 800.0)]
    stats = analysis.window_stats(points, 800.0, NOW, 90)
    assert stats.min == 800.0
    assert stats.max == 1000.0
    # Hai mức giá chia đôi thời gian; quy ước lấy mức thấp hơn làm trung vị.
    assert stats.median == 800.0
    assert stats.percentile == 0.5
    assert stats.days == 10.0
    assert stats.points == 2


def test_window_stats_all_time_uses_no_window():
    points = [pp(1, 5000.0), pp(95, 800.0)]
    stats = analysis.window_stats(points, 800.0, NOW, None)
    assert stats.min == 800.0
    assert stats.max == 5000.0
    assert stats.days == 99.0
```

- [ ] **Step 2: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_analysis_stats.py -v`
Kỳ vọng: FAIL với `ModuleNotFoundError: No module named 'pricetrack.analysis'`

- [ ] **Step 3: Viết `pricetrack/analysis.py`**

```python
from __future__ import annotations

from collections.abc import Sequence

from .models import PricePoint, WindowStats

DAY = 86400


def weighted_intervals(
    points: Sequence[PricePoint],
    now: int,
    window_start: int | None = None,
) -> list[tuple[float, int]]:
    """Biến chuỗi điểm giá thành danh sách (giá, số giây mức giá đó tồn tại).

    Mỗi điểm giữ nguyên giá cho tới điểm kế tiếp; điểm cuối kéo dài tới `now`.
    Các khoảng hết hàng bị loại khỏi kết quả, nhưng vẫn đóng vai trò mốc thời
    gian cho khoảng trước đó, nên phải truyền vào đủ mọi điểm.
    """
    if not points:
        return []

    ordered = sorted(points, key=lambda p: p.ts)
    out: list[tuple[float, int]] = []
    for i, point in enumerate(ordered):
        if not point.in_stock:
            continue
        start = point.ts
        end = ordered[i + 1].ts if i + 1 < len(ordered) else now
        if window_start is not None:
            start = max(start, window_start)
        end = min(end, now)
        if end <= start:
            continue
        out.append((point.price, end - start))
    return out


def weighted_median(intervals: Sequence[tuple[float, int]]) -> float | None:
    """Trung vị theo thời lượng: mức giá mà nửa tổng thời gian nằm ở dưới nó."""
    if not intervals:
        return None
    total = sum(weight for _, weight in intervals)
    acc = 0
    ordered = sorted(intervals, key=lambda item: item[0])
    for price, weight in ordered:
        acc += weight
        if acc * 2 >= total:
            return price
    return ordered[-1][0]


def weighted_percentile_of(
    intervals: Sequence[tuple[float, int]], price: float
) -> float | None:
    """Tỉ lệ thời gian sản phẩm được bán ở mức nhỏ hơn hoặc bằng `price`."""
    if not intervals:
        return None
    total = sum(weight for _, weight in intervals)
    if total == 0:
        return None
    below = sum(weight for p, weight in intervals if p <= price)
    return below / total


def window_stats(
    points: Sequence[PricePoint],
    current_price: float,
    now: int,
    window_days: int | None = None,
) -> WindowStats | None:
    """Thống kê trọng số thời gian trên một cửa sổ. None nếu cửa sổ rỗng."""
    window_start = None if window_days is None else now - window_days * DAY
    intervals = weighted_intervals(points, now, window_start)
    if not intervals:
        return None

    prices = [price for price, _ in intervals]
    total = sum(weight for _, weight in intervals)
    median = weighted_median(intervals)
    percentile = weighted_percentile_of(intervals, current_price)
    assert median is not None and percentile is not None  # intervals không rỗng

    return WindowStats(
        min=min(prices),
        max=max(prices),
        median=median,
        percentile=percentile,
        days=total / DAY,
        points=len(intervals),
    )
```

- [ ] **Step 4: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_analysis_stats.py -v`
Kỳ vọng: PASS, 17 passed

- [ ] **Step 5: Commit**

```bash
git add pricetrack/analysis.py tests/test_analysis_stats.py
git commit -m "feat(analysis): thống kê giá có trọng số thời gian"
```

---

### Task 5: Phán quyết

**Files:**
- Modify: `pricetrack/analysis.py` (thêm hằng số và hàm `assess` vào cuối file)
- Test: `tests/test_analysis_verdict.py`

**Interfaces:**
- Consumes: `analysis.window_stats`, `analysis.DAY` (Task 4); `models.Assessment`, `models.Verdict`, `models.PricePoint` (Task 1)
- Produces:
  - `analysis.MIN_POINTS = 10`, `analysis.MIN_DAYS = 7.0`, `analysis.ATL_TOLERANCE = 0.005`, `analysis.GOOD_DEAL_PERCENTILE = 0.30`, `analysis.MEDIAN_WINDOW_DAYS = 90`
  - `analysis.assess(points: Sequence[PricePoint], now: int | None = None) -> Assessment`

- [ ] **Step 1: Viết test thất bại**

Tạo `tests/test_analysis_verdict.py`:

```python
from __future__ import annotations

from pricetrack import analysis
from pricetrack.analysis import DAY
from pricetrack.models import PricePoint, Verdict

NOW = 200 * DAY


def pp(
    day: float,
    price: float,
    list_price: float | None = None,
    in_stock: bool = True,
) -> PricePoint:
    return PricePoint(
        ts=int(day * DAY), price=price, list_price=list_price, in_stock=in_stock
    )


def steady_history(price: float = 1000.0, days: int = 120) -> list[PricePoint]:
    """12 điểm giá bằng nhau về giá trị nhưng lệch nhau chút ít, trải đủ dài.

    Dùng làm nền lịch sử hợp lệ để vượt ngưỡng MIN_POINTS và MIN_DAYS.
    """
    start = 200 - days
    return [pp(start + i * (days / 12), price + i) for i in range(12)]


def test_no_points_is_not_enough_data():
    result = analysis.assess([], now=NOW)
    assert result.verdict is Verdict.NOT_ENOUGH_DATA
    assert result.points == 0


def test_too_few_points_is_not_enough_data():
    points = [pp(100 + i, 1000.0) for i in range(9)]
    assert analysis.assess(points, now=NOW).verdict is Verdict.NOT_ENOUGH_DATA


def test_enough_points_but_too_few_days_is_not_enough_data():
    points = [pp(197 + i * 0.2, 1000.0 + i) for i in range(12)]
    result = analysis.assess(points, now=NOW)
    assert result.verdict is Verdict.NOT_ENOUGH_DATA
    assert result.days_tracked < analysis.MIN_DAYS


def test_all_out_of_stock_is_not_enough_data():
    points = [pp(80 + i * 5, 1000.0 + i, in_stock=False) for i in range(12)]
    assert analysis.assess(points, now=NOW).verdict is Verdict.NOT_ENOUGH_DATA


def test_fake_sale_when_discounted_price_is_above_median():
    # Giá thường ngày 1000. Sàn treo giảm giá từ 2000 xuống 1100.
    points = steady_history(1000.0)
    points.append(pp(199, 1100.0, list_price=2000.0))
    result = analysis.assess(points, now=NOW)
    assert result.verdict is Verdict.FAKE_SALE
    assert result.list_price == 2000.0


def test_real_discount_below_median_is_not_fake_sale():
    points = steady_history(1000.0)
    points.append(pp(199, 700.0, list_price=2000.0))
    assert analysis.assess(points, now=NOW).verdict is not Verdict.FAKE_SALE


def test_fake_sale_outranks_all_time_low():
    # Mức 1000 vừa là đáy lịch sử, vừa chiếm trọn cửa sổ 90 ngày nên cũng là
    # trung vị. Cả hai điều kiện cùng đúng; SALE_ẢO phải thắng.
    points = [pp(80 + i, 2000.0 + i) for i in range(11)]
    points.append(pp(100, 1000.0, list_price=2000.0))
    result = analysis.assess(points, now=NOW)
    assert result.stats_all.min == 1000.0
    assert result.stats_90d.median == 1000.0
    assert result.verdict is Verdict.FAKE_SALE


def test_all_time_low_without_discount_flag():
    points = steady_history(1000.0)
    points.append(pp(199, 500.0))
    assert analysis.assess(points, now=NOW).verdict is Verdict.ALL_TIME_LOW


def test_all_time_low_tolerance_half_percent():
    points = steady_history(1000.0)
    points.append(pp(198, 500.0))
    points.append(pp(199, 502.0))  # cao hơn đáy 0.4%, vẫn tính là đáy
    assert analysis.assess(points, now=NOW).verdict is Verdict.ALL_TIME_LOW


def test_good_deal_when_percentile_low_but_not_bottom():
    # Giá cao 1000 suốt 89 ngày, rồi tụt xuống 900 (không phải đáy 800 cũ).
    points = [pp(80, 800.0), pp(85, 1000.0)]
    points += [pp(85 + i, 1000.0 + i) for i in range(1, 11)]
    points.append(pp(199, 900.0))
    result = analysis.assess(points, now=NOW)
    assert result.verdict is Verdict.GOOD_DEAL
    assert result.stats_90d.percentile <= analysis.GOOD_DEAL_PERCENTILE


def test_normal_when_price_sits_at_usual_level():
    # 1008 nằm ngoài dung sai 0.5% so với đáy 1000, và trên percentile 30%.
    points = steady_history(1000.0)
    points.append(pp(199, 1008.0))
    assert analysis.assess(points, now=NOW).verdict is Verdict.NORMAL


def test_current_price_is_latest_in_stock_point():
    points = steady_history(1000.0)
    points.append(pp(198, 500.0))
    points.append(pp(199, 9999.0, in_stock=False))
    result = analysis.assess(points, now=NOW)
    assert result.price == 500.0
    assert result.verdict is Verdict.ALL_TIME_LOW


def test_assessment_carries_stats_and_counts():
    points = steady_history(1000.0)
    result = analysis.assess(points, now=NOW)
    assert result.points == 12
    assert result.days_tracked > analysis.MIN_DAYS
    assert result.stats_all is not None
    assert result.stats_90d is not None
```

- [ ] **Step 2: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_analysis_verdict.py -v`
Kỳ vọng: FAIL với `AttributeError: module 'pricetrack.analysis' has no attribute 'assess'`

- [ ] **Step 3: Sửa import ở đầu `pricetrack/analysis.py`**

```python
from __future__ import annotations

import time
from collections.abc import Sequence

from .models import Assessment, PricePoint, Verdict, WindowStats
```

- [ ] **Step 4: Thêm hằng số ngay dưới `DAY = 86400`**

```python
MIN_POINTS = 10
MIN_DAYS = 7.0
ATL_TOLERANCE = 0.005
GOOD_DEAL_PERCENTILE = 0.30
MEDIAN_WINDOW_DAYS = 90
```

- [ ] **Step 5: Thêm `assess` vào cuối `pricetrack/analysis.py`**

```python
def assess(points: Sequence[PricePoint], now: int | None = None) -> Assessment:
    """Phán quyết về mức giá hiện tại của một sản phẩm.

    Thứ tự xét theo spec: CHƯA_ĐỦ_DỮ_LIỆU, SALE_ẢO, ĐÁY_THẬT, GIÁ_TỐT,
    BÌNH_THƯỜNG. SALE_ẢO đứng trước ĐÁY_THẬT là có chủ đích: khi sàn treo
    giảm giá mà giá vẫn từ trung vị trở lên, thứ người dùng cần đọc là cảnh
    báo, không phải một cái nhãn tích cực.
    """
    now = int(time.time()) if now is None else now
    ordered = sorted(points, key=lambda p: p.ts)
    in_stock = [p for p in ordered if p.in_stock]

    days_tracked = (now - ordered[0].ts) / DAY if ordered else 0.0

    if len(in_stock) < MIN_POINTS or days_tracked < MIN_DAYS:
        return Assessment(
            verdict=Verdict.NOT_ENOUGH_DATA,
            price=in_stock[-1].price if in_stock else 0.0,
            list_price=in_stock[-1].list_price if in_stock else None,
            stats_90d=None,
            stats_all=None,
            days_tracked=days_tracked,
            points=len(in_stock),
        )

    current = in_stock[-1]
    stats_90d = window_stats(ordered, current.price, now, MEDIAN_WINDOW_DAYS)
    stats_all = window_stats(ordered, current.price, now, None)

    verdict = Verdict.NORMAL
    discounted = current.list_price is not None and current.list_price > current.price

    if discounted and stats_90d is not None and current.price >= stats_90d.median:
        verdict = Verdict.FAKE_SALE
    elif stats_all is not None and current.price <= stats_all.min * (1 + ATL_TOLERANCE):
        verdict = Verdict.ALL_TIME_LOW
    elif stats_90d is not None and stats_90d.percentile <= GOOD_DEAL_PERCENTILE:
        verdict = Verdict.GOOD_DEAL

    return Assessment(
        verdict=verdict,
        price=current.price,
        list_price=current.list_price,
        stats_90d=stats_90d,
        stats_all=stats_all,
        days_tracked=days_tracked,
        points=len(in_stock),
    )
```

- [ ] **Step 6: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_analysis_verdict.py -v`
Kỳ vọng: PASS, 13 passed

- [ ] **Step 7: Chạy toàn bộ bộ test**

Chạy: `python -m pytest -q`
Kỳ vọng: PASS, 61 passed

- [ ] **Step 8: Commit**

```bash
git add pricetrack/analysis.py tests/test_analysis_verdict.py
git commit -m "feat(analysis): phán quyết sale ảo, đáy thật, giá tốt"
```

---

### Task 6: Giao diện adapter và registry

**Files:**
- Create: `pricetrack/adapters/__init__.py`
- Create: `pricetrack/adapters/base.py`
- Test: `tests/test_adapter_registry.py`

**Interfaces:**
- Consumes: `models.ProductRef`, `models.Quote` (Task 1)
- Produces:
  - `adapters.base.FetchError` — lớp cha
  - `adapters.base.BlockedError(FetchError)` — sàn chặn, cần fallback trình duyệt ở giai đoạn 3
  - `adapters.base.ParseError(FetchError)` — response về được nhưng không đọc được giá
  - `adapters.base.UnsupportedSite(FetchError)` — không adapter nào nhận URL
  - `adapters.base.Adapter` — `Protocol` với `platform: str`, `match(url) -> bool`, `parse_ref(url) -> ProductRef`, `fetch_http(ref, session) -> Quote`
  - `adapters.resolve(url: str) -> Adapter`
  - `adapters.by_platform(platform: str) -> Adapter`
  - `adapters.register(adapter: Adapter) -> None`

- [ ] **Step 1: Viết test thất bại**

Tạo `tests/test_adapter_registry.py`:

```python
from __future__ import annotations

from decimal import Decimal

import pytest

from pricetrack import adapters
from pricetrack.adapters.base import UnsupportedSite
from pricetrack.models import ProductRef, Quote


class FakeAdapter:
    platform = "fake"

    def match(self, url: str) -> bool:
        return "fake.test" in url

    def parse_ref(self, url: str) -> ProductRef:
        return ProductRef("fake", "1", url)

    def fetch_http(self, ref, session) -> Quote:
        return Quote(Decimal("1"), None, "x", True, None, {})


@pytest.fixture()
def registry(monkeypatch):
    monkeypatch.setattr(adapters, "_ADAPTERS", [])
    adapters.register(FakeAdapter())
    return adapters


def test_resolve_finds_matching_adapter(registry):
    assert registry.resolve("https://fake.test/p/1").platform == "fake"


def test_resolve_raises_for_unknown_site(registry):
    with pytest.raises(UnsupportedSite):
        registry.resolve("https://khong-ho-tro.example/abc")


def test_by_platform_finds_adapter(registry):
    assert registry.by_platform("fake").platform == "fake"


def test_by_platform_raises_for_unknown(registry):
    with pytest.raises(UnsupportedSite):
        registry.by_platform("khong-co")


def test_error_hierarchy():
    from pricetrack.adapters.base import BlockedError, FetchError, ParseError

    assert issubclass(BlockedError, FetchError)
    assert issubclass(ParseError, FetchError)
    assert issubclass(UnsupportedSite, FetchError)
```

- [ ] **Step 2: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_adapter_registry.py -v`
Kỳ vọng: FAIL với `ModuleNotFoundError: No module named 'pricetrack.adapters'`

- [ ] **Step 3: Viết `pricetrack/adapters/base.py`**

```python
from __future__ import annotations

from typing import Protocol

from ..models import ProductRef, Quote


class FetchError(Exception):
    """Lỗi chung của quá trình lấy giá."""


class BlockedError(FetchError):
    """Sàn chặn request. Giai đoạn 3 sẽ chuyển sang trình duyệt khi gặp lỗi này."""


class ParseError(FetchError):
    """Lấy được nội dung nhưng không đọc ra giá."""


class UnsupportedSite(FetchError):
    """Không adapter nào nhận URL này."""


class Adapter(Protocol):
    """Adapter chỉ biết biến URL và response thành Quote.

    Không chạm CSDL, không tự quyết định lịch trình, không xử lý retry.
    """

    platform: str

    def match(self, url: str) -> bool:
        """URL này có thuộc sàn của adapter không."""
        ...

    def parse_ref(self, url: str) -> ProductRef:
        """Rút định danh sản phẩm từ URL. Ném ParseError nếu URL không hợp lệ."""
        ...

    def fetch_http(self, ref: ProductRef, session) -> Quote:
        """Lấy giá qua HTTP. Ném BlockedError khi bị chặn, ParseError khi hỏng."""
        ...
```

- [ ] **Step 4: Viết `pricetrack/adapters/__init__.py`**

```python
from __future__ import annotations

from .base import Adapter, BlockedError, FetchError, ParseError, UnsupportedSite

_ADAPTERS: list[Adapter] = []

__all__ = [
    "Adapter",
    "BlockedError",
    "FetchError",
    "ParseError",
    "UnsupportedSite",
    "register",
    "resolve",
    "by_platform",
]


def register(adapter: Adapter) -> None:
    _ADAPTERS.append(adapter)


def resolve(url: str) -> Adapter:
    for adapter in _ADAPTERS:
        if adapter.match(url):
            return adapter
    raise UnsupportedSite(f"Chưa hỗ trợ trang này: {url}")


def by_platform(platform: str) -> Adapter:
    for adapter in _ADAPTERS:
        if adapter.platform == platform:
            return adapter
    raise UnsupportedSite(f"Không có adapter cho sàn: {platform}")
```

- [ ] **Step 5: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_adapter_registry.py -v`
Kỳ vọng: PASS, 5 passed

- [ ] **Step 6: Commit**

```bash
git add pricetrack/adapters/__init__.py pricetrack/adapters/base.py tests/test_adapter_registry.py
git commit -m "feat(adapters): giao diện adapter và registry phân giải URL"
```

---

### Task 7: Adapter Tiki

**Files:**
- Create: `pricetrack/adapters/tiki.py`
- Create: `tests/fixtures/tiki_product.json`
- Create: `tests/fixtures/tiki_out_of_stock.json`
- Modify: `pricetrack/adapters/__init__.py` (đăng ký `TikiAdapter`)
- Test: `tests/test_adapter_tiki.py`

**Interfaces:**
- Consumes: `adapters.base.ParseError`, `adapters.register` (Task 6); `models.ProductRef`, `models.Quote` (Task 1)
- Produces:
  - `adapters.tiki.TikiAdapter` với `platform = "tiki"`
  - `adapters.tiki.TikiAdapter.parse_quote(data: dict) -> Quote` — `staticmethod`, tách riêng để test offline
  - `adapters.tiki.API_URL = "https://tiki.vn/api/v2/products/{pid}"`

`external_id` có dạng `"{pid}"` khi URL không có `spid`, và `"{pid}_{spid}"` khi có. Tách bằng `partition("_")`.

- [ ] **Step 1: Tạo fixture `tests/fixtures/tiki_product.json`**

Đây là bản rút gọn của response Tiki, chỉ giữ những trường adapter dùng tới.

```json
{
  "id": 275667208,
  "name": "Bàn phím cơ Keychron K8 Pro",
  "price": 2490000,
  "list_price": 3190000,
  "thumbnail_url": "https://salt.tikicdn.com/cache/280x280/ts/product/kb.jpg",
  "inventory_status": "available",
  "stock_item": {"qty": 12, "max_sale_qty": 5},
  "discount": 700000,
  "discount_rate": 22
}
```

- [ ] **Step 2: Tạo fixture `tests/fixtures/tiki_out_of_stock.json`**

```json
{
  "id": 275667209,
  "name": "Chuột Logitech MX Master 3S",
  "price": 2190000,
  "list_price": 2190000,
  "thumbnail_url": "https://salt.tikicdn.com/cache/280x280/ts/product/mx.jpg",
  "inventory_status": "out_of_stock",
  "stock_item": {"qty": 0, "max_sale_qty": 0}
}
```

- [ ] **Step 3: Viết test thất bại**

Tạo `tests/test_adapter_tiki.py`:

```python
from __future__ import annotations

import json
from decimal import Decimal
from pathlib import Path

import pytest

from pricetrack.adapters.base import ParseError
from pricetrack.adapters.tiki import TikiAdapter

FIXTURES = Path(__file__).parent / "fixtures"


def load(name: str) -> dict:
    return json.loads((FIXTURES / name).read_text(encoding="utf-8"))


@pytest.fixture()
def adapter() -> TikiAdapter:
    return TikiAdapter()


def test_match_accepts_tiki_urls(adapter):
    assert adapter.match("https://tiki.vn/ban-phim-p275667208.html")
    assert adapter.match("https://www.tiki.vn/ban-phim-p275667208.html")


def test_match_rejects_other_sites(adapter):
    assert not adapter.match("https://shopee.vn/product/1/2")
    assert not adapter.match("https://tiki.vn.evil.example/x-p1.html")


def test_parse_ref_extracts_product_id(adapter):
    ref = adapter.parse_ref("https://tiki.vn/dien-thoai-oppo-p279075921.html")
    assert ref.platform == "tiki"
    assert ref.external_id == "275667208"


def test_parse_ref_includes_spid(adapter):
    ref = adapter.parse_ref("https://tiki.vn/x-p275667208.html?spid=87654321")
    assert ref.external_id == "275667208_87654321"


def test_parse_ref_rejects_url_without_id(adapter):
    with pytest.raises(ParseError):
        adapter.parse_ref("https://tiki.vn/khuyen-mai")


def test_parse_quote_reads_price_and_list_price():
    quote = TikiAdapter.parse_quote(load("tiki_product.json"))
    assert quote.price == Decimal("2490000")
    assert quote.list_price == Decimal("3190000")
    assert quote.name == "Bàn phím cơ Keychron K8 Pro"
    assert quote.in_stock is True
    assert quote.image_url.endswith("kb.jpg")


def test_parse_quote_detects_out_of_stock():
    quote = TikiAdapter.parse_quote(load("tiki_out_of_stock.json"))
    assert quote.in_stock is False


def test_parse_quote_drops_list_price_when_not_a_discount():
    # Tiki hay trả list_price bằng đúng price khi không giảm giá.
    quote = TikiAdapter.parse_quote(load("tiki_out_of_stock.json"))
    assert quote.list_price is None


def test_parse_quote_missing_price_raises():
    with pytest.raises(ParseError):
        TikiAdapter.parse_quote({"name": "Không có giá"})


def test_parse_quote_non_numeric_price_raises():
    with pytest.raises(ParseError):
        TikiAdapter.parse_quote({"name": "x", "price": "liên hệ"})


def test_parse_quote_keeps_raw_payload():
    data = load("tiki_product.json")
    assert TikiAdapter.parse_quote(data).raw == data


def test_fetch_http_calls_api_with_spid(adapter):
    calls = []

    class FakeSession:
        def get_json(self, url, params=None):
            calls.append((url, params))
            return load("tiki_product.json")

    ref = adapter.parse_ref("https://tiki.vn/x-p275667208.html?spid=87654321")
    quote = adapter.fetch_http(ref, FakeSession())

    assert quote.price == Decimal("2490000")
    url, params = calls[0]
    assert url == "https://tiki.vn/api/v2/products/275667208"
    assert params == {"platform": "web", "spid": "87654321"}


def test_fetch_http_omits_spid_when_absent(adapter):
    class FakeSession:
        def get_json(self, url, params=None):
            self.params = params
            return load("tiki_product.json")

        params = None

    session = FakeSession()
    ref = adapter.parse_ref("https://tiki.vn/x-p275667208.html")
    adapter.fetch_http(ref, session)
    assert session.params == {"platform": "web"}


def test_registered_in_registry():
    from pricetrack import adapters

    assert adapters.resolve("https://tiki.vn/x-p1.html").platform == "tiki"
```

- [ ] **Step 4: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_adapter_tiki.py -v`
Kỳ vọng: FAIL với `ModuleNotFoundError: No module named 'pricetrack.adapters.tiki'`

- [ ] **Step 5: Viết `pricetrack/adapters/tiki.py`**

```python
from __future__ import annotations

import re
from decimal import Decimal, InvalidOperation
from urllib.parse import parse_qs, urlparse

from ..models import ProductRef, Quote
from .base import ParseError

API_URL = "https://tiki.vn/api/v2/products/{pid}"

_ID_RE = re.compile(r"-p(\d+)\.html")
_HOSTS = {"tiki.vn", "www.tiki.vn"}


class TikiAdapter:
    platform = "tiki"

    def match(self, url: str) -> bool:
        return urlparse(url).netloc.lower() in _HOSTS

    def parse_ref(self, url: str) -> ProductRef:
        parsed = urlparse(url)
        found = _ID_RE.search(parsed.path)
        if found is None:
            raise ParseError(f"Không tìm thấy mã sản phẩm trong URL Tiki: {url}")
        pid = found.group(1)
        spid = parse_qs(parsed.query).get("spid", [None])[0]
        external_id = f"{pid}_{spid}" if spid else pid
        return ProductRef(self.platform, external_id, url)

    def fetch_http(self, ref: ProductRef, session) -> Quote:
        pid, _, spid = ref.external_id.partition("_")
        params = {"platform": "web"}
        if spid:
            params["spid"] = spid
        data = session.get_json(API_URL.format(pid=pid), params=params)
        return self.parse_quote(data)

    @staticmethod
    def parse_quote(data: dict) -> Quote:
        """Đọc Quote từ payload API Tiki. Tách riêng để test offline."""
        try:
            price = Decimal(str(data["price"]))
        except (KeyError, TypeError, InvalidOperation) as exc:
            raise ParseError(f"Không đọc được trường price của Tiki: {exc}") from exc

        list_price: Decimal | None
        try:
            list_price = Decimal(str(data["list_price"]))
        except (KeyError, TypeError, InvalidOperation):
            list_price = None
        if list_price is not None and list_price <= price:
            # Tiki trả list_price bằng price khi không có khuyến mãi.
            list_price = None

        qty = (data.get("stock_item") or {}).get("qty")
        if qty is not None:
            in_stock = int(qty) > 0
        else:
            in_stock = data.get("inventory_status", "available") == "available"

        return Quote(
            price=price,
            list_price=list_price,
            name=str(data.get("name", "")),
            in_stock=in_stock,
            image_url=data.get("thumbnail_url"),
            raw=data,
        )
```

- [ ] **Step 6: Đăng ký adapter trong `pricetrack/adapters/__init__.py`**

Thêm vào cuối file, sau định nghĩa `by_platform` — đặt ở cuối để tránh import vòng, vì `tiki.py` import từ `base.py` chứ không từ `__init__.py`:

```python
from .tiki import TikiAdapter  # noqa: E402  (đặt cuối file để tránh import vòng)

register(TikiAdapter())
```

- [ ] **Step 7: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_adapter_tiki.py -v`
Kỳ vọng: PASS, 14 passed

- [ ] **Step 8: Đối chiếu fixture với API thật**

Fixture ở Step 1 được viết tay theo cấu trúc đã biết của API Tiki. Phải xác minh bằng dữ liệu thật trước khi tin nó.

Chạy:

```bash
python -c "
from curl_cffi import requests
r = requests.get('https://tiki.vn/api/v2/products/275667208', params={'platform':'web'}, impersonate='chrome', timeout=20)
print('HTTP', r.status_code)
d = r.json()
for k in ['id','name','price','list_price','thumbnail_url','inventory_status','stock_item']:
    print(k, '=', repr(d.get(k))[:120])
"
```

Kỳ vọng: `HTTP 200`, và các khóa `name`, `price`, `list_price`, `thumbnail_url`, `stock_item` đều có giá trị (không phải `None`).

Nếu một khóa nào trả `None` hoặc có tên khác, đó là sự thật thắng fixture: cập nhật `tests/fixtures/tiki_product.json` theo response thật (giữ nguyên bộ khóa mà response trả về), sửa `parse_quote` cho khớp, rồi chạy lại Step 7 cho tới khi xanh. Nếu mã sản phẩm `275667208` không còn tồn tại, mở tiki.vn, lấy một URL sản phẩm bất kỳ và thay mã trong lệnh trên.

- [ ] **Step 9: Thêm test liên thông thật**

Thêm vào cuối `tests/test_adapter_tiki.py`:

```python
@pytest.mark.network
def test_live_tiki_api_still_parses(adapter):
    """Chạy thủ công: python -m pytest -m network -v"""
    from pricetrack.fetch.http import HttpSession

    ref = adapter.parse_ref("https://tiki.vn/x-p275667208.html")
    quote = adapter.fetch_http(ref, HttpSession())
    assert quote.price > 0
    assert quote.name
```

Test này bị loại khỏi bộ mặc định bởi `addopts = "-m 'not network'"` trong `pyproject.toml`, và phụ thuộc `HttpSession` sẽ có ở Task 8. Nó chỉ chạy khi gọi tường minh với `-m network`.

- [ ] **Step 10: Chạy bộ test mặc định**

Chạy: `python -m pytest -q`
Kỳ vọng: PASS, 80 passed, 1 deselected

- [ ] **Step 11: Commit**

```bash
git add pricetrack/adapters/tiki.py pricetrack/adapters/__init__.py tests/test_adapter_tiki.py tests/fixtures/
git commit -m "feat(adapters): adapter Tiki với fixture test offline"
```

---

### Task 8: Phiên HTTP và bộ chạy thu thập

**Files:**
- Create: `pricetrack/fetch/__init__.py`
- Create: `pricetrack/fetch/http.py`
- Create: `pricetrack/runner.py`
- Test: `tests/test_http_session.py`
- Test: `tests/test_runner.py`

**Interfaces:**
- Consumes: `adapters.base.BlockedError`, `adapters.by_platform` (Task 6, 7); `db.record_quote`, `db.record_failure` (Task 3); `models.ProductRef` (Task 1)
- Produces:
  - `fetch.http.HttpSession(impersonate: str = "chrome", timeout: int = 20, session=None)` — tham số `session` để tiêm đối tượng giả khi test
  - `HttpSession.get_json(url: str, params: dict | None = None, headers: dict | None = None) -> dict`
  - `HttpSession.close() -> None`
  - `fetch.http.BLOCK_STATUSES = {403, 429, 503}`
  - `runner.fetch_product(conn, product_row, session) -> FetchResult`
  - `runner.FetchResult(ok: bool, inserted: bool, quote: Quote | None, error: str | None)` — frozen dataclass

`runner.fetch_product` là điểm nối duy nhất giữa mạng và CSDL. Giai đoạn 2 sẽ gọi chính hàm này từ scheduler, nên nó không được biết gì về CLI hay Telegram.

- [ ] **Step 1: Viết test thất bại cho `HttpSession`**

Tạo `tests/test_http_session.py`:

```python
from __future__ import annotations

import pytest

from pricetrack.adapters.base import BlockedError
from pricetrack.fetch.http import HttpSession


class FakeResponse:
    def __init__(self, status_code=200, payload=None, text="ok"):
        self.status_code = status_code
        self._payload = payload
        self.text = text

    def json(self):
        if self._payload is None:
            raise ValueError("không phải JSON")
        return self._payload


class FakeCurl:
    def __init__(self, response):
        self.response = response
        self.calls = []

    def get(self, url, params=None, headers=None):
        self.calls.append((url, params, headers))
        return self.response

    def close(self):
        self.closed = True


def test_get_json_returns_payload():
    curl = FakeCurl(FakeResponse(payload={"price": 100}))
    assert HttpSession(session=curl).get_json("https://x.test/api") == {"price": 100}


def test_get_json_passes_params():
    curl = FakeCurl(FakeResponse(payload={}))
    HttpSession(session=curl).get_json("https://x.test/api", params={"spid": "1"})
    assert curl.calls[0][1] == {"spid": "1"}


@pytest.mark.parametrize("status", [403, 429, 503])
def test_blocked_statuses_raise_blocked_error(status):
    curl = FakeCurl(FakeResponse(status_code=status))
    with pytest.raises(BlockedError) as info:
        HttpSession(session=curl).get_json("https://x.test/api")
    assert str(status) in str(info.value)


def test_non_json_body_raises_blocked_error():
    # Trang captcha trả HTTP 200 kèm HTML, không phải JSON.
    curl = FakeCurl(FakeResponse(payload=None, text="<html>captcha</html>"))
    with pytest.raises(BlockedError):
        HttpSession(session=curl).get_json("https://x.test/api")


def test_other_error_status_raises_blocked_error():
    curl = FakeCurl(FakeResponse(status_code=500))
    with pytest.raises(BlockedError):
        HttpSession(session=curl).get_json("https://x.test/api")


def test_close_delegates():
    curl = FakeCurl(FakeResponse(payload={}))
    HttpSession(session=curl).close()
    assert curl.closed is True
```

- [ ] **Step 2: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_http_session.py -v`
Kỳ vọng: FAIL với `ModuleNotFoundError: No module named 'pricetrack.fetch'`

- [ ] **Step 3: Tạo `pricetrack/fetch/__init__.py`**

```python
"""Lớp lấy nội dung từ mạng. Đồng bộ; giai đoạn 2 gọi qua asyncio.to_thread."""
```

- [ ] **Step 4: Viết `pricetrack/fetch/http.py`**

```python
from __future__ import annotations

from ..adapters.base import BlockedError

BLOCK_STATUSES = {403, 429, 503}


class HttpSession:
    """Phiên HTTP giả TLS fingerprint của Chrome.

    Mọi phản hồi bất thường đều quy về BlockedError: ở giai đoạn 3, đó chính
    là tín hiệu để chuyển sang lấy giá bằng trình duyệt.
    """

    def __init__(
        self,
        impersonate: str = "chrome",
        timeout: int = 20,
        session=None,
    ) -> None:
        if session is not None:
            self._session = session
        else:
            from curl_cffi import requests

            self._session = requests.Session(impersonate=impersonate, timeout=timeout)

    def get_json(
        self,
        url: str,
        params: dict | None = None,
        headers: dict | None = None,
    ) -> dict:
        response = self._session.get(url, params=params, headers=headers)
        status = response.status_code
        if status in BLOCK_STATUSES:
            raise BlockedError(f"{url} trả về HTTP {status}")
        if status >= 400:
            raise BlockedError(f"{url} trả về HTTP {status}")
        try:
            return response.json()
        except Exception as exc:
            raise BlockedError(
                f"{url} không trả JSON (nhiều khả năng là trang captcha): {exc}"
            ) from exc

    def close(self) -> None:
        self._session.close()
```

- [ ] **Step 5: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_http_session.py -v`
Kỳ vọng: PASS, 8 passed

- [ ] **Step 6: Viết test thất bại cho `runner`**

Tạo `tests/test_runner.py`:

```python
from __future__ import annotations

from decimal import Decimal

import pytest

from pricetrack import adapters, db, runner
from pricetrack.adapters.base import BlockedError, ParseError
from pricetrack.models import ProductRef, Quote


class StubAdapter:
    platform = "stub"

    def __init__(self, result):
        self.result = result

    def match(self, url):
        return "stub.test" in url

    def parse_ref(self, url):
        return ProductRef("stub", "1", url)

    def fetch_http(self, ref, session):
        if isinstance(self.result, Exception):
            raise self.result
        return self.result


@pytest.fixture()
def conn():
    c = db.connect(":memory:")
    db.init_schema(c)
    yield c
    c.close()


@pytest.fixture()
def product(conn):
    pid = db.upsert_product(
        conn, ProductRef("stub", "1", "https://stub.test/p/1"), name="Món hàng"
    )
    return db.get_product(conn, pid)


def install(monkeypatch, result):
    monkeypatch.setattr(adapters, "_ADAPTERS", [StubAdapter(result)])


QUOTE = Quote(Decimal("1000"), Decimal("2000"), "Món hàng", True, None, {})


def test_success_records_price_point(conn, product, monkeypatch):
    install(monkeypatch, QUOTE)
    result = runner.fetch_product(conn, product, session=None, now=1000)
    assert result.ok is True
    assert result.inserted is True
    points = db.get_price_points(conn, product["id"])
    assert [p.price for p in points] == [1000.0]
    assert points[0].list_price == 2000.0


def test_second_identical_fetch_is_deduped(conn, product, monkeypatch):
    install(monkeypatch, QUOTE)
    runner.fetch_product(conn, product, session=None, now=1000)
    result = runner.fetch_product(conn, product, session=None, now=2000)
    assert result.ok is True
    assert result.inserted is False
    assert len(db.get_price_points(conn, product["id"])) == 1


def test_success_updates_product_name(conn, product, monkeypatch):
    quote = Quote(Decimal("1000"), None, "Tên mới", True, "https://img.test/a.jpg", {})
    install(monkeypatch, quote)
    runner.fetch_product(conn, product, session=None, now=1000)
    row = db.get_product(conn, product["id"])
    assert row["name"] == "Tên mới"
    assert row["image_url"] == "https://img.test/a.jpg"


def test_blocked_error_writes_no_price_point(conn, product, monkeypatch):
    install(monkeypatch, BlockedError("HTTP 403"))
    result = runner.fetch_product(conn, product, session=None, now=1000)
    assert result.ok is False
    assert "403" in result.error
    assert db.get_price_points(conn, product["id"]) == []
    assert db.get_product(conn, product["id"])["fail_streak"] == 1


def test_parse_error_writes_no_price_point(conn, product, monkeypatch):
    install(monkeypatch, ParseError("thiếu price"))
    result = runner.fetch_product(conn, product, session=None, now=1000)
    assert result.ok is False
    assert db.get_price_points(conn, product["id"]) == []


def test_unexpected_exception_is_captured_not_raised(conn, product, monkeypatch):
    install(monkeypatch, RuntimeError("sập"))
    result = runner.fetch_product(conn, product, session=None, now=1000)
    assert result.ok is False
    assert "sập" in result.error


def test_deactivates_after_five_consecutive_failures(conn, product, monkeypatch):
    install(monkeypatch, BlockedError("HTTP 403"))
    for i in range(5):
        runner.fetch_product(conn, product, session=None, now=1000 + i)
    row = db.get_product(conn, product["id"])
    assert row["fail_streak"] == 5
    assert row["active"] == 0


def test_success_reactivates_and_resets_streak(conn, product, monkeypatch):
    install(monkeypatch, BlockedError("HTTP 403"))
    runner.fetch_product(conn, product, session=None, now=1000)
    install(monkeypatch, QUOTE)
    runner.fetch_product(conn, product, session=None, now=2000)
    row = db.get_product(conn, product["id"])
    assert row["fail_streak"] == 0
    assert row["active"] == 1
```

- [ ] **Step 7: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_runner.py -v`
Kỳ vọng: FAIL với `ModuleNotFoundError: No module named 'pricetrack.runner'`

- [ ] **Step 8: Viết `pricetrack/runner.py`**

```python
from __future__ import annotations

import sqlite3
import time
from dataclasses import dataclass

from . import adapters, db
from .adapters.base import FetchError
from .models import ProductRef, Quote

MAX_FAIL_STREAK = 5


@dataclass(frozen=True)
class FetchResult:
    ok: bool
    inserted: bool
    quote: Quote | None
    error: str | None


def fetch_product(
    conn: sqlite3.Connection,
    product: sqlite3.Row,
    session,
    now: int | None = None,
) -> FetchResult:
    """Lấy giá một sản phẩm và ghi kết quả. Không bao giờ ném ngoại lệ ra ngoài.

    Thất bại thì chỉ ghi fetch_failures; price_points không được đụng tới, vì
    một điểm giá rác sẽ phá hỏng toàn bộ thống kê đáy và trung vị về sau.
    """
    now = int(time.time()) if now is None else now
    product_id = int(product["id"])
    ref = ProductRef(product["platform"], product["external_id"], product["url"])

    try:
        adapter = adapters.by_platform(product["platform"])
        quote = adapter.fetch_http(ref, session)
    except FetchError as exc:
        return _fail(conn, product_id, now, str(exc))
    except Exception as exc:  # adapter lỗi ngoài dự kiến vẫn không được làm sập vòng lặp
        return _fail(conn, product_id, now, f"{type(exc).__name__}: {exc}")

    inserted = db.record_quote(conn, product_id, quote, now)
    conn.execute(
        """UPDATE products
           SET name = COALESCE(NULLIF(?, ''), name),
               image_url = COALESCE(?, image_url),
               active = 1
           WHERE id = ?""",
        (quote.name, quote.image_url, product_id),
    )
    conn.commit()
    return FetchResult(ok=True, inserted=inserted, quote=quote, error=None)


def _fail(
    conn: sqlite3.Connection, product_id: int, now: int, error: str
) -> FetchResult:
    streak = db.record_failure(conn, product_id, now, "http", error)
    if streak >= MAX_FAIL_STREAK:
        db.deactivate_product(conn, product_id)
    return FetchResult(ok=False, inserted=False, quote=None, error=error)
```

- [ ] **Step 9: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_runner.py -v`
Kỳ vọng: PASS, 8 passed

- [ ] **Step 10: Commit**

```bash
git add pricetrack/fetch/ pricetrack/runner.py tests/test_http_session.py tests/test_runner.py
git commit -m "feat(fetch): phiên HTTP giả TLS Chrome và bộ chạy thu thập một sản phẩm"
```

---

### Task 9: Giao diện dòng lệnh

**Files:**
- Create: `pricetrack/cli.py`
- Create: `pricetrack/__main__.py`
- Test: `tests/test_cli.py`

**Interfaces:**
- Consumes: `db` (Task 2, 3), `adapters.resolve` (Task 6), `runner.fetch_product` (Task 8), `analysis.assess` (Task 5), `config.db_path`, `config.delay_range` (Task 1)
- Produces:
  - `cli.main(argv: list[str] | None = None) -> int` — mã thoát 0 khi thành công, 1 khi lỗi
  - `cli._use_utf8_console() -> None` — ép stdout/stderr sang UTF-8 trước khi in bất cứ thứ gì
  - `cli.format_vnd(value: float) -> str` — ví dụ `2490000.0` thành `"2.490.000₫"`
  - `cli.describe(assessment: Assessment) -> str` — câu tiếng Việt kèm bằng chứng số
  - Lệnh: `add`, `fetch`, `list`, `show`; tùy chọn chung `--db`

- [ ] **Step 1: Viết test thất bại**

Tạo `tests/test_cli.py`:

```python
from __future__ import annotations

from decimal import Decimal

import pytest

from pricetrack import adapters, cli, db
from pricetrack.analysis import DAY, assess
from pricetrack.models import PricePoint, ProductRef, Quote


class StubAdapter:
    platform = "stub"

    def match(self, url):
        return "stub.test" in url

    def parse_ref(self, url):
        return ProductRef("stub", "1", url)

    def fetch_http(self, ref, session):
        return Quote(Decimal("1000"), Decimal("2000"), "Món hàng", True, None, {})


@pytest.fixture()
def dbfile(tmp_path):
    return str(tmp_path / "test.db")


@pytest.fixture(autouse=True)
def stub_registry(monkeypatch):
    monkeypatch.setattr(adapters, "_ADAPTERS", [StubAdapter()])
    monkeypatch.setattr(cli, "_sleep_between_products", lambda: None)


def test_format_vnd():
    assert cli.format_vnd(2490000.0) == "2.490.000₫"
    assert cli.format_vnd(500.0) == "500₫"


def test_use_utf8_console_survives_streams_without_reconfigure(monkeypatch):
    class PlainStream:
        """Luồng không có reconfigure, ví dụ khi stdout bị thay bằng StringIO."""

    monkeypatch.setattr(cli.sys, "stdout", PlainStream())
    monkeypatch.setattr(cli.sys, "stderr", PlainStream())
    cli._use_utf8_console()  # không được ném


def test_use_utf8_console_sets_utf8(monkeypatch):
    calls = []

    class Recording:
        def reconfigure(self, **kwargs):
            calls.append(kwargs)

    monkeypatch.setattr(cli.sys, "stdout", Recording())
    monkeypatch.setattr(cli.sys, "stderr", Recording())
    cli._use_utf8_console()
    assert calls == [
        {"encoding": "utf-8", "errors": "replace"},
        {"encoding": "utf-8", "errors": "replace"},
    ]


def test_add_creates_product_and_watch(dbfile, capsys):
    code = cli.main(["--db", dbfile, "add", "https://stub.test/p/1", "--target", "900"])
    assert code == 0
    conn = db.connect(dbfile)
    products = db.list_products(conn)
    assert len(products) == 1
    assert db.list_watches(conn, products[0]["id"])[0]["target_price"] == 900.0
    assert "Món hàng" in capsys.readouterr().out
    conn.close()


def test_add_fetches_immediately(dbfile):
    cli.main(["--db", dbfile, "add", "https://stub.test/p/1"])
    conn = db.connect(dbfile)
    pid = db.list_products(conn)[0]["id"]
    assert [p.price for p in db.get_price_points(conn, pid)] == [1000.0]
    conn.close()


def test_add_rejects_unsupported_url(dbfile, capsys):
    code = cli.main(["--db", dbfile, "add", "https://khong-ho-tro.example/x"])
    assert code == 1
    assert "Chưa hỗ trợ" in capsys.readouterr().out


def test_add_is_idempotent(dbfile):
    cli.main(["--db", dbfile, "add", "https://stub.test/p/1"])
    cli.main(["--db", dbfile, "add", "https://stub.test/p/1"])
    conn = db.connect(dbfile)
    assert len(db.list_products(conn)) == 1
    conn.close()


def test_fetch_all_visits_every_active_product(dbfile, capsys):
    cli.main(["--db", dbfile, "add", "https://stub.test/p/1"])
    code = cli.main(["--db", dbfile, "fetch"])
    assert code == 0
    assert "1 sản phẩm" in capsys.readouterr().out


def test_list_shows_products(dbfile, capsys):
    cli.main(["--db", dbfile, "add", "https://stub.test/p/1"])
    capsys.readouterr()
    cli.main(["--db", dbfile, "list"])
    out = capsys.readouterr().out
    assert "Món hàng" in out
    assert "1.000₫" in out


def test_list_empty_is_friendly(dbfile, capsys):
    cli.main(["--db", dbfile, "list"])
    assert "Chưa theo dõi sản phẩm nào" in capsys.readouterr().out


def test_show_missing_product_returns_error(dbfile, capsys):
    code = cli.main(["--db", dbfile, "show", "999"])
    assert code == 1
    assert "Không có sản phẩm" in capsys.readouterr().out


def test_show_prints_verdict(dbfile, capsys):
    cli.main(["--db", dbfile, "add", "https://stub.test/p/1"])
    capsys.readouterr()
    code = cli.main(["--db", dbfile, "show", "1"])
    assert code == 0
    assert "CHƯA_ĐỦ_DỮ_LIỆU" in capsys.readouterr().out


def test_describe_not_enough_data_mentions_days():
    points = [PricePoint(ts=100 * DAY, price=1000.0, list_price=None, in_stock=True)]
    text = cli.describe(assess(points, now=103 * DAY))
    assert "Chưa đủ dữ liệu" in text
    assert "3" in text


def test_describe_fake_sale_cites_median():
    points = [
        PricePoint(ts=int((100 + i * 5) * DAY), price=1000.0 + i, list_price=None, in_stock=True)
        for i in range(12)
    ]
    points.append(
        PricePoint(ts=190 * DAY, price=1100.0, list_price=2000.0, in_stock=True)
    )
    text = cli.describe(assess(points, now=200 * DAY))
    assert "SALE ẢO" in text
    assert "trung vị" in text
```

- [ ] **Step 2: Chạy test để xác nhận nó thất bại**

Chạy: `python -m pytest tests/test_cli.py -v`
Kỳ vọng: FAIL với `ModuleNotFoundError: No module named 'pricetrack.cli'`

- [ ] **Step 3: Viết `pricetrack/cli.py`**

```python
from __future__ import annotations

import argparse
import random
import sqlite3
import sys
import time

from . import adapters, config, db, runner
from .adapters.base import FetchError
from .analysis import MEDIAN_WINDOW_DAYS, MIN_DAYS, MIN_POINTS, assess
from .fetch.http import HttpSession
from .models import Assessment, Verdict


def _use_utf8_console() -> None:
    """Ép stdout/stderr sang UTF-8.

    Console Windows mặc định dùng cp1252, không mã hoá được tiếng Việt lẫn ký
    tự ₫, nên mọi lệnh in ra sẽ ném UnicodeEncodeError. pytest không dính vì
    capsys vốn đã là UTF-8; đây là lỗi chỉ xuất hiện khi chạy thật.
    """
    for stream in (sys.stdout, sys.stderr):
        reconfigure = getattr(stream, "reconfigure", None)
        if reconfigure is not None:
            reconfigure(encoding="utf-8", errors="replace")


def format_vnd(value: float) -> str:
    return f"{int(round(value)):,}".replace(",", ".") + "₫"


def _sleep_between_products() -> None:
    low, high = config.delay_range()
    time.sleep(random.uniform(low, high))


def describe(assessment: Assessment) -> str:
    """Câu tiếng Việt kèm bằng chứng số, dùng lại được cho bot ở giai đoạn 2."""
    price = format_vnd(assessment.price)

    if assessment.verdict is Verdict.NOT_ENOUGH_DATA:
        return (
            f"Chưa đủ dữ liệu để kết luận. Mới theo dõi "
            f"{assessment.days_tracked:.0f} ngày với {assessment.points} điểm giá; "
            f"cần tối thiểu {MIN_DAYS:.0f} ngày và {MIN_POINTS} điểm."
        )

    stats = assessment.stats_90d
    assert stats is not None  # có phán quyết khác NOT_ENOUGH_DATA thì luôn có stats

    if assessment.verdict is Verdict.FAKE_SALE:
        return (
            f"SALE ẢO. Sàn treo giảm giá từ {format_vnd(assessment.list_price or 0)} "
            f"xuống {price}, nhưng trung vị {MEDIAN_WINDOW_DAYS} ngày qua chỉ là "
            f"{format_vnd(stats.median)} — giá 'sale' này không rẻ hơn ngày thường."
        )

    if assessment.verdict is Verdict.ALL_TIME_LOW:
        return (
            f"ĐÁY THẬT. {price} là mức thấp nhất kể từ khi bắt đầu theo dõi "
            f"({assessment.days_tracked:.0f} ngày). Trung vị {MEDIAN_WINDOW_DAYS} ngày: "
            f"{format_vnd(stats.median)}."
        )

    if assessment.verdict is Verdict.GOOD_DEAL:
        return (
            f"GIÁ TỐT. {price} nằm trong nhóm {stats.percentile * 100:.0f}% thời gian "
            f"rẻ nhất của {MEDIAN_WINDOW_DAYS} ngày qua. Trung vị: {format_vnd(stats.median)}."
        )

    return (
        f"BÌNH THƯỜNG. {price} ngang mức thường ngày; trung vị {MEDIAN_WINDOW_DAYS} ngày là "
        f"{format_vnd(stats.median)}, đáy từng ghi nhận {format_vnd(stats.min)}."
    )


def cmd_add(args: argparse.Namespace, conn: sqlite3.Connection) -> int:
    try:
        adapter = adapters.resolve(args.url)
        ref = adapter.parse_ref(args.url)
    except FetchError as exc:
        print(exc)
        return 1

    product_id = db.upsert_product(conn, ref)
    db.add_watch(conn, product_id, chat_id=args.chat_id, target_price=args.target)

    session = HttpSession()
    try:
        result = runner.fetch_product(conn, db.get_product(conn, product_id), session)
    finally:
        session.close()

    if not result.ok:
        print(f"Đã thêm #{product_id} nhưng chưa lấy được giá: {result.error}")
        return 1

    row = db.get_product(conn, product_id)
    print(f"#{product_id} {row['name']} — {format_vnd(float(result.quote.price))}")
    if args.target:
        print(f"Sẽ báo khi giá xuống dưới {format_vnd(args.target)}.")
    return 0


def cmd_fetch(args: argparse.Namespace, conn: sqlite3.Connection) -> int:
    products = (
        [db.get_product(conn, args.id)] if args.id else db.list_products(conn)
    )
    products = [p for p in products if p is not None]
    if not products:
        print("Không có sản phẩm nào để thu thập.")
        return 0

    session = HttpSession()
    ok_count = 0
    try:
        for index, product in enumerate(products):
            if index:
                _sleep_between_products()
            result = runner.fetch_product(conn, product, session)
            if result.ok:
                ok_count += 1
                mark = "ghi mới" if result.inserted else "không đổi"
                print(
                    f"#{product['id']} {product['name']}: "
                    f"{format_vnd(float(result.quote.price))} ({mark})"
                )
            else:
                print(f"#{product['id']} {product['name']}: LỖI {result.error}")
    finally:
        session.close()

    print(f"Xong {ok_count}/{len(products)} sản phẩm.")
    return 0 if ok_count == len(products) else 1


def cmd_list(args: argparse.Namespace, conn: sqlite3.Connection) -> int:
    products = db.list_products(conn)
    if not products:
        print("Chưa theo dõi sản phẩm nào. Dùng: pricetrack add <url>")
        return 0

    for product in products:
        points = db.get_price_points(conn, product["id"])
        result = assess(points)
        price = format_vnd(result.price) if points else "chưa có giá"
        print(f"#{product['id']:>3} {price:>12}  {result.verdict.value:<16} {product['name']}")
    return 0


def cmd_show(args: argparse.Namespace, conn: sqlite3.Connection) -> int:
    product = db.get_product(conn, args.id)
    if product is None:
        print(f"Không có sản phẩm #{args.id}.")
        return 1

    points = db.get_price_points(conn, product["id"])
    print(f"#{product['id']} {product['name']}")
    print(product["url"])
    print()
    for point in points:
        stamp = time.strftime("%Y-%m-%d %H:%M", time.localtime(point.ts))
        stock = "" if point.in_stock else "  (hết hàng)"
        listed = (
            f"  gốc {format_vnd(point.list_price)}"
            if point.list_price is not None
            else ""
        )
        print(f"  {stamp}  {format_vnd(point.price):>12}{listed}{stock}")
    print()
    result = assess(points)
    print(result.verdict.value)
    print(describe(result))
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="pricetrack", description="Theo dõi lịch sử giá sàn thương mại điện tử"
    )
    parser.add_argument("--db", default=None, help="Đường dẫn file CSDL")
    sub = parser.add_subparsers(dest="command", required=True)

    add = sub.add_parser("add", help="Thêm một sản phẩm để theo dõi")
    add.add_argument("url")
    add.add_argument("--target", type=float, default=None, help="Ngưỡng giá muốn báo")
    add.add_argument("--chat-id", type=int, default=0, help="Chat Telegram sẽ nhận báo")
    add.set_defaults(func=cmd_add)

    fetch = sub.add_parser("fetch", help="Thu thập giá ngay")
    fetch.add_argument("--id", type=int, default=None, help="Chỉ thu thập một sản phẩm")
    fetch.set_defaults(func=cmd_fetch)

    listing = sub.add_parser("list", help="Liệt kê sản phẩm đang theo dõi")
    listing.set_defaults(func=cmd_list)

    show = sub.add_parser("show", help="Xem lịch sử giá và phán quyết")
    show.add_argument("id", type=int)
    show.set_defaults(func=cmd_show)

    return parser


def main(argv: list[str] | None = None) -> int:
    _use_utf8_console()
    args = build_parser().parse_args(argv)
    conn = db.connect(args.db or config.db_path())
    db.init_schema(conn)
    try:
        return int(args.func(args, conn))
    finally:
        conn.close()
```

- [ ] **Step 4: Viết `pricetrack/__main__.py`**

```python
from __future__ import annotations

import sys

from .cli import main

if __name__ == "__main__":
    sys.exit(main())
```

- [ ] **Step 5: Chạy test để xác nhận nó qua**

Chạy: `python -m pytest tests/test_cli.py -v`
Kỳ vọng: PASS, 15 passed

- [ ] **Step 6: Chạy toàn bộ bộ test**

Chạy: `python -m pytest -q`
Kỳ vọng: PASS, 111 passed, 1 deselected

- [ ] **Step 7: Kiểm chứng thủ công đầu-cuối với Tiki thật**

Chạy:

```bash
python -m pricetrack --db data/smoke.db add "https://tiki.vn/dien-thoai-oppo-p279075921.html"
python -m pricetrack --db data/smoke.db list
python -m pricetrack --db data/smoke.db show 1
```

Kỳ vọng: lệnh `add` in ra tên sản phẩm thật và một mức giá VND; `list` hiện đúng dòng đó; `show` in một điểm giá kèm phán quyết `CHƯA_ĐỦ_DỮ_LIỆU` và câu giải thích nêu số ngày theo dõi.

Nếu URL không còn tồn tại, thay bằng một URL sản phẩm Tiki bất kỳ. Xóa `data/smoke.db` sau khi kiểm chứng xong.

- [ ] **Step 8: Commit**

```bash
git add pricetrack/cli.py pricetrack/__main__.py tests/test_cli.py
git commit -m "feat(cli): lệnh add, fetch, list, show với phán quyết bằng tiếng Việt"
```

---

## Hoàn thành giai đoạn 1

Sau Task 9, hệ thống đã:

- Nhận một URL Tiki, lấy giá thật, lưu vào SQLite theo quy tắc chỉ-ghi-khi-đổi
- Tính thống kê có trọng số thời gian và đưa ra một trong năm phán quyết
- Chạy được từ dòng lệnh, và có thể gọi định kỳ bằng Windows Task Scheduler
  (`python -m pricetrack fetch`) để bắt đầu tích lũy lịch sử ngay

Giai đoạn 2 sẽ thay CLI bằng Telegram bot, thêm APScheduler, biểu đồ matplotlib và bốn
loại cảnh báo. `runner.fetch_product` và `cli.describe` được thiết kế để dùng lại nguyên
vẹn ở giai đoạn đó.

Chạy `python -m pricetrack fetch` mỗi 6 giờ ngay từ bây giờ là cách rẻ nhất để dữ liệu bắt
đầu tích lũy trong lúc giai đoạn 2 đang được xây.
