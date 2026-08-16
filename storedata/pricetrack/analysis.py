from __future__ import annotations

import time
from collections.abc import Sequence

from .models import Assessment, PricePoint, Verdict, WindowStats

DAY = 86400

MIN_POINTS = 10
MIN_DAYS = 7.0
ATL_TOLERANCE = 0.005
GOOD_DEAL_PERCENTILE = 0.30
MEDIAN_WINDOW_DAYS = 90


def weighted_intervals(
    points: Sequence[PricePoint],
    now: int,
    window_start: int | None = None,
) -> list[tuple[float, int]]:
    """Biến chuỗi điểm giá thành danh sách (giá, số giây mức giá đó tồn tại).

    Mỗi điểm giữ nguyên giá cho tới điểm kế tiếp; điểm cuối kéo dài tới `now`.
    Các khoảng hết hàng bị loại khỏi kết quả, nhưng vẫn đóng vai trò mốc thời
    gian cho khoảng trước đó, nên phải truyền vào đủ mọi điểm.

    Điểm giá price <= 0 cũng bị loại theo cách y hệt: adapter/db giờ chặn giá
    không hợp lệ ngay lúc ghi, nhưng dữ liệu rác đã lưu từ trước bản vá đó vẫn
    còn trong CSDL và không có bước migrate ở Phase 1. Loại nó khỏi thống kê ở
    đây khiến dữ liệu cũ trở nên vô hại mà không cần sửa CSDL đang chạy.
    """
    if not points:
        return []

    ordered = sorted(points, key=lambda p: p.ts)
    out: list[tuple[float, int]] = []
    for i, point in enumerate(ordered):
        if not point.in_stock or point.price <= 0:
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


def assess(points: Sequence[PricePoint], now: int | None = None) -> Assessment:
    """Phán quyết về mức giá hiện tại của một sản phẩm.

    Thứ tự xét theo spec: CHƯA_ĐỦ_DỮ_LIỆU, SALE_ẢO, ĐÁY_THẬT, GIÁ_TỐT,
    BÌNH_THƯỜNG. SALE_ẢO đứng trước ĐÁY_THẬT là có chủ đích: khi sàn treo
    giảm giá mà giá vẫn từ trung vị trở lên, thứ người dùng cần đọc là cảnh
    báo, không phải một cái nhãn tích cực.
    """
    now = int(time.time()) if now is None else now
    ordered = sorted(points, key=lambda p: p.ts)
    in_stock = [p for p in ordered if p.in_stock]

    days_tracked = (now - ordered[0].ts) / DAY if ordered else 0.0

    if len(in_stock) < MIN_POINTS or days_tracked < MIN_DAYS:
        return Assessment(
            verdict=Verdict.NOT_ENOUGH_DATA,
            price=in_stock[-1].price if in_stock else 0.0,
            list_price=in_stock[-1].list_price if in_stock else None,
            stats_90d=None,
            stats_all=None,
            days_tracked=days_tracked,
            points=len(in_stock),
        )

    current = in_stock[-1]
    stats_90d = window_stats(ordered, current.price, now, MEDIAN_WINDOW_DAYS)
    stats_all = window_stats(ordered, current.price, now, None)

    # stats_90d có thể là None dù đã qua MIN_POINTS/MIN_DAYS: dedupe đảm bảo
    # điểm còn hàng gần nhất là điểm hiện tại, nhưng nếu nó cũ hơn 90 ngày (vd.
    # sản phẩm hết hàng lâu, hoặc chuỗi giá đứng yên) thì không khoảng nào giao
    # với cửa sổ 90 ngày. Không có bằng chứng trong cửa sổ đánh giá thì không
    # có cơ sở ra phán quyết — cùng lý do MIN_POINTS/MIN_DAYS tồn tại.
    if stats_90d is None or stats_all is None:
        return Assessment(
            verdict=Verdict.NOT_ENOUGH_DATA,
            price=current.price,
            list_price=current.list_price,
            stats_90d=stats_90d,
            stats_all=stats_all,
            days_tracked=days_tracked,
            points=len(in_stock),
        )

    verdict = Verdict.NORMAL
    discounted = current.list_price is not None and current.list_price > current.price

    # stats_90d/stats_all không thể là None ở đây: early return phía trên đã
    # loại hết trường hợp đó, nên không cần kiểm tra lại.
    if discounted and current.price >= stats_90d.median:
        verdict = Verdict.FAKE_SALE
    elif current.price <= stats_all.min * (1 + ATL_TOLERANCE):
        verdict = Verdict.ALL_TIME_LOW
    elif stats_90d.percentile <= GOOD_DEAL_PERCENTILE:
        verdict = Verdict.GOOD_DEAL

    return Assessment(
        verdict=verdict,
        price=current.price,
        list_price=current.list_price,
        stats_90d=stats_90d,
        stats_all=stats_all,
        days_tracked=days_tracked,
        points=len(in_stock),
    )
