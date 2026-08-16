from __future__ import annotations

import sqlite3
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


def test_non_quote_return_value_is_captured_not_raised(conn, product, monkeypatch):
    # Adapter lỗi hợp đồng, trả về thứ không phải Quote (vd. dict thô).
    # db.record_quote sẽ ném AttributeError khi truy cập .price; lỗi đó phải
    # bị bắt và ghi vào fetch_failures, không được thoát ra ngoài fetch_product.
    install(monkeypatch, {"price": 1000})
    result = runner.fetch_product(conn, product, session=None, now=1000)
    assert result.ok is False
    failures = conn.execute(
        "SELECT COUNT(*) FROM fetch_failures WHERE product_id = ?", (product["id"],)
    ).fetchone()[0]
    assert failures == 1
    assert db.get_price_points(conn, product["id"]) == []


def test_success_reactivates_and_resets_streak(conn, product, monkeypatch):
    install(monkeypatch, BlockedError("HTTP 403"))
    runner.fetch_product(conn, product, session=None, now=1000)
    install(monkeypatch, QUOTE)
    runner.fetch_product(conn, product, session=None, now=2000)
    row = db.get_product(conn, product["id"])
    assert row["fail_streak"] == 0
    assert row["active"] == 1


def test_fail_itself_raising_does_not_escape_fetch_product(conn, product, monkeypatch):
    # Fix A: db.record_failure ném lỗi (vd. CSDL đang khoá) trong lúc _fail
    # đang xử lý một FetchError khác. fetch_product phải trả FetchResult(ok=False),
    # không được để ngoại lệ thoát ra ngoài và làm sập vòng lặp quét của cmd_fetch.
    install(monkeypatch, BlockedError("HTTP 403"))

    def boom(*args, **kwargs):
        raise sqlite3.OperationalError("database is locked")

    monkeypatch.setattr(db, "record_failure", boom)
    result = runner.fetch_product(conn, product, session=None, now=1000)
    assert result.ok is False
    assert result.error is not None


def test_mid_write_failure_does_not_reset_fail_streak(conn, product, monkeypatch):
    # Fix B: record_quote chạy UPDATE fail_streak = 0 (chưa commit) rồi ném
    # lỗi trước khi tới INSERT. _fail phải rollback cái UPDATE dở dang đó
    # trước khi ghi thất bại, nếu không fail_streak=3 sẽ tụt về 1 thay vì 4.
    conn.execute(
        "UPDATE products SET fail_streak = 3 WHERE id = ?", (product["id"],)
    )
    conn.commit()
    install(monkeypatch, QUOTE)

    def fake_record_quote(conn, product_id, quote, now):
        conn.execute(
            "UPDATE products SET last_checked_at = ?, fail_streak = 0 WHERE id = ?",
            (now, product_id),
        )
        raise sqlite3.OperationalError("database is locked")

    monkeypatch.setattr(db, "record_quote", fake_record_quote)
    result = runner.fetch_product(conn, product, session=None, now=1000)
    assert result.ok is False
    row = db.get_product(conn, product["id"])
    assert row["fail_streak"] == 4
