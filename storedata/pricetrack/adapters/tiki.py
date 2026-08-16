from __future__ import annotations

import re
from decimal import Decimal, InvalidOperation
from urllib.parse import parse_qs, urlparse

from ..models import ProductRef, Quote
from .base import ParseError

API_URL = "https://tiki.vn/api/v2/products/{pid}"

_ID_RE = re.compile(r"-p(\d+)\.html")
_HOSTS = {"tiki.vn", "www.tiki.vn"}


class TikiAdapter:
    platform = "tiki"

    def match(self, url: str) -> bool:
        return urlparse(url).netloc.lower() in _HOSTS

    def parse_ref(self, url: str) -> ProductRef:
        parsed = urlparse(url)
        found = _ID_RE.search(parsed.path)
        if found is None:
            raise ParseError(f"Không tìm thấy mã sản phẩm trong URL Tiki: {url}")
        pid = found.group(1)
        spid = parse_qs(parsed.query).get("spid", [None])[0]
        external_id = f"{pid}_{spid}" if spid else pid
        return ProductRef(self.platform, external_id, url)

    def fetch_http(self, ref: ProductRef, session) -> Quote:
        pid, _, spid = ref.external_id.partition("_")
        params = {"platform": "web"}
        if spid:
            params["spid"] = spid
        data = session.get_json(API_URL.format(pid=pid), params=params)
        return self.parse_quote(data)

    @staticmethod
    def parse_quote(data: dict) -> Quote:
        """Đọc Quote từ payload API Tiki. Tách riêng để test offline."""
        try:
            price = Decimal(str(data["price"]))
        except (KeyError, TypeError, InvalidOperation) as exc:
            raise ParseError(f"Không đọc được trường price của Tiki: {exc}") from exc

        # is_finite() phải kiểm tra TRƯỚC price <= 0: json.loads chấp nhận các
        # literal phi chuẩn Infinity/-Infinity/NaN. Decimal('NaN') <= 0 tự nó
        # ném decimal.InvalidOperation (không phải ParseError, phá hợp đồng
        # của parse_quote), còn Decimal('Infinity') <= 0 là False nên lọt
        # thẳng qua guard cũ và ghim đỉnh/trung vị ở vô cực vĩnh viễn.
        if not price.is_finite() or price <= 0:
            # Tiki trả price: 0 cho hàng "liên hệ", SKU đã gỡ, hoặc lệch spid/variant.
            # Một dòng giá 0 sẽ ghim đáy lịch sử ở 0 mãi mãi.
            raise ParseError(f"Giá không hợp lệ (price = {price}) từ Tiki")

        list_price: Decimal | None
        try:
            list_price = Decimal(str(data["list_price"]))
        except (KeyError, TypeError, InvalidOperation):
            list_price = None
        if list_price is not None and list_price <= 0:
            list_price = None
        if list_price is not None and list_price <= price:
            # Tiki trả list_price bằng price khi không có khuyến mãi.
            list_price = None

        qty = (data.get("stock_item") or {}).get("qty")
        if qty is not None:
            in_stock = int(qty) > 0
        else:
            in_stock = data.get("inventory_status", "available") == "available"

        return Quote(
            price=price,
            list_price=list_price,
            name=str(data.get("name", "")),
            in_stock=in_stock,
            image_url=data.get("thumbnail_url"),
            raw=data,
        )
