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
