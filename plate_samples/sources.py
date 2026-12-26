"""Where the pictures come from: exported video files, or playback from a recorder."""
import os
import re
from datetime import datetime, timezone
from urllib.parse import quote, urlsplit

# Read by OpenCV when it opens a stream. TCP: no torn pictures. -8: FFmpeg stays quiet,
# since its messages can hold the address with the password in it.
os.environ.setdefault("OPENCV_FFMPEG_CAPTURE_OPTIONS", "rtsp_transport;tcp")
os.environ.setdefault("OPENCV_FFMPEG_LOGLEVEL", "-8")

import cv2  # noqa: E402

# the function moved between OpenCV 4.12 and 4.14
(cv2 if hasattr(cv2, "setLogLevel") else cv2.utils.logging).setLogLevel(0)

VIDEO_SUFFIXES = {".mp4", ".avi", ".mkv", ".mov", ".dav", ".ts", ".h264", ".h265"}
BRANDS = ("hikvision", "dahua")

_STAMP = re.compile(r"(20\d\d)[-_.]?(\d\d)[-_.]?(\d\d)[-_ T]*(\d\d)[-_.:]?(\d\d)[-_.:]?(\d\d)")


class SourceError(Exception):
    """The video cannot be opened. The message never holds a password."""


def playback_url(brand, host, channel, user, password, start, end, *, clock="utc", port=554, tz=None):
    """RTSP address of a recording. `start` and `end` are naive local times.

    clock: what the recorder expects in the address, "utc" or "local". It differs by firmware.
    """
    if end <= start:
        raise ValueError("giờ kết thúc phải sau giờ bắt đầu")

    def stamp(t, fmt):
        if clock == "utc":
            t = (t.replace(tzinfo=tz) if tz else t).astimezone(timezone.utc)
        return t.strftime(fmt)

    base = f"rtsp://{quote(user, safe='')}:{quote(password, safe='')}@{host}:{port}"
    if brand == "hikvision":
        fmt = "%Y%m%dT%H%M%SZ"
        return (f"{base}/Streaming/tracks/{channel}01"
                f"?starttime={stamp(start, fmt)}&endtime={stamp(end, fmt)}")
    if brand == "dahua":
        fmt = "%Y_%m_%d_%H_%M_%S"
        return (f"{base}/cam/playback?channel={channel}"
                f"&starttime={stamp(start, fmt)}&endtime={stamp(end, fmt)}")
    raise ValueError(f"chưa hỗ trợ hãng {brand}")


def start_from_name(name):
    """Recorders put the start time in the file name. None if there is none."""
    for m in _STAMP.finditer(name):
        try:
            return datetime(*map(int, m.groups()))
        except ValueError:
            continue
    return None


def _safe_name(src):
    if "://" in src:
        u = urlsplit(src)
        return f"{u.scheme}://{u.hostname}:{u.port}"
    return src


def _open(src, timeout_ms=15000):
    if "://" in src:
        cap = cv2.VideoCapture(src, cv2.CAP_FFMPEG, [
            cv2.CAP_PROP_OPEN_TIMEOUT_MSEC, timeout_ms, cv2.CAP_PROP_READ_TIMEOUT_MSEC, timeout_ms])
    else:
        cap = cv2.VideoCapture(src, cv2.CAP_FFMPEG)
    if not cap.isOpened():
        cap.release()
        raise SourceError(f"không mở được {_safe_name(src)}")
    return cap


def duration(src):
    """Length in seconds; infinite if the file does not say."""
    cap = _open(src)
    try:
        frames, fps = cap.get(cv2.CAP_PROP_FRAME_COUNT), cap.get(cv2.CAP_PROP_FPS)
        return frames / fps if frames > 0 and fps > 0 else float("inf")
    finally:
        cap.release()


def _grabbed(cap):
    """Seconds of the frame just grabbed, by the file's own time stamps."""
    return cap.get(cv2.CAP_PROP_POS_MSEC) / 1000


def read_frames(src, fps=5.0, timeout_ms=15000, begin=0.0, end=None):
    """Yield (seconds from the first frame, BGR frame), at most `fps` per second."""
    cap = _open(src, timeout_ms)
    try:
        if not cap.grab():
            raise SourceError(f"{_safe_name(src)} không có hình")
        first = _grabbed(cap)
        t = 0.0
        if begin > 0:
            cap.set(cv2.CAP_PROP_POS_MSEC, (first + begin) * 1000)
            t = _grabbed(cap) - first if cap.grab() else -1.0
            if not begin - 5 <= t <= begin + 1:
                # some exports have no index to jump by: go through from the start
                cap.release()
                cap = _open(src, timeout_ms)
                t = 0.0
                if not cap.grab():
                    raise SourceError(f"{_safe_name(src)} không có hình")
        nominal = cap.get(cv2.CAP_PROP_FPS)
        step = 1 / nominal if 1 <= nominal <= 120 else 1 / 25
        due = begin
        found = False
        while end is None or t <= end:
            if t + step / 2 >= due:
                ok, frame = cap.retrieve()
                if ok:
                    due = max(due + 1 / fps, t)
                    found = True
                    yield t, frame
            if not cap.grab():
                break
            pos = _grabbed(cap) - first
            # some exports carry broken time stamps: then count frames instead
            t = pos if pos > t else t + step
        if not found:
            raise SourceError(f"{_safe_name(src)} không có hình ở đoạn cần lấy")
    finally:
        cap.release()
