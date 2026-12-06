from __future__ import annotations

from decimal import Decimal

import pytest

from pricetrack import adapters, cli, db
from pricetrack.adapters.base import BlockedError
from pricetrack.analysis import DAY, MEDIAN_WINDOW_DAYS, assess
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


def test_add_target_zero_is_stored_and_printed(dbfile, capsys):
    # `if args.target:` coi 0 là falsy và bỏ qua nó; ngưỡng báo giá 0 là một
    # giá trị hợp lệ (dù kỳ lạ) do người dùng chủ động đặt, phải giữ nguyên.
    code = cli.main(["--db", dbfile, "add", "https://stub.test/p/1", "--target", "0"])
    assert code == 0
    conn = db.connect(dbfile)
    products = db.list_products(conn)
    assert db.list_watches(conn, products[0]["id"])[0]["target_price"] == 0.0
    conn.close()
    assert "Sẽ báo khi giá xuống dưới" in capsys.readouterr().out


def test_fetch_prints_refreshed_name_not_stale_snapshot(dbfile, capsys):
    # `product['name']` trong vòng lặp fetch là ảnh chụp TRƯỚC khi lấy giá.
    # Đọc lại dòng sau khi fetch thành công phải cho tên mới nhất, không phải
    # tên cũ trong ảnh chụp (hay None với sản phẩm mới thêm nhưng chưa có tên).
    conn = db.connect(dbfile)
    db.init_schema(conn)
    db.upsert_product(
        conn, ProductRef("stub", "1", "https://stub.test/p/1"), name="Tên cũ"
    )
    conn.close()

    code = cli.main(["--db", dbfile, "fetch"])
    assert code == 0
    out = capsys.readouterr().out
    assert "Món hàng" in out
    assert "Tên cũ" not in out


def test_fetch_all_visits_every_active_product(dbfile, capsys):
    cli.main(["--db", dbfile, "add", "https://stub.test/p/1"])
    code = cli.main(["--db", dbfile, "fetch"])
    assert code == 0
    assert "1 sản phẩm" in capsys.readouterr().out


def test_fetch_prints_deactivation_warning_only_on_fifth_failure(dbfile, capsys, monkeypatch):
    # Fix H: cảnh báo NGƯNG THEO DÕI là output người dùng mới duy nhất chưa có
    # test. Adapter luôn lỗi; sau 5 lần fetch liên tiếp, product mới bị vô
    # hiệu hoá (MAX_FAIL_STREAK == 5) nên cảnh báo chỉ được in đúng một lần,
    # ở lần thứ năm.
    class AlwaysBlockedAdapter:
        platform = "stub"

        def match(self, url):
            return "stub.test" in url

        def parse_ref(self, url):
            return ProductRef("stub", "1", url)

        def fetch_http(self, ref, session):
            raise BlockedError("HTTP 403")

    monkeypatch.setattr(adapters, "_ADAPTERS", [AlwaysBlockedAdapter()])

    conn = db.connect(dbfile)
    db.init_schema(conn)
    db.upsert_product(
        conn, ProductRef("stub", "1", "https://stub.test/p/1"), name="Món hàng"
    )
    conn.close()

    warned = []
    for _ in range(5):
        cli.main(["--db", dbfile, "fetch"])
        warned.append("CẢNH BÁO" in capsys.readouterr().out)

    assert warned == [False, False, False, False, True]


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


def test_describe_genuine_sparse_data_cites_minimums():
    # Fix C: trường hợp thiếu dữ liệu thật sự (chưa đủ điểm/ngày) vẫn phải
    # nêu ngưỡng tối thiểu — đây là câu chuyện "cần tối thiểu" đúng nghĩa.
    points = [PricePoint(ts=100 * DAY, price=1000.0, list_price=None, in_stock=True)]
    text = cli.describe(assess(points, now=103 * DAY))
    assert "cần tối thiểu" in text


def test_describe_stale_90d_window_explains_no_recent_evidence():
    # Fix C: sản phẩm đã theo dõi lâu (190 ngày, 12 điểm) nhưng lần còn hàng
    # gần nhất cũ hơn MEDIAN_WINDOW_DAYS ngày. Nói "cần tối thiểu 7 ngày và 10
    # điểm" ở đây tự mâu thuẫn (190 >= 7, 12 >= 10); câu phải nêu lý do thật:
    # không có bằng chứng gần đây trong cửa sổ đánh giá.
    points = [
        PricePoint(ts=int((10 + i) * DAY), price=1000.0 + i, list_price=None, in_stock=True)
        for i in range(11)
    ]
    points.append(
        PricePoint(ts=int(21 * DAY), price=1011.0, list_price=1500.0, in_stock=True)
    )
    points.append(
        PricePoint(ts=int(22 * DAY), price=1011.0, list_price=None, in_stock=False)
    )
    result = assess(points, now=200 * DAY)
    assert result.stats_90d is None  # đảm bảo test đang thực sự vào nhánh cũ

    text = cli.describe(result)
    assert str(MEDIAN_WINDOW_DAYS) in text
    assert "cần tối thiểu" not in text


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


def test_describe_cites_median_window_from_analysis_constant(monkeypatch):
    monkeypatch.setattr(cli, "MEDIAN_WINDOW_DAYS", 42)
    points = [
        PricePoint(ts=int((100 + i * 5) * DAY), price=1000.0 + i, list_price=None, in_stock=True)
        for i in range(12)
    ]
    points.append(
        PricePoint(ts=190 * DAY, price=1100.0, list_price=2000.0, in_stock=True)
    )
    text = cli.describe(assess(points, now=200 * DAY))
    assert "SALE ẢO" in text
    assert "42 ngày" in text
    assert "90 ngày" not in text
