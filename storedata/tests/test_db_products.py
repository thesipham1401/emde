from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor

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


def test_connection_usable_from_worker_thread(conn):
    # Giai đoạn 2 gọi lớp CSDL đồng bộ này qua asyncio.to_thread và APScheduler,
    # tức là từ thread khác thread đã tạo connection. check_same_thread=True
    # (mặc định) sẽ ném sqlite3.ProgrammingError ở đây.
    db.upsert_product(conn, REF, name="Bàn phím")
    with ThreadPoolExecutor(max_workers=1) as pool:
        future = pool.submit(lambda: db.list_products(conn, active_only=False))
        rows = future.result()
    assert len(rows) == 1
