import cv2
import numpy as np
import pytest

from plate_samples.reader import Reader


def picture():
    return np.zeros((1000, 2000, 3), np.uint8)


def test_reads_the_best_plate_and_gives_its_place():
    boxes = [(100, 100, 200, 150, .9), (900, 600, 1100, 700, .8)]
    texts = {100: ("1A", .9), 200: ("51C12345", .95)}
    r = Reader(detect=lambda im: boxes, ocr=lambda crop: texts[min(texts, key=lambda w: abs(w - crop.shape[1]))])
    assert r.read(picture()) == ("51C12345", .95, (900, 600, 200, 100))


def test_a_margin_is_left_around_the_plate():
    seen = []
    r = Reader(detect=lambda im: [(900, 600, 1100, 700, .8)], ocr=lambda c: seen.append(c.shape[:2]) or ("51C12345", .9))
    r.read(picture())
    assert seen[0][0] > 100 and seen[0][1] > 200


def test_a_small_far_plate_is_looked_for_in_parts():
    def detect(im):
        return [] if im.shape[1] == 2000 else [(10, 20, 60, 50, .8)]
    text, _, box = Reader(detect=detect, ocr=lambda c: ("51C12345", .9)).read(picture())
    assert text == "51C12345"
    assert box == (10, 20, 50, 30)


def test_no_plate():
    assert Reader(detect=lambda im: [], ocr=None).read(picture()) == ("", 0.0, None)


def test_a_plate_touching_the_edge_of_the_picture_is_not_trusted():
    r = Reader(detect=lambda im: [(1800, 600, 2000, 700, .9)], ocr=lambda c: ("51C1234", 1.0))
    assert r.read(picture())[1] < .5


def test_the_real_models_read_a_drawn_plate():
    pytest.importorskip("fast_plate_ocr")
    from PIL import Image, ImageDraw, ImageFont
    im = Image.new("RGB", (1920, 1080), (70, 80, 90))
    d = ImageDraw.Draw(im)
    font = ImageFont.truetype("arialbd.ttf", 62)
    d.rectangle((700, 300, 1300, 900), fill=(40, 60, 120))
    d.rectangle((860, 700, 1110, 850), fill="white", outline="black", width=4)
    d.text((985, 738), "51C", font=font, fill="black", anchor="mm")
    d.text((985, 810), "123.45", font=font, fill="black", anchor="mm")
    text, sure, box = Reader().read(cv2.cvtColor(np.array(im), cv2.COLOR_RGB2BGR))
    assert text == "51C12345"
