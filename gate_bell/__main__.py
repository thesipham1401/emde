"""Command line: python -m gate_bell --com COM5 | --gia-lap | --liet-ke"""
import argparse
import sys
from pathlib import Path

from .bell import Bell
from .relay import FakeRelay, RelayError, SerialRelay, ports
from .server import make_server

MAX_RING = 10


def ring_time(text):
    value = float(text)
    if not 0 < value <= MAX_RING:
        raise argparse.ArgumentTypeError(f"phải lớn hơn 0 và không quá {MAX_RING} giây")
    return value


def main(argv=None):
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(errors="replace")
    p = argparse.ArgumentParser(prog="python -m gate_bell", description="Bấm chuông cho xe ra từ xa")
    how = p.add_mutually_exclusive_group(required=True)
    how.add_argument("--com", metavar="COM5", help="cổng COM của rơ-le USB")
    how.add_argument("--gia-lap", action="store_true", help="chạy thử khi chưa có rơ-le")
    how.add_argument("--liet-ke", action="store_true", help="xem các cổng COM đang có")
    p.add_argument("--giay", type=ring_time, default=1.5, help="chuông kêu mấy giây (mặc định 1.5)")
    p.add_argument("--nghi", type=float, default=5, help="nghỉ mấy giây giữa hai lần bấm (mặc định 5)")
    p.add_argument("--web", type=int, default=8080, help="cổng của trang web (mặc định 8080)")
    p.add_argument("--nhat-ky", type=Path, default=Path("nhat_ky_chuong.csv"))
    a = p.parse_args(argv)

    if a.liet_ke:
        for device, name in ports():
            print(f"{device}\t{name}")
        return 0

    relay = FakeRelay() if a.gia_lap else SerialRelay(a.com)
    try:
        server = make_server(Bell(relay, a.giay, a.nghi, a.nhat_ky), a.web, a.gia_lap)
    except OSError as e:
        print(f"Không mở được cổng {a.web}, có thể chương trình đang chạy sẵn: {e}", file=sys.stderr)
        return 1
    try:
        relay.off()  # the last run may have been cut off in the middle of a ring
    except RelayError as e:
        print(e, file=sys.stderr)
    print(f"Trang bấm chuông: http://localhost:{a.web}" + ("  (GIẢ LẬP)" if a.gia_lap else ""), flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
