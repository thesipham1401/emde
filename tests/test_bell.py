import csv
import threading

import pytest

from gate_bell.bell import Bell, TooSoon
from gate_bell.relay import RelayError


class Relay:
    def __init__(self):
        self.pulses, self.error = [], None

    def pulse(self, seconds):
        if self.error:
            raise self.error
        self.pulses.append(seconds)


class Clock:
    now = 1000.0

    def __call__(self):
        return self.now


@pytest.fixture
def relay():
    return Relay()


@pytest.fixture
def clock():
    return Clock()


@pytest.fixture
def bell(relay, clock, tmp_path):
    return Bell(relay, seconds=1.5, rest=5, log=tmp_path / "nhat_ky.csv", clock=clock)


def test_press_rings_for_the_set_time(bell, relay):
    bell.press("An")
    assert relay.pulses == [1.5]


def test_second_press_right_after_does_not_ring(bell, relay, clock):
    bell.press("An")
    clock.now += 2
    with pytest.raises(TooSoon):
        bell.press("An")
    assert len(relay.pulses) == 1
    assert bell.status()["wait"] == 3


def test_rings_again_after_the_rest(bell, relay, clock):
    bell.press("An")
    clock.now += 5
    bell.press("An")
    assert len(relay.pulses) == 2


def test_two_presses_at_once_ring_once(clock, tmp_path):
    started, release, count = threading.Event(), threading.Event(), []

    class Slow:
        def pulse(self, seconds):
            count.append(seconds)
            started.set()
            release.wait(5)

    bell = Bell(Slow(), 1.5, 5, tmp_path / "l.csv", clock)
    t = threading.Thread(target=bell.press, args=("An",))
    t.start()
    started.wait(5)
    with pytest.raises(TooSoon):
        bell.press("Bình")
    release.set()
    t.join()
    assert len(count) == 1


def test_failed_ring_shows_the_error_and_can_be_retried_at_once(bell, relay):
    relay.error = RelayError("không thấy rơ-le")
    with pytest.raises(RelayError):
        bell.press("An")
    s = bell.status()
    assert s["error"] == "không thấy rơ-le" and s["wait"] == 0 and s["last"] is None
    relay.error = None
    bell.press("An")
    assert bell.status()["error"] is None and bell.status()["last"]


def test_log_keeps_who_and_result(bell, relay, clock, tmp_path):
    bell.press("An")
    clock.now += 10
    relay.error = RelayError("hỏng")
    with pytest.raises(RelayError):
        bell.press("Bình")
    with open(tmp_path / "nhat_ky.csv", encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f))
    assert [(r["nguoi_bam"], r["ket_qua"]) for r in rows] == [("An", "đã kêu"), ("Bình", "hỏng")]


def test_log_open_in_excel_does_not_turn_a_ring_into_a_failure(relay, clock, tmp_path):
    (tmp_path / "log").mkdir()  # a folder cannot be opened for writing, like a locked file
    Bell(relay, 1.5, 5, tmp_path / "log", clock).press("An")
    assert relay.pulses == [1.5]


def test_name_is_not_run_as_a_formula_by_excel(bell, tmp_path):
    bell.press("=1+1")
    assert "'=1+1" in (tmp_path / "nhat_ky.csv").read_text(encoding="utf-8-sig")
