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
