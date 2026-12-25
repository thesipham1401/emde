"""Synthetic weighbridge footage: an empty yard, trucks that drive in, stop, leave."""
import cv2
import numpy as np

W, H, FPS = 640, 360, 10


def yard(seed=0):
    rng = np.random.default_rng(seed)
    small = rng.integers(60, 140, (9, 16), np.uint8)
    img = cv2.resize(small, (W, H), interpolation=cv2.INTER_CUBIC)
    return cv2.cvtColor(img, cv2.COLOR_GRAY2BGR)


def truck(seed):
    rng = np.random.default_rng(100 + seed)
    small = rng.integers(0, 255, (6, 8, 3), np.uint8)
    img = cv2.resize(small, (320, 220), interpolation=cv2.INTER_NEAREST)
    cv2.rectangle(img, (100, 170), (220, 205), (255, 255, 255), -1)
    cv2.putText(img, f"51C{seed:03d}", (105, 196), cv2.FONT_HERSHEY_SIMPLEX, 0.8, (0, 0, 0), 2)
    return img


def paste(bg, obj, x):
    out = bg.copy()
    x0, x1 = max(x, 0), min(x + obj.shape[1], W)
    if x1 > x0:
        out[100:100 + obj.shape[0], x0:x1] = obj[:, x0 - x:x1 - x]
    return out


def frames(script, noise=3):
    """script: ('empty', seconds) or ('truck', seed, stopped_seconds). Yields BGR frames."""
    rng = np.random.default_rng(7)
    bg = yard()

    pool = [rng.normal(0, noise, (H, W, 1)).astype(np.int16) for _ in range(12)]

    def noisy(img):
        return np.clip(img + pool[rng.integers(12)], 0, 255).astype(np.uint8)

    for step in script:
        if step[0] == "empty":
            for _ in range(int(step[1] * FPS)):
                yield noisy(bg)
        else:
            _, seed, stopped = step
            t = truck(seed)
            for x in np.linspace(-320, 160, 2 * FPS):
                yield noisy(paste(bg, t, int(x)))
            for _ in range(int(stopped * FPS)):
                yield noisy(paste(bg, t, 160))
            for x in np.linspace(160, W, 2 * FPS):
                yield noisy(paste(bg, t, int(x)))


def write_video(path, script):
    vw = cv2.VideoWriter(str(path), cv2.VideoWriter_fourcc(*"mp4v"), FPS, (W, H))
    assert vw.isOpened()
    for f in frames(script):
        vw.write(f)
    vw.release()
    return path
