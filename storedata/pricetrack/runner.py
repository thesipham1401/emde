from __future__ import annotations

import sqlite3
import time
from dataclasses import dataclass

from . import adapters, db
from .adapters.base import FetchError
from .models import ProductRef, Quote

MAX_FAIL_STREAK = 5


@dataclass(frozen=True)
class FetchResult:
    ok: bool
    inserted: bool
    quote: Quote | None
    error: str | None


def fetch_product(
    conn: sqlite3.Connection,
    product: sqlite3.Row,
    session,
    now: int | None = None,
) -> FetchResult:
    """Lấy giá một sản phẩm và ghi kết quả. Không bao giờ ném ngoại lệ ra ngoài.

    Thất bại thì chỉ ghi fetch_failures; price_points không được đụng tới, vì
    một điểm giá rác sẽ phá hỏng toàn bộ thống kê đáy và trung vị về sau.
    """
    now = int(time.time()) if now is None else now
    product_id = int(product["id"])
    ref = ProductRef(product["platform"], product["external_id"], product["url"])

    try:
        adapter = adapters.by_platform(product["platform"])
        quote = adapter.fetch_http(ref, session)
        inserted = db.record_quote(conn, product_id, quote, now)
        conn.execute(
            """UPDATE products
               SET name = COALESCE(NULLIF(?, ''), name),
                   image_url = COALESCE(?, image_url),
                   active = 1
               WHERE id = ?""",
            (quote.name, quote.image_url, product_id),
        )
        conn.commit()
    except FetchError as exc:
        return _fail(conn, product_id, now, str(exc))
    except Exception as exc:  # adapter/CSDL lỗi ngoài dự kiến vẫn không được làm sập vòng lặp
        return _fail(conn, product_id, now, f"{type(exc).__name__}: {exc}")

    return FetchResult(ok=True, inserted=inserted, quote=quote, error=None)


def _fail(
    conn: sqlite3.Connection, product_id: int, now: int, error: str
) -> FetchResult:
    streak = db.record_failure(conn, product_id, now, "http", error)
    if streak >= MAX_FAIL_STREAK:
        db.deactivate_product(conn, product_id)
    return FetchResult(ok=False, inserted=False, quote=None, error=error)
