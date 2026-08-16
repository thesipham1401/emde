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


def test_record_quote_rejects_non_positive_price(conn, pid):
    with pytest.raises(ValueError):
        db.record_quote(conn, pid, quote("0"), 1000)
    assert db.get_price_points(conn, pid) == []


def test_record_quote_rejects_negative_price(conn, pid):
    with pytest.raises(ValueError):
        db.record_quote(conn, pid, quote("-500"), 1000)
    assert db.get_price_points(conn, pid) == []


def test_record_quote_rejects_non_finite_price(conn, pid):
    # Fix E: mirror guard is_finite() ở adapters/tiki.py ngay tại record_quote,
    # phòng khi adapter khác không tự lọc Infinity/NaN trước khi gọi tới đây.
    with pytest.raises(ValueError):
        db.record_quote(conn, pid, quote("Infinity"), 1000)
    assert db.get_price_points(conn, pid) == []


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


def test_record_quote_dedupe_baseline_is_most_recently_inserted_row(conn, pid):
    # Hai lần ghi giá khác nhau ở CÙNG ts (add rồi fetch trong cùng một giây),
    # sau đó một lần thứ ba lặp lại giá của dòng vừa chèn. Mốc so sánh phải là
    # dòng chèn sau cùng (id lớn nhất), không phải một dòng bất kỳ trong số các
    # dòng cùng ts.
    db.record_quote(conn, pid, quote("2490000"), 1000)
    db.record_quote(conn, pid, quote("2190000"), 1000)
    assert db.record_quote(conn, pid, quote("2190000"), 1000) is False
    assert [p.price for p in db.get_price_points(conn, pid)] == [2490000.0, 2190000.0]


def test_add_watch_is_idempotent_and_updates_target(conn, pid):
    db.add_watch(conn, pid, chat_id=42, target_price=2000000.0)
    db.add_watch(conn, pid, chat_id=42, target_price=1800000.0)
    watches = db.list_watches(conn, pid)
    assert len(watches) == 1
    assert watches[0]["target_price"] == 1800000.0
    assert watches[0]["target_armed"] == 1


def test_add_watch_none_target_preserves_existing_target(conn, pid):
    db.add_watch(conn, pid, chat_id=42, target_price=1800000.0)
    db.add_watch(conn, pid, chat_id=42, target_price=None)
    watches = db.list_watches(conn, pid)
    assert watches[0]["target_price"] == 1800000.0


def test_add_watch_new_target_replaces_and_rearms(conn, pid):
    db.add_watch(conn, pid, chat_id=42, target_price=1800000.0)
    conn.execute("UPDATE watches SET target_armed = 0 WHERE product_id = ? AND chat_id = 42", (pid,))
    conn.commit()
    db.add_watch(conn, pid, chat_id=42, target_price=1500000.0)
    watches = db.list_watches(conn, pid)
    assert watches[0]["target_price"] == 1500000.0
    assert watches[0]["target_armed"] == 1


def test_add_watch_same_target_does_not_rearm(conn, pid):
    db.add_watch(conn, pid, chat_id=42, target_price=1800000.0)
    conn.execute("UPDATE watches SET target_armed = 0 WHERE product_id = ? AND chat_id = 42", (pid,))
    conn.commit()
    db.add_watch(conn, pid, chat_id=42, target_price=1800000.0)
    watches = db.list_watches(conn, pid)
    assert watches[0]["target_price"] == 1800000.0
    assert watches[0]["target_armed"] == 0


def test_deleting_product_cascades_to_points(conn, pid):
    db.record_quote(conn, pid, quote("100"), 1000)
    conn.execute("DELETE FROM products WHERE id = ?", (pid,))
    conn.commit()
    assert conn.execute("SELECT COUNT(*) FROM price_points").fetchone()[0] == 0
