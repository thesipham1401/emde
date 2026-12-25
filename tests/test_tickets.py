import csv
from datetime import datetime, time, timedelta

import openpyxl
import pytest

from plate_samples import tickets
from plate_samples.__main__ import main
from plate_samples.tickets import Weighing
from scene import write_video

T = datetime(2026, 12, 26, 8, 0, 0)


def at(seconds):
    return T + timedelta(seconds=seconds)


def xlsx(path, rows):
    wb = openpyxl.Workbook()
    for r in rows:
        wb.active.append(r)
    wb.save(path)
    return path


# --- reading the ticket file ---

@pytest.mark.parametrize("value,expected", [
    (datetime(2026, 12, 26, 8, 5), datetime(2026, 12, 26, 8, 5)),
    ("26/12/2026 08:05:30", datetime(2026, 12, 26, 8, 5, 30)),
    ("08:05 26-12-2026", datetime(2026, 12, 26, 8, 5)),
    ("2026-12-26 08:05", datetime(2026, 12, 26, 8, 5)),
    ("5/1/2026 2:05 CH", datetime(2026, 1, 5, 14, 5)),
    ("26/12/2026 12:10:00 SA", datetime(2026, 12, 26, 0, 10)),
    ("26/12/2026", None),
    ("12.500", None),
    (12500, None),
    (None, None),
    ("45/12/2026 08:05", None),
])
def test_parse_when(value, expected):
    assert tickets.parse_when(value) == expected


def test_excel_with_title_rows_and_two_weighings(tmp_path):
    p = xlsx(tmp_path / "p.xlsx", [
        ["TRẠM CÂN ABC"], [],
        ["Số phiếu", "Biển số", "Giờ cân 1", "KL 1", "Giờ cân 2", "KL 2"],
        [1, "51C-123.45", at(0), 32000, at(1800), 12000],
        [2, "60H 99887", at(300), 30000, None, None],
    ])
    got = tickets.read(p)
    assert got.weighings == [Weighing(at(0), "51C-123.45"), Weighing(at(300), "60H 99887"),
                             Weighing(at(1800), "51C-123.45")]
    assert got.time_columns == ["Giờ cân 1", "Giờ cân 2"]
    assert got.plate_column == "Biển số"


def test_date_and_time_in_separate_columns(tmp_path):
    p = xlsx(tmp_path / "p.xlsx", [
        ["Ngày", "Xe", "Giờ vào", "Giờ ra"],
        [datetime(2026, 12, 26), "51C12345", time(8, 5), "08:35"],
        [datetime(2026, 12, 26), "51C12346", time(9, 5), "09:35"]])
    assert [w.time for w in tickets.read(p).weighings] == [
        datetime(2026, 12, 26, h, m) for h, m in ((8, 5), (8, 35), (9, 5), (9, 35))]


@pytest.mark.parametrize("encoding,sep", [("utf-8-sig", ","), ("utf-8", ";"), ("utf-16", "\t"), ("cp1258", ";")])
def test_csv_encodings_and_separators(tmp_path, encoding, sep):
    p = tmp_path / "p.csv"
    p.write_text(f"Xe{sep}Lúc cân\n51C-12345{sep}26/12/2026 08:00\n", encoding=encoding)
    assert tickets.read(p).weighings == [Weighing(T, "51C-12345")]


def test_columns_can_be_named(tmp_path):
    p = xlsx(tmp_path / "p.xlsx", [["In lúc", "Cân lúc", "Xe"], [at(500), at(0), "51C12345"]])
    assert [w.time for w in tickets.read(p, time_columns=["cân lúc"]).weighings] == [T]


def test_unknown_column_lists_the_ones_there(tmp_path):
    p = xlsx(tmp_path / "p.xlsx", [["Cân lúc", "Xe"], [T, "51C12345"]])
    with pytest.raises(ValueError, match="Cân lúc"):
        tickets.read(p, time_columns=["abc"])


def test_no_times_found_is_an_error(tmp_path):
    with pytest.raises(ValueError, match="giờ"):
        tickets.read(xlsx(tmp_path / "p.xlsx", [["Xe"], ["51C12345"]]))


def test_old_xls_says_what_to_do(tmp_path):
    p = tmp_path / "p.xls"
    p.write_bytes(b"\xd0\xcf\x11\xe0")
    with pytest.raises(ValueError, match="xlsx"):
        tickets.read(p)


# --- time windows ---

def test_overlapping_windows_are_joined():
    w = [Weighing(at(0), "a"), Weighing(at(40), "b"), Weighing(at(600), "c")]
    got = tickets.windows(w, before=30, after=30)
    assert [(x.start, x.end) for x in got] == [(at(-30), at(70)), (at(570), at(630))]
    assert [len(x.weighings) for x in got] == [2, 1]


def test_clock_difference_shifts_the_windows():
    got = tickets.windows([Weighing(T, "a")], before=30, after=30, shift=120)
    assert (got[0].start, got[0].end) == (at(90), at(150))
    assert got[0].weighings == [Weighing(at(120), "a")]


def test_thin_out_keeps_the_whole_day():
    w = [Weighing(at(i * 60), "") for i in range(100)]
    got = tickets.thin_out(w, 5)
    assert len(got) == 5 and got[0] == w[0] and got[-1] == w[-1]
    assert tickets.thin_out(w, None) == w


# --- with video ---
# trucks stand at 32-42 s, 66-76 s and 100-110 s
SCRIPT = [("empty", 30), ("truck", 1, 10), ("empty", 20), ("truck", 2, 10), ("empty", 20), ("truck", 3, 10),
          ("empty", 20)]


@pytest.fixture(scope="module")
def video(tmp_path_factory):
    return write_video(tmp_path_factory.mktemp("v") / "ch01_20261226080000.mp4", SCRIPT)


def ticket_file(path, *weighings):
    return str(xlsx(path / "p.xlsx", [["Xe", "Giờ"], *[[plate, at(s)] for s, plate in weighings]]))


def rows(out):
    with open(out / "danh_sach.csv", encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def trucks(out):
    return {r["su_kien"]: r["bien_so_phieu"] for r in rows(out) if r["loai"] == "co_xe"}


def test_only_ticket_times_are_taken_with_their_plates(video, tmp_path):
    p = ticket_file(tmp_path, (38, "51C-00001"), (106, "51C-00003"))
    assert main(["video", str(video), "--phieu", p, "--truoc", "12", "--sau", "12", "--ra", str(tmp_path)]) == 0
    assert sorted(trucks(tmp_path).values()) == ["51C-00001", "51C-00003"]
    for r in rows(tmp_path):
        assert r["bien_so"] == ""  # a typed plate can be wrong: a person confirms it
        s = (datetime.fromisoformat(r["thoi_diem"]) - T).total_seconds()
        assert 25 <= s <= 51 or 93 <= s <= 119


def test_same_truck_weighed_twice_is_not_taken_for_an_empty_yard(tmp_path):
    v = write_video(tmp_path / "ch01_20261226080000.mp4", [("truck", 1, 12), ("empty", 20), ("truck", 1, 12)])
    p = ticket_file(tmp_path, (8, "51C-00001"), (44, "51C-00001"))
    main(["video", str(v), "--phieu", p, "--truoc", "5", "--sau", "5", "--ra", str(tmp_path)])
    assert list(trucks(tmp_path).values()) == ["51C-00001"] * 2


def test_wrong_clock_is_reported_and_can_be_corrected(video, tmp_path, capsys):
    p = ticket_file(tmp_path, (38 - 20, "51C-00001"), (72 - 20, "51C-00002"), (106 - 20, "51C-00003"))
    args = ["video", str(video), "--phieu", p, "--truoc", "6", "--sau", "6"]
    main([*args, "--ra", str(tmp_path / "a")])
    cap = capsys.readouterr()
    assert "0/3" in cap.out and "--lech" in cap.out
    main([*args, "--lech", "20", "--ra", str(tmp_path / "b")])
    assert "3/3" in capsys.readouterr().out
    assert sorted(trucks(tmp_path / "b").values()) == ["51C-00001", "51C-00002", "51C-00003"]


def test_tickets_outside_the_video_are_counted(video, tmp_path, capsys):
    p = ticket_file(tmp_path, (38, "51C-00001"), (90000, "51C-00009"))
    main(["video", str(video), "--phieu", p, "--ra", str(tmp_path)])
    assert "1 lần cân không có video" in capsys.readouterr().out


def test_file_without_a_start_time_needs_one(video, tmp_path, capsys):
    v = tmp_path / "xe.mp4"
    v.write_bytes(video.read_bytes())
    p = ticket_file(tmp_path, (38, "51C-00001"))
    args = ["video", str(v), "--phieu", p, "--ra", str(tmp_path)]
    assert main(args) == 1
    assert "--bat-dau" in capsys.readouterr().err
    assert main([*args, "--bat-dau", "2026-12-26 08:00"]) == 0
    assert "51C-00001" in trucks(tmp_path).values()


def test_running_again_skips_what_is_done(video, tmp_path):
    p = ticket_file(tmp_path, (38, "51C-00001"))
    args = ["video", str(video), "--phieu", p, "--ra", str(tmp_path)]
    main(args)
    before = rows(tmp_path)
    assert main(args) == 0
    assert rows(tmp_path) == before


def playback(tmp_path, p, *more):
    return main(["playback", "--hang", "hikvision", "--ip", "h", "--user", "u", "--phieu", p,
                 "--truoc", "12", "--sau", "12", "--ra", str(tmp_path), *more])


def test_playback_asks_only_for_ticket_times(video, tmp_path, monkeypatch):
    asked = []

    def url(brand, host, channel, user, password, start, end, **k):
        asked.append((start, end))
        return str(video)
    monkeypatch.setenv("NVR_PASSWORD", "x")
    monkeypatch.setattr("plate_samples.sources.playback_url", url)
    assert playback(tmp_path, ticket_file(tmp_path, (38, "51C-00001"), (3600, "51C-00002"))) == 0
    assert asked == [(at(26), at(50)), (at(3588), at(3612))]


def test_playback_gives_up_before_the_recorder_locks_the_account(tmp_path, monkeypatch, capsys):
    asked = []
    monkeypatch.setenv("NVR_PASSWORD", "x")
    monkeypatch.setattr("plate_samples.sources.playback_url", lambda *a, **k: asked.append(1) or "khong co.mp4")
    p = ticket_file(tmp_path, *[(i * 600, "51C-00001") for i in range(10)])
    assert playback(tmp_path, p) == 1
    assert len(asked) == 3
    assert "mật khẩu" in capsys.readouterr().err


def test_playback_needs_times_or_tickets(tmp_path, monkeypatch, capsys):
    monkeypatch.setenv("NVR_PASSWORD", "x")
    assert main(["playback", "--hang", "hikvision", "--ip", "h", "--user", "u", "--ra", str(tmp_path)]) == 1
    assert "--phieu" in capsys.readouterr().err


def test_missing_tickets_whole_video_with_the_tickets_as_hints(video, tmp_path):
    p = ticket_file(tmp_path, (72, "51C-00002"))
    assert main(["video", str(video), "--phieu", p, "--ca-ngay", "--ra", str(tmp_path)]) == 0
    assert list(trucks(tmp_path).values()) == ["", "51C-00002", ""]
