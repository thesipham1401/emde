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
