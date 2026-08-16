from __future__ import annotations

from pricetrack import analysis, db
from pricetrack.analysis import DAY
from pricetrack.models import PricePoint, ProductRef, Verdict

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


def test_stale_90d_window_is_not_enough_data():
    # Toàn bộ điểm còn hàng đều cũ hơn 90 ngày, rồi hết hàng: dedupe đảm bảo
    # không còn điểm còn hàng nào mới hơn để kéo khoảng tới `now`, nên cửa sổ
    # 90 ngày không giao với bất kỳ khoảng nào — dù đã vượt xa MIN_POINTS và
    # MIN_DAYS. Trước bản vá, verdict rơi xuống ĐÁY_THẬT và cli.describe sập
    # vì assert stats_90d is not None.
    points = [pp(10 + i, 1000.0 + i) for i in range(11)]
    points.append(pp(21, 1011.0, list_price=1500.0))
    points.append(pp(22, 1011.0, in_stock=False))

    result = analysis.assess(points, now=NOW)
    assert result.verdict is Verdict.NOT_ENOUGH_DATA
    assert result.days_tracked > analysis.MIN_DAYS
    assert result.points >= analysis.MIN_POINTS
    assert result.stats_90d is None

    from pricetrack import cli

    text = cli.describe(result)
    assert isinstance(text, str)
    assert text


def test_existing_zero_price_row_does_not_pin_all_time_low_at_zero():
    # Fix D: guard chống giá <= 0 chỉ chặn được dòng MỚI. Một dòng price=0 đã
    # lưu từ trước (viết thẳng bằng SQL, bỏ qua db.record_quote/guard) vẫn còn
    # trong CSDL vì Phase 1 không có bước migrate. weighted_intervals phải bỏ
    # qua nó khi tính thống kê để stats_all.min không bị ghim ở 0 mãi mãi, và
    # ĐÁY_THẬT vẫn phải phát hiện được đáy thật.
    conn = db.connect(":memory:")
    db.init_schema(conn)
    pid = db.upsert_product(
        conn, ProductRef("tiki", "1", "https://tiki.vn/x-p1.html"), name="x"
    )
    for i in range(11):
        conn.execute(
            "INSERT INTO price_points (product_id, ts, price, in_stock) "
            "VALUES (?, ?, ?, 1)",
            (pid, int((80 + i) * DAY), 1000.0 + i),
        )
    # Dòng rác đã lưu từ trước khi có guard.
    conn.execute(
        "INSERT INTO price_points (product_id, ts, price, in_stock) VALUES (?, ?, 0, 1)",
        (pid, int(95 * DAY),),
    )
    conn.execute(
        "INSERT INTO price_points (product_id, ts, price, in_stock) "
        "VALUES (?, ?, ?, 1)",
        (pid, int(199 * DAY), 500.0),
    )
    conn.commit()

    points = db.get_price_points(conn, pid)
    result = analysis.assess(points, now=NOW)
    conn.close()

    assert result.stats_all.min == 500.0
    assert result.verdict is Verdict.ALL_TIME_LOW


def test_assessment_carries_stats_and_counts():
    points = steady_history(1000.0)
    result = analysis.assess(points, now=NOW)
    assert result.points == 12
    assert result.days_tracked > analysis.MIN_DAYS
    assert result.stats_all is not None
    assert result.stats_90d is not None
