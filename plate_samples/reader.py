"""Reading plates with ready-made models. They only help the person who labels."""
import cv2
import numpy as np

from . import plates

MARGIN = 0.08       # around the found plate; the models miss characters on a tight cut
CUT_OFF = 0.4       # confidence is multiplied by this when the plate runs out of the picture
PART = 0.6          # size of the four overlapping parts searched besides the whole picture

INSTALL = ("chưa cài mô hình đọc biển số. Chạy hai lệnh:\n"
           "  python -m pip install onnxruntime pyyaml rich tqdm\n"
           "  python -m pip install --no-deps fast-plate-ocr open-image-models")


def _real_models():
    import logging
    try:
        from fast_plate_ocr import LicensePlateRecognizer
        from open_image_models import create_detector
    except ImportError:
        raise RuntimeError(INSTALL)
    for name in ("open_image_models", "fast_plate_ocr"):
        logging.getLogger(name).setLevel(logging.WARNING)
    detector = create_detector("yolo-v9-s-608-license-plate-end2end", conf_thresh=0.1,
                               providers=["CPUExecutionProvider"])
    recogniser = LicensePlateRecognizer("cct-s-v2-global-model", device="cpu")

    def detect(image):
        boxes = [(r.bounding_box, r.confidence) for r in detector.predict(image)]
        return [(b.x1, b.y1, b.x2, b.y2, c) for b, c in boxes]

    def ocr(crop):
        p = recogniser.run(cv2.cvtColor(crop, cv2.COLOR_BGR2RGB), return_confidence=True)[0]
        return p.plate, float(np.min(p.char_probs)) if p.plate else 0.0

    return detect, ocr


class Reader:
    def __init__(self, detect=None, ocr=None):
        if detect is None:
            detect, ocr = _real_models()
        self._detect, self._ocr = detect, ocr

    def read(self, image):
        """(plate, confidence 0-1, (x, y, w, h) or None)"""
        height, width = image.shape[:2]
        found = self._search(image, 0, 0)
        # The model shrinks its picture, and a far plate is then only a few pixels wide. On real
        # plates pasted into Full HD pictures the parts raised the hits from 13 to 28 of 30.
        h, w = round(height * PART), round(width * PART)
        for y in (0, height - h):
            for x in (0, width - w):
                found += self._search(image[y:y + h, x:x + w], x, y)
        if not found:
            return "", 0.0, None
        return max(found, key=lambda f: (plates.is_valid(f[0]), f[1]))

    def read_file(self, path):
        image = cv2.imdecode(np.fromfile(path, np.uint8), cv2.IMREAD_COLOR)
        return self.read(image) if image is not None else ("", 0.0, None)

    def _search(self, image, left, top):
        height, width = image.shape[:2]
        out = []
        for x1, y1, x2, y2, _ in self._detect(image):
            x1, y1, x2, y2 = (int(v) for v in (max(x1, 0), max(y1, 0), min(x2, width), min(y2, height)))
            if x2 - x1 < 8 or y2 - y1 < 5:
                continue
            mx, my = round((x2 - x1) * MARGIN), round((y2 - y1) * MARGIN)
            crop = image[max(y1 - my, 0):y2 + my, max(x1 - mx, 0):x2 + mx]
            text, sure = self._ocr(crop)
            if min(x1, y1) <= 2 or x2 >= width - 2 or y2 >= height - 2:
                sure *= CUT_OFF
            out.append((plates.fix(text), sure, (left + x1, top + y1, x2 - x1, y2 - y1)))
        return out
