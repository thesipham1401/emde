from datetime import datetime, timedelta, timezone

import pytest

from plate_samples import sources
from scene import FPS, write_video

T0 = datetime(2026, 12, 26, 8, 0, 0)
T1 = datetime(2026, 12, 26, 9, 30, 0)
VN = timezone(timedelta(hours=7))


def test_hikvision_url_in_utc():
    url = sources.playback_url("hikvision", "10.0.0.5", 2, "admin", "pw", T0, T1, clock="utc", tz=VN)
    assert url == ("rtsp://admin:pw@10.0.0.5:554/Streaming/tracks/201"
                   "?starttime=20261226T010000Z&endtime=20261226T023000Z")


def test_hikvision_url_in_local_time():
    url = sources.playback_url("hikvision", "10.0.0.5", 1, "admin", "pw", T0, T1, clock="local", tz=VN)
    assert "tracks/101?starttime=20261226T080000Z&endtime=20261226T093000Z" in url


def test_dahua_url():
    url = sources.playback_url("dahua", "10.0.0.5", 3, "admin", "pw", T0, T1, clock="local", port=8554)
    assert url == ("rtsp://admin:pw@10.0.0.5:8554/cam/playback?channel=3"
                   "&starttime=2026_12_26_08_00_00&endtime=2026_12_26_09_30_00")


def test_special_characters_in_password_are_escaped():
    url = sources.playback_url("dahua", "h", 1, "admin", "a@b:c/d#", T0, T1)
    assert "admin:a%40b%3Ac%2Fd%23@h:554" in url


def test_end_must_be_after_start():
    with pytest.raises(ValueError):
        sources.playback_url("dahua", "h", 1, "u", "p", T1, T0)


@pytest.mark.parametrize("name,expected", [
    ("ch01_20261226080000.mp4", T0),
    ("NVR_ch1_main_20261226080000_20261226093000.dav", T0),
    ("20261226_080000.mp4", T0),
    ("2026-12-26 08-00-00.mp4", T0),
    ("xe tai.mp4", None),
    ("20269999080000.mp4", None),
])
def test_start_time_from_file_name(name, expected):
    assert sources.start_from_name(name) == expected


def test_read_frames_samples_at_requested_rate(tmp_path):
    p = write_video(tmp_path / "a.mp4", [("empty", 4)])
    got = list(sources.read_frames(str(p), fps=5))
    assert 19 <= len(got) <= 21
    times = [t for t, _ in got]
    assert times[0] == pytest.approx(0, abs=0.11)
    assert times[-1] == pytest.approx(4, abs=0.3)
    assert times == sorted(times)


def test_read_frames_opens_vietnamese_path(tmp_path):
    p = write_video(tmp_path / "a.mp4", [("empty", 1)])
    q = p.rename(tmp_path / "cân xe số 1.mp4")
    assert list(sources.read_frames(str(q), fps=FPS))


def test_open_failure_never_shows_the_password():
    with pytest.raises(sources.SourceError) as e:
        list(sources.read_frames("rtsp://admin:bimat@127.0.0.1:9/x", timeout_ms=2000))
    assert "bimat" not in str(e.value)
    assert "127.0.0.1" in str(e.value)


def test_read_frames_can_start_and_end_inside_the_video(tmp_path):
    p = write_video(tmp_path / "a.mp4", [("empty", 20)])
    times = [t for t, _ in sources.read_frames(str(p), fps=5, begin=8, end=12)]
    assert times[0] == pytest.approx(8, abs=0.3)
    assert times[-1] == pytest.approx(12, abs=0.3)
    assert len(times) == pytest.approx(20, abs=2)


def test_duration(tmp_path):
    p = write_video(tmp_path / "a.mp4", [("empty", 20)])
    assert sources.duration(str(p)) == pytest.approx(20, abs=0.2)
