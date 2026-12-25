"""Find the times when the picture stands still: a truck on the scale, or an empty yard.

No recognition model here, on purpose: a model would drop exactly the plates it cannot
read, and those are the samples worth having.
"""
from collections import deque
from dataclasses import dataclass, field

import cv2
import numpy as np

THUMB_W = 160
PIXEL_CHANGED = 15       # grey levels
MOVING_SHARE = 0.01      # more changed pixels than this: something moves
SAME_SCENE_SHARE = 0.08  # fewer changed pixels than this: the same scene again
COMPARE_SECONDS = 1.0
MIN_STILL_SECONDS = 1.0
SHOT_SPACING = 1.0


@dataclass
class Stop:
    start: float
    end: float
    thumb: np.ndarray
    shots: list = field(default_factory=list)  # (time, sharpness, frame), by time


def _changed(a, b):
    return float(np.mean(cv2.absdiff(a, b) > PIXEL_CHANGED))


def _same_scene(a, b):
    # take out an even change of light before comparing
    d = a.astype(np.int16) - b.astype(np.int16)
    return float(np.mean(np.abs(d - np.median(d)) > PIXEL_CHANGED)) < SAME_SCENE_SHARE


class StopFinder:
    """Feed frames in order. A stop comes out once a different scene follows it."""

    def __init__(self, region=None, per_stop=3):
        self.region = region
        self.per_stop = per_stop
        self._recent = deque()
        self._still_since = None
        self._current = None
        self._last_shot = 0.0
        self._running = False  # the still period in progress belongs to _current

    def push(self, t, frame):
        view = frame
        if self.region:
            x, y, w, h = self.region
            view = frame[y:y + h, x:x + w]
        grey = cv2.cvtColor(view, cv2.COLOR_BGR2GRAY)
        size = (THUMB_W, max(1, round(THUMB_W * grey.shape[0] / grey.shape[1])))
        thumb = cv2.resize(grey, size, interpolation=cv2.INTER_AREA)

        self._recent.append((t, thumb))
        while len(self._recent) > 1 and self._recent[1][0] <= t - COMPARE_SECONDS:
            self._recent.popleft()
        then, old = self._recent[0]
        if t - then < COMPARE_SECONDS - 1e-6:
            return None
        if _changed(thumb, old) > MOVING_SHARE:
            self._still_since = None
            self._running = False
            return None
        if self._still_since is None:
            self._still_since = then
        if t - self._still_since < COMPARE_SECONDS + MIN_STILL_SECONDS - 1e-6:
            return None

        done = None
        if not self._running:
            if self._current is None or not _same_scene(self._current.thumb, thumb):
                done = self._current
                self._current = Stop(self._still_since, t, thumb)
            self._running = True
        self._current.end = t
        self._keep(t, float(cv2.Laplacian(grey, cv2.CV_64F).var()), frame)
        return done

    def finish(self):
        done, self._current, self._running = self._current, None, False
        return done

    def _keep(self, t, sharp, frame):
        shots = self._current.shots
        if shots and t - self._last_shot < SHOT_SPACING - 1e-6:
            return
        self._last_shot = t
        shots.append((t, sharp, frame))
        if len(shots) > self.per_stop:
            shots.remove(min(shots, key=lambda s: s[1]))


def mark_empty(stops):
    """For each stop, whether it looks like the empty yard.

    Trucks differ from each other; the empty yard keeps coming back. So the largest group
    of look-alikes is the empty yard. Compared step by step, so slow daylight changes do
    not break the group. Without a scene that comes back, nothing is marked.
    """
    group = list(range(len(stops)))

    def root(i):
        while group[i] != i:
            i = group[i]
        return i

    for i in range(len(stops)):
        for j in range(i):
            if _same_scene(stops[i].thumb, stops[j].thumb):
                group[root(i)] = root(j)
    roots = [root(i) for i in range(len(stops))]
    if not roots:
        return []
    biggest = max(roots, key=roots.count)
    if roots.count(biggest) < 2:
        return [False] * len(stops)
    return [r == biggest for r in roots]
