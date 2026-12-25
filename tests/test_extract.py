import csv
from datetime import datetime

import cv2
import numpy as np
import pytest

from plate_samples import extract
from plate_samples.__main__ import main
from scene import write_video

DAY = [("empty", 5), ("truck", 1, 5), ("empty", 5), ("truck", 2, 5), ("empty", 5)]


@pytest.fixture(scope="module")
def video(tmp_path_factory):
    return write_video(tmp_path_factory.mktemp("v") / "ch01_20261226080000.mp4", DAY)


def rows(out):
    with open(out / "danh_sach.csv", encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def test_video_to_sorted_samples(video, tmp_path):
    out = tmp_path / "mẫu"
    assert main(["video", str(video), "--ra", str(out)]) == 0
    r = rows(out)
    trucks = [x for x in r if x["loai"] == "co_xe"]
    assert len({x["su_kien"] for x in trucks}) == 2
    assert len(trucks) == 6
    for x in r:
        img = cv2.imdecode(np.fromfile(out / x["tep"], np.uint8), cv2.IMREAD_COLOR)
        assert img.shape == (360, 640, 3)
        assert x["bien_so"] == ""
    t = datetime.fromisoformat(trucks[0]["thoi_diem"])
    assert datetime(2026, 12, 26, 8, 0, 7) <= t <= datetime(2026, 12, 26, 8, 0, 13)
    on_disk = {p.relative_to(out).as_posix() for p in out.rglob("*.jpg")}
    assert on_disk == {x["tep"] for x in r}


def test_second_run_keeps_labels(video, tmp_path):
    main(["video", str(video), "--ra", str(tmp_path)])
    p = tmp_path / "danh_sach.csv"
    text = p.read_text(encoding="utf-8-sig").replace(",\n", ",51C-123.45\n")
    p.write_text(text, encoding="utf-8-sig")
    before = rows(tmp_path)
    assert before[0]["bien_so"] == "51C-123.45"
    assert main(["video", str(video), "--ra", str(tmp_path)]) == 0
    assert rows(tmp_path) == before


def test_folder_of_videos(tmp_path):
    src = tmp_path / "src"
    src.mkdir()
    for n in ("a.mp4", "b.MP4"):
        write_video(src / n, [("empty", 3), ("truck", 1, 4), ("empty", 3)])
    (src / "ghi chu.txt").write_text("x")
    assert main(["video", str(src), "--ra", str(tmp_path / "o")]) == 0
    assert len({x["nguon"] for x in rows(tmp_path / "o")}) == 2


def test_a_broken_file_does_not_stop_the_others(video, tmp_path, capsys):
    bad = tmp_path / "hong.mp4"
    bad.write_bytes(b"khong phai video")
    assert main(["video", str(bad), str(video), "--ra", str(tmp_path / "o")]) == 1
    assert rows(tmp_path / "o")
    assert "hong.mp4" in capsys.readouterr().err


def test_samples_survive_an_interrupted_stream(tmp_path):
    from scene import FPS, frames

    def cut():
        for i, f in enumerate(frames(DAY)):
            if i / FPS > 20:
                raise KeyboardInterrupt
            yield i / FPS, f

    with pytest.raises(KeyboardInterrupt):
        extract.run(cut(), "nguon", "x", tmp_path)
    assert [x for x in rows(tmp_path) if x["loai"] == "co_xe"]


def test_playback_password_comes_from_environment(monkeypatch, tmp_path, capfd):
    monkeypatch.setenv("NVR_PASSWORD", "bimat")
    code = main(["playback", "--hang", "dahua", "--ip", "127.0.0.1", "--port", "9", "--cho", "2", "--user", "admin",
                 "--tu", "2026-12-26 08:00", "--den", "2026-12-26 09:00", "--ra", str(tmp_path)])
    cap = capfd.readouterr()  # also what OpenCV itself prints
    assert code == 1
    assert "bimat" not in cap.out + cap.err


def test_playback_trial_saves_one_picture(monkeypatch, video, tmp_path):
    monkeypatch.setenv("NVR_PASSWORD", "x")
    monkeypatch.setattr("plate_samples.sources.playback_url", lambda *a, **k: str(video))
    assert main(["playback", "--hang", "hikvision", "--ip", "h", "--user", "u", "--thu",
                 "--tu", "2026-12-26 08:00", "--den", "2026-12-26 09:00", "--ra", str(tmp_path)]) == 0
    assert len(list(tmp_path.rglob("*.jpg"))) == 1
    assert not (tmp_path / "danh_sach.csv").exists()


def test_playback_reports_a_short_recording(monkeypatch, video, tmp_path, capsys):
    monkeypatch.setenv("NVR_PASSWORD", "x")
    monkeypatch.setattr("plate_samples.sources.playback_url", lambda *a, **k: str(video))
    code = main(["playback", "--hang", "hikvision", "--ip", "h", "--user", "u",
                 "--tu", "2026-12-26 08:00", "--den", "2026-12-26 09:00", "--ra", str(tmp_path)])
    assert code == 1
    assert "thiếu" in capsys.readouterr().err
    assert rows(tmp_path)


def test_region_outside_the_picture_is_an_error(video, tmp_path, capsys):
    assert main(["video", str(video), "--vung", "600,0,200,100", "--ra", str(tmp_path)]) == 1
    assert "vùng" in capsys.readouterr().err


def test_region_picked_on_a_shrunk_picture_is_scaled_back():
    from plate_samples.__main__ import scale_region
    assert scale_region((10, 20, 100, 50), 0.5) == (20, 40, 200, 100)


def test_locked_list_is_noticed_before_the_work_starts(video, tmp_path, monkeypatch, capsys):
    def locked(out):
        raise PermissionError
    monkeypatch.setattr(extract, "check_writable", locked)
    assert main(["video", str(video), "--ra", str(tmp_path)]) == 1
    assert "Excel" in capsys.readouterr().err
    assert not list(tmp_path.rglob("*.jpg"))


def test_list_locked_during_the_work_is_saved_under_another_name(video, tmp_path, monkeypatch):
    real = extract._write_csv

    def locked(path, rows):
        if path.name == "danh_sach.csv":
            raise PermissionError
        real(path, rows)
    monkeypatch.setattr(extract, "_write_csv", locked)
    main(["video", str(video), "--ra", str(tmp_path)])
    assert len(list(tmp_path.glob("danh_sach_*.csv"))) == 1
