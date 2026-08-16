from __future__ import annotations

from dataclasses import dataclass
from decimal import Decimal
from enum import Enum


@dataclass(frozen=True)
class ProductRef:
    """Định danh một sản phẩm trên một sàn cụ thể."""

    platform: str
    external_id: str
    url: str


@dataclass(frozen=True)
class Quote:
    """Một lần đo giá vừa lấy về từ sàn, chưa qua lưu trữ."""

    price: Decimal
    list_price: Decimal | None
    name: str
    in_stock: bool
    image_url: str | None
    raw: dict


@dataclass(frozen=True)
class PricePoint:
    """Một điểm giá đã lưu trong lịch sử."""

    ts: int
    price: float
    list_price: float | None
    in_stock: bool


@dataclass(frozen=True)
class WindowStats:
    """Thống kê có trọng số thời gian trên một cửa sổ thời gian."""

    min: float
    max: float
    median: float
    percentile: float
    days: float
    points: int


class Verdict(str, Enum):
    NOT_ENOUGH_DATA = "CHƯA_ĐỦ_DỮ_LIỆU"
    FAKE_SALE = "SALE_ẢO"
    ALL_TIME_LOW = "ĐÁY_THẬT"
    GOOD_DEAL = "GIÁ_TỐT"
    NORMAL = "BÌNH_THƯỜNG"


@dataclass(frozen=True)
class Assessment:
    """Kết quả phân tích một sản phẩm tại một thời điểm."""

    verdict: Verdict
    price: float
    list_price: float | None
    stats_90d: WindowStats | None
    stats_all: WindowStats | None
    days_tracked: float
    points: int
