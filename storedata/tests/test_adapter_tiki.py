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
    ref = adapter.parse_ref("https://tiki.vn/ban-phim-co-p275667208.html")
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


def test_parse_quote_zero_price_raises():
    # Tiki trả price: 0 cho hàng "liên hệ", SKU đã gỡ, hoặc lệch spid/variant.
    # Một dòng giá 0 sẽ ghim đáy lịch sử ở 0 mãi mãi và chặn ĐÁY_THẬT vĩnh viễn.
    with pytest.raises(ParseError):
        TikiAdapter.parse_quote({"name": "x", "price": 0})


def test_parse_quote_negative_price_raises():
    with pytest.raises(ParseError):
        TikiAdapter.parse_quote({"name": "x", "price": -100})


def test_parse_quote_infinite_price_raises():
    # Fix E: json.loads chấp nhận literal phi chuẩn Infinity. Decimal('Infinity')
    # <= 0 là False nên lọt qua guard giá không dương và ghim đỉnh/trung vị ở
    # vô cực vĩnh viễn nếu không chặn riêng.
    data = json.loads('{"name": "x", "price": Infinity}')
    with pytest.raises(ParseError):
        TikiAdapter.parse_quote(data)


def test_parse_quote_nan_price_raises():
    # Fix E: json.loads cũng chấp nhận NaN. Decimal('NaN') <= 0 tự nó ném
    # decimal.InvalidOperation (phá hợp đồng ParseError của parse_quote) nếu
    # guard so sánh <= 0 trước khi kiểm tra is_finite().
    data = json.loads('{"name": "x", "price": NaN}')
    with pytest.raises(ParseError):
        TikiAdapter.parse_quote(data)


def test_parse_quote_non_positive_list_price_treated_as_absent():
    quote = TikiAdapter.parse_quote({"name": "x", "price": 1000, "list_price": 0})
    assert quote.list_price is None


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


@pytest.mark.network
def test_live_tiki_api_still_parses(adapter):
    """Chạy thủ công: python -m pytest -m network -v

    Mã sản phẩm 275667208 trong brief đã bị gỡ khỏi Tiki (404 khi kiểm
    tra thủ công ngày 2026-08-16); thay bằng 279075921 (còn tồn tại,
    xác nhận qua API thật khi làm Task 7).
    """
    from pricetrack.fetch.http import HttpSession

    ref = adapter.parse_ref("https://tiki.vn/x-p279075921.html")
    quote = adapter.fetch_http(ref, HttpSession())
    assert quote.price > 0
    assert quote.name
