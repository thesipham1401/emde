from __future__ import annotations

from typing import Protocol

from ..models import ProductRef, Quote


class FetchError(Exception):
    """Lỗi chung của quá trình lấy giá."""


class BlockedError(FetchError):
    """Sàn chặn request. Giai đoạn 3 sẽ chuyển sang trình duyệt khi gặp lỗi này."""

    def __init__(self, message: str, status: int | None = None) -> None:
        super().__init__(message)
        self.status = status


class NotFoundError(FetchError):
    """Sản phẩm không còn tồn tại (404/410). Đừng thử lại bằng trình duyệt."""


class ParseError(FetchError):
    """Lấy được nội dung nhưng không đọc ra giá."""


class UnsupportedSite(FetchError):
    """Không adapter nào nhận URL này."""


class Adapter(Protocol):
    """Adapter chỉ biết biến URL và response thành Quote.

    Không chạm CSDL, không tự quyết định lịch trình, không xử lý retry.
    """

    platform: str

    def match(self, url: str) -> bool:
        """URL này có thuộc sàn của adapter không."""
        ...

    def parse_ref(self, url: str) -> ProductRef:
        """Rút định danh sản phẩm từ URL. Ném ParseError nếu URL không hợp lệ."""
        ...

    def fetch_http(self, ref: ProductRef, session) -> Quote:
        """Lấy giá qua HTTP. Ném BlockedError khi bị chặn, ParseError khi hỏng."""
        ...
