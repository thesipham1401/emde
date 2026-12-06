from __future__ import annotations

import argparse
import random
import sqlite3
import sys
import time

from . import adapters, config, db, runner
from .adapters.base import FetchError
from .analysis import MEDIAN_WINDOW_DAYS, MIN_DAYS, MIN_POINTS, assess
from .fetch.http import HttpSession
from .models import Assessment, Verdict


def _use_utf8_console() -> None:
    """Ép stdout/stderr sang UTF-8.

    Console Windows mặc định dùng cp1252, không mã hoá được tiếng Việt lẫn ký
    tự ₫, nên mọi lệnh in ra sẽ ném UnicodeEncodeError. pytest không dính vì
    capsys vốn đã là UTF-8; đây là lỗi chỉ xuất hiện khi chạy thật.
    """
    for stream in (sys.stdout, sys.stderr):
        reconfigure = getattr(stream, "reconfigure", None)
        if reconfigure is not None:
            reconfigure(encoding="utf-8", errors="replace")


def format_vnd(value: float) -> str:
    return f"{int(round(value)):,}".replace(",", ".") + "₫"


def _sleep_between_products() -> None:
    low, high = config.delay_range()
    time.sleep(random.uniform(low, high))


def describe(assessment: Assessment) -> str:
    """Câu tiếng Việt kèm bằng chứng số, dùng lại được cho bot ở giai đoạn 2."""
    price = format_vnd(assessment.price)

    if assessment.verdict is Verdict.NOT_ENOUGH_DATA:
        if assessment.stats_90d is None and (
            assessment.points >= MIN_POINTS and assessment.days_tracked >= MIN_DAYS
        ):
            # Đã đủ điểm và đủ ngày, nhưng điểm còn hàng gần nhất cũ hơn cửa sổ
            # đánh giá — không có bằng chứng nào trong MEDIAN_WINDOW_DAYS ngày
            # gần đây để so sánh, nên nói rõ đó là lý do, không phải thiếu dữ
            # liệu theo nghĩa "chưa theo dõi đủ lâu".
            return (
                f"Chưa đủ dữ liệu để kết luận. Đã theo dõi "
                f"{assessment.days_tracked:.0f} ngày nhưng lần ghi nhận còn hàng gần "
                f"nhất đã cũ hơn {MEDIAN_WINDOW_DAYS} ngày, không còn bằng chứng gần "
                f"đây để so sánh."
            )
        return (
            f"Chưa đủ dữ liệu để kết luận. Mới theo dõi "
            f"{assessment.days_tracked:.0f} ngày với {assessment.points} điểm giá; "
            f"cần tối thiểu {MIN_DAYS:.0f} ngày và {MIN_POINTS} điểm."
        )

    stats = assessment.stats_90d
    assert stats is not None  # có phán quyết khác NOT_ENOUGH_DATA thì luôn có stats

    if assessment.verdict is Verdict.FAKE_SALE:
        return (
            f"SALE ẢO. Sàn treo giảm giá từ {format_vnd(assessment.list_price or 0)} "
            f"xuống {price}, nhưng trung vị {MEDIAN_WINDOW_DAYS} ngày qua chỉ là "
            f"{format_vnd(stats.median)} — giá 'sale' này không rẻ hơn ngày thường."
        )

    if assessment.verdict is Verdict.ALL_TIME_LOW:
        return (
            f"ĐÁY THẬT. {price} là mức thấp nhất kể từ khi bắt đầu theo dõi "
            f"({assessment.days_tracked:.0f} ngày). Trung vị {MEDIAN_WINDOW_DAYS} ngày: "
            f"{format_vnd(stats.median)}."
        )

    if assessment.verdict is Verdict.GOOD_DEAL:
        return (
            f"GIÁ TỐT. {price} nằm trong nhóm {stats.percentile * 100:.0f}% thời gian "
            f"rẻ nhất của {MEDIAN_WINDOW_DAYS} ngày qua. Trung vị: {format_vnd(stats.median)}."
        )

    return (
        f"BÌNH THƯỜNG. {price} ngang mức thường ngày; trung vị {MEDIAN_WINDOW_DAYS} ngày là "
        f"{format_vnd(stats.median)}, đáy từng ghi nhận {format_vnd(stats.min)}."
    )


def cmd_add(args: argparse.Namespace, conn: sqlite3.Connection) -> int:
    try:
        adapter = adapters.resolve(args.url)
        ref = adapter.parse_ref(args.url)
    except FetchError as exc:
        print(exc)
        return 1

    product_id = db.upsert_product(conn, ref)
    db.add_watch(conn, product_id, chat_id=args.chat_id, target_price=args.target)

    session = HttpSession()
    try:
        result = runner.fetch_product(conn, db.get_product(conn, product_id), session)
    finally:
        session.close()

    if not result.ok:
        print(f"Đã thêm #{product_id} nhưng chưa lấy được giá: {result.error}")
        return 1

    row = db.get_product(conn, product_id)
    print(f"#{product_id} {row['name']} — {format_vnd(float(result.quote.price))}")
    if args.target is not None:
        print(f"Sẽ báo khi giá xuống dưới {format_vnd(args.target)}.")
    return 0


def cmd_fetch(args: argparse.Namespace, conn: sqlite3.Connection) -> int:
    products = (
        [db.get_product(conn, args.id)] if args.id is not None else db.list_products(conn)
    )
    products = [p for p in products if p is not None]
    if not products:
        print("Không có sản phẩm nào để thu thập.")
        return 0

    session = HttpSession()
    ok_count = 0
    try:
        for index, product in enumerate(products):
            if index:
                _sleep_between_products()
            was_active = bool(product["active"])
            result = runner.fetch_product(conn, product, session)
            if result.ok:
                ok_count += 1
                mark = "ghi mới" if result.inserted else "không đổi"
                # Đọc lại dòng sau khi fetch: tên trong `product` là ảnh chụp
                # trước khi thu thập, có thể cũ hoặc còn trống với sản phẩm
                # vừa thêm nhưng chưa từng lấy tên.
                refreshed = db.get_product(conn, product["id"])
                name = refreshed["name"] if refreshed is not None else product["name"]
                print(
                    f"#{product['id']} {name}: "
                    f"{format_vnd(float(result.quote.price))} ({mark})"
                )
            else:
                print(f"#{product['id']} {product['name']}: LỖI {result.error}")
                refreshed = db.get_product(conn, product["id"])
                if was_active and refreshed is not None and not refreshed["active"]:
                    print(
                        f"#{product['id']} {product['name']}: CẢNH BÁO — đã tự động "
                        f"NGƯNG THEO DÕI sau {refreshed['fail_streak']} lần lấy giá "
                        f"thất bại liên tiếp."
                    )
    finally:
        session.close()

    print(f"Xong {ok_count}/{len(products)} sản phẩm.")
    return 0 if ok_count == len(products) else 1


def cmd_list(args: argparse.Namespace, conn: sqlite3.Connection) -> int:
    products = db.list_products(conn)
    if not products:
        print("Chưa theo dõi sản phẩm nào. Dùng: pricetrack add <url>")
        return 0

    for product in products:
        points = db.get_price_points(conn, product["id"])
        result = assess(points)
        price = format_vnd(result.price) if points else "chưa có giá"
        print(f"#{product['id']:>3} {price:>12}  {result.verdict.value:<16} {product['name']}")
    return 0


def cmd_show(args: argparse.Namespace, conn: sqlite3.Connection) -> int:
    product = db.get_product(conn, args.id)
    if product is None:
        print(f"Không có sản phẩm #{args.id}.")
        return 1

    points = db.get_price_points(conn, product["id"])
    print(f"#{product['id']} {product['name']}")
    print(product["url"])
    print()
    for point in points:
        stamp = time.strftime("%Y-%m-%d %H:%M", time.localtime(point.ts))
        stock = "" if point.in_stock else "  (hết hàng)"
        listed = (
            f"  gốc {format_vnd(point.list_price)}"
            if point.list_price is not None
            else ""
        )
        print(f"  {stamp}  {format_vnd(point.price):>12}{listed}{stock}")
    print()
    result = assess(points)
    print(result.verdict.value)
    print(describe(result))
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="pricetrack", description="Theo dõi lịch sử giá sàn thương mại điện tử"
    )
    parser.add_argument("--db", default=None, help="Đường dẫn file CSDL")
    sub = parser.add_subparsers(dest="command", required=True)

    add = sub.add_parser("add", help="Thêm một sản phẩm để theo dõi")
    add.add_argument("url")
    add.add_argument("--target", type=float, default=None, help="Ngưỡng giá muốn báo")
    add.add_argument("--chat-id", type=int, default=0, help="Chat Telegram sẽ nhận báo")
    add.set_defaults(func=cmd_add)

    fetch = sub.add_parser("fetch", help="Thu thập giá ngay")
    fetch.add_argument("--id", type=int, default=None, help="Chỉ thu thập một sản phẩm")
    fetch.set_defaults(func=cmd_fetch)

    listing = sub.add_parser("list", help="Liệt kê sản phẩm đang theo dõi")
    listing.set_defaults(func=cmd_list)

    show = sub.add_parser("show", help="Xem lịch sử giá và phán quyết")
    show.add_argument("id", type=int)
    show.set_defaults(func=cmd_show)

    return parser


def main(argv: list[str] | None = None) -> int:
    _use_utf8_console()
    args = build_parser().parse_args(argv)
    conn = db.connect(args.db or config.db_path())
    db.init_schema(conn)
    try:
        return int(args.func(args, conn))
    finally:
        conn.close()
