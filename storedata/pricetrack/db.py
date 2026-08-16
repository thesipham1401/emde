from __future__ import annotations

import json
import math
import sqlite3
import time
from pathlib import Path

from . import config
from .models import PricePoint, ProductRef, Quote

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
    # check_same_thread=False: giai đoạn 2 gọi lớp đồng bộ này từ asyncio.to_thread
    # và từ APScheduler, tức là từ các thread worker khác nhau. Bản thân sqlite3
    # cho phép việc này miễn là các lệnh ghi được caller tự tuần tự hoá.
    conn = sqlite3.connect(str(path), check_same_thread=False)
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
    if not math.isfinite(price) or price <= 0:
        # Cùng lý do với guard ở adapters/tiki.py: adapter là hàng rào đầu
        # tiên, nhưng record_quote là hàng rào cuối cùng trước khi giá chạm
        # CSDL, nên phải chặn cả trường hợp price là Infinity/NaN ở đây nữa —
        # phòng khi có adapter khác (giai đoạn sau) không tự lọc trước.
        raise ValueError(f"Giá không hợp lệ (price = {price}), từ chối ghi vào CSDL")
    in_stock = 1 if quote.in_stock else 0

    conn.execute(
        "UPDATE products SET last_checked_at = ?, fail_streak = 0 WHERE id = ?",
        (ts, product_id),
    )

    list_price = float(quote.list_price) if quote.list_price is not None else None

    last = conn.execute(
        """SELECT price, list_price, in_stock FROM price_points
           WHERE product_id = ? ORDER BY ts DESC, id DESC LIMIT 1""",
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
               SET target_price = COALESCE(excluded.target_price, watches.target_price),
                   target_armed = CASE
                       WHEN excluded.target_price IS NOT NULL
                            AND (watches.target_price IS NULL
                                 OR excluded.target_price != watches.target_price)
                       THEN 1
                       ELSE watches.target_armed
                   END""",
        (product_id, chat_id, target_price, int(time.time())),
    )
    conn.commit()


def list_watches(conn: sqlite3.Connection, product_id: int) -> list[sqlite3.Row]:
    return list(
        conn.execute(
            "SELECT * FROM watches WHERE product_id = ? ORDER BY id", (product_id,)
        ).fetchall()
    )
