"""Command line: python -m plate_samples video|playback ..."""
import argparse
import getpass
import hashlib
import os
import sys
import webbrowser
from datetime import datetime
from pathlib import Path

from . import extract, labels, sources, tickets

GIVE_UP_AFTER = 3  # failures in a row; recorders lock an account after a few wrong passwords
SHORT_BY = 60  # seconds a playback may lack before it is reported


def scale_region(region, scale):
    return tuple(round(v / scale) for v in region)


def _region(text):
    try:
        x, y, w, h = (int(v) for v in text.split(","))
    except ValueError:
        raise argparse.ArgumentTypeError("vùng phải có dạng x,y,rộng,cao, ví dụ 200,150,1200,700")
    if min(x, y) < 0 or min(w, h) < 1:
        raise argparse.ArgumentTypeError("vùng không hợp lệ")
    return x, y, w, h


def _when(text):
    try:
        return datetime.fromisoformat(text)
    except ValueError:
        raise argparse.ArgumentTypeError('giờ phải có dạng "2026-12-26 08:00"')


def _pick_region(frame):
    import cv2
    scale = min(1.0, 1280 / frame.shape[1], 720 / frame.shape[0])
    title = "Keo chuot quanh ban can, Enter: xong, C: huy"
    picked = cv2.selectROI(title, cv2.resize(frame, None, fx=scale, fy=scale))
    cv2.destroyAllWindows()
    if picked[2] < 5 or picked[3] < 5:
        raise ValueError("chưa chọn vùng")
    region = scale_region(picked, scale)
    print("Vùng đã chọn, lần sau dùng lại: --vung " + ",".join(map(str, region)))
    return region


def _frames(src, args, begin=0.0, end=None, progress=False):
    """Frames of one source, with the region chosen or checked on the first one."""
    minute = 5
    for i, (t, frame) in enumerate(sources.read_frames(
            src, fps=args.fps, timeout_ms=round(args.cho * 1000), begin=begin, end=end)):
        if i == 0:
            if args.chon_vung and not args.vung:
                args.vung = _pick_region(frame)
            if args.vung:
                x, y, w, h = args.vung
                height, width = frame.shape[:2]
                if x + w > width or y + h > height:
                    raise ValueError(f"vùng nằm ngoài hình ({width}x{height})")
        if progress and t >= minute * 60:
            print(f"  đã xem {minute} phút video", flush=True)
            minute += 5
        yield t, frame


def _done(args):
    return {r["nguon"] for r in extract.read_list(args.ra)}


def _videos(paths):
    for p in map(Path, paths):
        if p.is_dir():
            yield from sorted(f for f in p.rglob("*") if f.suffix.lower() in sources.VIDEO_SUFFIXES)
        else:
            yield p


def _fail(text):
    print(f"LỖI: {text}", file=sys.stderr)
    return 1


def _prefix(path):
    return f"{path.stem}_{hashlib.md5(str(path.resolve()).encode()).hexdigest()[:6]}"


def _summary(result):
    print(f"  {result.trucks} lượt dừng có xe, {result.empty} lượt nghi là bàn cân trống")
    if result.weighings:
        print(f"  {result.matched}/{result.weighings} lần cân có xe dừng đúng giờ trên phiếu")
        if result.matched < result.weighings / 2:
            print("  Khớp ít: đồng hồ máy cân và đầu ghi có thể lệch nhau. So giờ in trên ảnh với giờ\n"
                  "  trên phiếu, rồi thêm --lech SỐ_GIÂY (đầu ghi chạy nhanh hơn thì số dương).")


def _load_tickets(args):
    got = tickets.read(args.phieu, args.cot_gio, args.cot_bien)
    print(f"Phiếu cân: {len(got.weighings)} lần cân; cột giờ: {', '.join(got.time_columns)}; "
          f"cột biển số: {got.plate_column or 'không thấy'}")
    if got.unread:
        print(f"  {got.unread} phiếu không đọc được giờ")
    return tickets.shifted(got.weighings, args.lech)


def cmd_video(args):
    files = list(_videos(args.tep))
    if not files:
        return _fail("không thấy tệp video nào")
    if args.bat_dau and len(files) > 1:
        return _fail("--bat-dau chỉ dùng với một tệp video")
    return _video_by_ticket(files, args) if args.phieu and not args.ca_ngay else _video_whole(files, args)


def _video_whole(files, args):
    code = 0
    weighings = _load_tickets(args) if args.phieu else []
    done = _done(args)
    for f in files:
        source = str(f.resolve())
        print(f.name)
        if source in done:
            print("  đã trích trước đó, bỏ qua")
            continue
        start = args.bat_dau or sources.start_from_name(f.name)
        try:
            if weighings and not start:
                raise ValueError('tên tệp không có giờ bắt đầu, hãy thêm --bat-dau "2026-12-26 08:00"')
            length = sources.duration(str(f)) if weighings else 0
            mine = [w for w in weighings if 0 <= (w.time - start).total_seconds() <= length]
            _summary(extract.run(_frames(str(f), args, progress=True), source, _prefix(f), args.ra, start,
                                 region=lambda: args.vung, per_stop=args.so_anh, weighings=mine))
        except (sources.SourceError, ValueError) as e:
            code = _fail(f"{f.name}: {e}")
    return code


def _video_by_ticket(files, args):
    weighings = _load_tickets(args)
    code = 0
    spans = []
    for f in files:
        start = args.bat_dau or sources.start_from_name(f.name)
        if not start:
            code = _fail(f"{f.name}: tên tệp không có giờ bắt đầu, hãy thêm --bat-dau \"2026-12-26 08:00\"")
            continue
        try:
            spans.append((f, start, sources.duration(str(f))))
        except sources.SourceError as e:
            code = _fail(e)
    if not spans:
        return code

    def inside(w, start, length):
        return 0 <= (w.time - start).total_seconds() <= length

    covered = [w for w in weighings if any(inside(w, s, n) for _, s, n in spans)]
    if len(covered) < len(weighings):
        print(f"  {len(weighings) - len(covered)} lần cân không có video")
    chosen = tickets.thin_out(covered, args.toi_da)
    jobs = [(f, s, w) for f, s, n in spans
            for w in tickets.windows([x for x in chosen if inside(x, s, n)], args.truoc, args.sau)]

    def frames_of(job):
        f, start, window = job
        return _frames(str(f), args, max(0.0, (window.start - start).total_seconds()),
                       (window.end - start).total_seconds())

    return max(code, _by_window(
        jobs, args, frames_of,
        source=lambda job: f"{job[0].resolve()} | {job[2].start:%Y-%m-%d %H:%M:%S}",
        prefix=lambda job: f"{_prefix(job[0])}_{job[2].start:%Y%m%d%H%M%S}",
        start=lambda job: job[1], window=lambda job: job[2]))


def _by_window(jobs, args, frames_of, source, prefix, start, window):
    """Take the pictures of every ticket window. One that cannot be read is reported and left out."""
    done = _done(args)
    todo = [j for j in jobs if source(j) not in done]
    if len(todo) < len(jobs):
        print(f"  {len(jobs) - len(todo)} đoạn đã trích trước đó, bỏ qua")
    state = {"failed": 0, "in_a_row": 0}

    def guarded(job):
        try:
            yield from frames_of(job)
            state["in_a_row"] = 0
        except sources.SourceError as e:
            state["failed"] += 1
            state["in_a_row"] += 1
            _fail(f"đoạn {window(job).start:%H:%M:%S %d/%m/%Y}: {e}")

    def segments():
        for i, job in enumerate(todo, 1):
            if state["in_a_row"] >= GIVE_UP_AFTER:
                _fail("dừng lại vì hỏng nhiều đoạn liên tiếp. Kiểm tra IP, tài khoản và mật khẩu trước khi "
                      "chạy lại: thử sai nhiều lần có thể làm đầu ghi khoá tài khoản.")
                return
            print(f"  [{i}/{len(todo)}] {window(job).start:%d/%m %H:%M:%S}", flush=True)
            yield extract.Segment(guarded(job), source(job), prefix(job), start(job), window(job).weighings)

    if todo:
        _summary(extract.run_segments(segments(), args.ra, lambda: args.vung, args.so_anh))
    return 1 if state["failed"] else 0


def cmd_playback(args):
    if not args.phieu and not (args.tu and args.den):
        return _fail("cần --tu và --den, hoặc --phieu")
    if args.phieu:
        weighings = [w for w in _load_tickets(args)
                     if (not args.tu or w.time >= args.tu) and (not args.den or w.time <= args.den)]
        jobs = tickets.windows(tickets.thin_out(weighings, args.toi_da), args.truoc, args.sau)
        if not jobs:
            return _fail("không có lần cân nào trong khoảng thời gian này")
    else:
        jobs = [tickets.Window(args.tu, args.den, [])]
    password = os.environ.get("NVR_PASSWORD") or getpass.getpass("Mật khẩu đầu ghi: ")

    def url(w):
        return sources.playback_url(args.hang, args.ip, args.kenh, args.user, password, w.start, w.end,
                                    clock="utc" if args.gio == "utc" else "local", port=args.port)

    def source(w):
        return f"{args.hang} {args.ip} kênh {args.kenh} {w.start:%Y-%m-%d %H:%M:%S} - {w.end:%Y-%m-%d %H:%M:%S}"

    def prefix(w):
        return f"kenh{args.kenh}_{w.start:%Y%m%d%H%M%S}"

    def frames_of(w):
        return _frames(url(w), args, end=(w.end - w.start).total_seconds(), progress=not args.phieu)

    if args.thu:
        w = jobs[0]
        _, frame = next(sources.read_frames(url(w), timeout_ms=round(args.cho * 1000)))
        path = Path(args.ra) / f"thu_{prefix(w)}_{args.gio}.jpg"
        extract.save_jpeg(path, frame)
        print(f"Đã lưu {path}\nĐồng hồ trên ảnh phải là {w.start:%H:%M:%S %d/%m/%Y}. "
              "Nếu lệch 7 giờ, đổi --gio.")
        return 0

    total = sum((w.end - w.start).total_seconds() for w in jobs) / 60
    print(f"Cần xem {total:.0f} phút video. Đầu ghi phát theo tốc độ thật nên sẽ mất khoảng chừng đó.")
    if args.phieu:
        return _by_window(jobs, args, frames_of, source, prefix, start=lambda w: w.start, window=lambda w: w)

    w = jobs[0]
    if source(w) in _done(args):
        print("Đoạn này đã trích trước đó, bỏ qua")
        return 0
    result = extract.run(frames_of(w), source(w), prefix(w), args.ra, w.start, lambda: args.vung, args.so_anh)
    _summary(result)
    if result.seconds < total * 60 - SHORT_BY:
        return _fail(f"đoạn phát bị thiếu: chỉ nhận được {result.seconds / 60:.0f}/{total:.0f} phút. "
                     "Có thể mất kết nối hoặc đầu ghi không ghi liên tục. Ảnh đã trích vẫn được giữ.")
    return 0


def _has_samples(args):
    return bool(extract.read_list(args.ra))


def cmd_read(args):
    if not _has_samples(args):
        return _fail(f"{args.ra}: chưa có ảnh mẫu, hãy chạy lệnh video hoặc playback trước")
    from .reader import Reader
    print("Đang mở mô hình (lần đầu cần Internet để tải khoảng 35 MB)...")
    n = labels.pre_read(args.ra, Reader(), lambda done, total: print(f"  {done}/{total} ảnh", flush=True))
    print(f"Đã đọc {n} ảnh")
    states = [e["state"] for e in labels.events(args.ra)]
    for key, text in (("khop", "xe máy đọc trùng với phiếu"), ("khac", "xe máy đọc khác phiếu"),
                      ("chi_may", "xe không có phiếu, máy đọc được"),
                      ("chi_phieu", "xe chỉ có phiếu, máy không đọc được"), ("khong_co", "xe chưa có gợi ý nào")):
        print(f"  {states.count(key):4} {text}")
    print("Tiếp theo: python -m plate_samples dan-nhan" + (f' --ra "{args.ra}"' if args.ra != "mau" else ""))
    return 0


def cmd_label(args):
    if not _has_samples(args):
        return _fail(f"{args.ra}: chưa có ảnh mẫu, hãy chạy lệnh video hoặc playback trước")
    server = labels.make_server(args.ra, args.port)
    url = f"http://127.0.0.1:{args.port}"
    print(f"Mở {url} để dán nhãn. Mỗi nhãn được lưu ngay. Nhấn Ctrl+C ở đây khi xong.", flush=True)
    if not args.khong_mo:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
    return 0


def parser():
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--ra", default="mau", help="thư mục lưu ảnh mẫu (mặc định: mau)")
    common.add_argument("--so-anh", type=int, default=3, help="số ảnh mỗi lượt xe dừng (mặc định: 3)")
    common.add_argument("--vung", type=_region, help="chỉ theo dõi vùng bàn cân: x,y,rộng,cao")
    common.add_argument("--chon-vung", action="store_true", help="kéo chuột chọn vùng trên hình đầu tiên")
    common.add_argument("--fps", type=float, default=5, help="số khung hình xét mỗi giây (mặc định: 5)")

    common.add_argument("--phieu", help="tệp phiếu cân (.xlsx, .csv): chỉ lấy hình quanh giờ cân")
    common.add_argument("--ca-ngay", action="store_true",
                        help="quét hết video, phiếu chỉ để gợi ý biển số: dùng khi phiếu bị thiếu")
    common.add_argument("--cot-gio", nargs="+", help="tên cột giờ cân, khi công cụ nhận sai cột")
    common.add_argument("--cot-bien", help="tên cột biển số, khi công cụ nhận sai cột")
    common.add_argument("--truoc", type=float, default=30, help="số giây lấy trước giờ cân (mặc định: 30)")
    common.add_argument("--sau", type=float, default=30, help="số giây lấy sau giờ cân (mặc định: 30)")
    common.add_argument("--lech", type=float, default=0, help="đồng hồ đầu ghi nhanh hơn máy cân bao nhiêu giây")
    common.add_argument("--toi-da", type=int, help="chỉ lấy chừng này lần cân, rải đều")
    common.add_argument("--cho", type=float, default=15, help="số giây chờ kết nối đầu ghi (mặc định: 15)")

    p = argparse.ArgumentParser(prog="plate_samples", description="Trích ảnh mẫu xe dừng trên bàn cân")
    sub = p.add_subparsers(required=True)
    v = sub.add_parser("video", parents=[common], help="từ tệp video đã xuất khỏi đầu ghi")
    v.add_argument("tep", nargs="+", help="tệp video hoặc thư mục")
    v.add_argument("--bat-dau", type=_when, help="giờ bắt đầu của video, khi tên tệp không có")
    v.set_defaults(func=cmd_video)

    b = sub.add_parser("playback", parents=[common], help="xem lại trực tiếp từ đầu ghi qua mạng")
    b.add_argument("--hang", choices=sources.BRANDS, required=True)
    b.add_argument("--ip", required=True)
    b.add_argument("--port", type=int, default=554)
    b.add_argument("--kenh", type=int, default=1, help="số kênh camera (mặc định: 1)")
    b.add_argument("--user", required=True)
    b.add_argument("--tu", type=_when, help='ví dụ "2026-12-26 08:00"')
    b.add_argument("--den", type=_when)
    b.add_argument("--gio", choices=("utc", "dia-phuong"), default="utc", help="kiểu giờ đầu ghi hiểu")
    b.add_argument("--thu", action="store_true", help="chỉ chụp 1 ảnh để kiểm tra kết nối và giờ")
    b.set_defaults(func=cmd_playback)

    r = sub.add_parser("doc-bien", help="cho máy đọc trước biển số trên ảnh mẫu")
    r.add_argument("--ra", default="mau", help="thư mục ảnh mẫu (mặc định: mau)")
    r.set_defaults(func=cmd_read)
    d = sub.add_parser("dan-nhan", help="mở trang web trên máy này để xác nhận biển số")
    d.add_argument("--ra", default="mau", help="thư mục ảnh mẫu (mặc định: mau)")
    d.add_argument("--port", type=int, default=5190)
    d.add_argument("--khong-mo", action="store_true", help="không tự mở trình duyệt")
    d.set_defaults(func=cmd_label)
    return p


def _numbers_ok(args):
    if args.so_anh < 1 or args.fps <= 0 or args.cho <= 0:
        _fail("--so-anh, --fps và --cho phải lớn hơn 0")
    elif min(args.truoc, args.sau, args.toi_da or 0) < 0:
        _fail("--truoc, --sau và --toi-da không được âm")
    else:
        return True
    return False


def main(argv=None):
    for s in (sys.stdout, sys.stderr):
        if hasattr(s, "reconfigure"):
            s.reconfigure(encoding="utf-8")
    args = parser().parse_args(argv)
    if "so_anh" in args and not _numbers_ok(args):
        return 1
    try:
        extract.check_writable(args.ra)
    except PermissionError:
        return _fail("danh_sach.csv đang mở trong Excel, hãy đóng lại rồi chạy lại")
    try:
        return args.func(args)
    except (sources.SourceError, ValueError, OSError, RuntimeError) as e:
        return _fail(e)
    except KeyboardInterrupt:
        print("Đã dừng. Ảnh đã trích vẫn được giữ.", file=sys.stderr)
        return 130


if __name__ == "__main__":
    sys.exit(main())
