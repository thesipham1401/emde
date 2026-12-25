from plate_samples.stops import StopFinder, mark_empty
from scene import FPS, frames


def find(script, **kw):
    finder = StopFinder(**kw)
    out = []
    for i, f in enumerate(frames(script)):
        if i % 2 == 0:
            done = finder.push(i / FPS, f)
            if done:
                out.append(done)
    last = finder.finish()
    return out + ([last] if last else [])


DAY = [("empty", 5), ("truck", 1, 5), ("empty", 5), ("truck", 2, 5), ("empty", 5)]


def test_finds_each_still_period():
    assert len(find(DAY)) == 5


def test_empty_yard_is_told_apart_from_trucks():
    assert mark_empty(find(DAY)) == [True, False, True, False, True]


def test_stop_times_match_the_script():
    s = find(DAY)[1]
    # drives in 5-7 s, stands 7-12 s
    assert 7 <= s.start <= 9.5
    assert 11 <= s.end <= 12.5


def test_truck_that_never_stops_is_not_a_stop():
    stops = find([("empty", 5), ("truck", 1, 0), ("empty", 5)])
    # the yard looks the same before and after, so it is one still period
    assert len(stops) == 1
    assert stops[0].start < 1


def test_trucks_without_an_empty_yard_between_are_separate():
    stops = find([("truck", 1, 5), ("truck", 2, 5), ("truck", 3, 5)])
    assert mark_empty(stops).count(False) == 3


def test_keeps_a_few_frames_spread_over_the_stop():
    s = find([("truck", 1, 10)], per_stop=3)[0]
    times = [t for t, _, _ in s.shots]
    assert len(times) == 3
    assert min(b - a for a, b in zip(times, times[1:])) >= 1


def test_a_person_moving_does_not_split_one_truck():
    finder, out = StopFinder(), []
    for i, f in enumerate(frames([("truck", 1, 12)])):
        t = i / FPS
        if 6 < t < 8:
            x = int((t - 6) * 250)
            f = f.copy()
            f[120:330, x:x + 90] = 255
        done = finder.push(t, f)
        if done:
            out.append(done)
    out.append(finder.finish())
    assert len([s for s in out if s and s.start < 14]) == 1


def test_movement_outside_the_region_is_ignored():
    finder, out = StopFinder(region=(0, 0, 200, 90)), []
    for i, f in enumerate(frames(DAY)):
        done = finder.push(i / FPS, f)
        if done:
            out.append(done)
    last = finder.finish()
    assert out == []
    assert last.end > 30
