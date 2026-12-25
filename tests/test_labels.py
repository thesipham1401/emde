import json
import threading
import urllib.error
import urllib.request

import numpy as np
import pytest

from plate_samples import extract, labels
from plate_samples.__main__ import main


def row(event, k=1, **kw):
    kind = kw.get("loai", "co_xe")
    return {"tep": f"{kind}/{event}_{k}.jpg", "loai": kind, "su_kien": event, "nguon": "v",
            "thoi_diem": "2026-12-26T08:00:00", **kw}


@pytest.fixture
def out(tmp_path):
    rows = [row("a", 1, bien_so_phieu="51C-111.11"), row("a", 2, bien_so_phieu="51C-111.11"),
            row("b", bien_so_phieu="51C-222.22"), row("c"), row("d", bien_so_phieu="51C-444.44"), row("e"),
            row("f", loai="nghi_trong"), row("g", loai="nghi_trong")]
    for r in rows:
        extract.save_jpeg(tmp_path / r["tep"], np.full((90, 160, 3), 50, np.uint8))
    extract.write_list(tmp_path, rows)
    return tmp_path


class FakeReader:
    texts = {"a_1": "51C11111", "a_2": "51C11111", "b_1": "51C22228", "c_1": "51C33333", "f_1": "51C66666"}

    def __init__(self):
        self.seen = []

    def read_file(self, path):
        self.seen.append(path.stem)
        t = self.texts.get(path.stem, "")
        return t, .95 if t else 0.0, (10, 20, 30, 15) if t else None


def by_event(out):
    return {r["su_kien"]: r for r in extract.read_list(out)}


def test_machine_reading_goes_next_to_the_ticket(out):
    labels.pre_read(out, FakeReader())
    r = by_event(out)
    assert r["b"]["bien_so_may"] == "51C22228" and r["b"]["bien_so_phieu"] == "51C-222.22"
    assert r["b"]["khung"] == "10,20,30,15"
    assert all(x["bien_so"] == "" for x in r.values())


def test_reading_again_only_does_new_pictures(out):
    labels.pre_read(out, FakeReader())
    again = FakeReader()
    labels.pre_read(out, again)
    assert again.seen == []


def test_events_are_sorted_by_what_the_two_sources_say(out):
    labels.pre_read(out, FakeReader())
    state = {e["id"]: e["state"] for e in labels.events(out)}
    assert state == {"a": "khop", "b": "khac", "c": "chi_may", "d": "chi_phieu", "e": "khong_co", "f": "chi_may"}
    # g looks empty and has no plate: nothing to label


def test_label_is_given_to_every_picture_of_the_truck(out):
    labels.save(out, "a", "51c-111.11", "nguoi")
    a = [r for r in extract.read_list(out) if r["su_kien"] == "a"]
    assert [(r["bien_so"], r["cach_gan"]) for r in a] == [("51C11111", "nguoi")] * 2


def test_accept_agreeing_ones_marks_them_as_automatic_and_leaves_the_rest(out):
    labels.pre_read(out, FakeReader())
    assert labels.accept_agreeing(out) == 1
    r = by_event(out)
    assert (r["a"]["bien_so"], r["a"]["cach_gan"]) == ("51C11111", "tu_dong")
    assert [k for k, v in r.items() if v["bien_so"]] == ["a"]


def test_a_person_s_label_is_not_replaced_by_the_automatic_one(out):
    labels.pre_read(out, FakeReader())
    labels.save(out, "a", "51C99999", "nguoi")
    assert labels.accept_agreeing(out) == 0
    assert by_event(out)["a"]["bien_so"] == "51C99999"


def test_list_saved_by_vietnamese_excel_is_still_read(out):
    p = out / "danh_sach.csv"
    p.write_text(p.read_text(encoding="utf-8-sig").replace(",", ";"), encoding="utf-8-sig")
    assert by_event(out)["b"]["bien_so_phieu"] == "51C-222.22"


# --- the web page ---

@pytest.fixture
def server(out):
    labels.pre_read(out, FakeReader())
    s = labels.make_server(out, 0)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    yield f"http://127.0.0.1:{s.server_address[1]}"
    s.shutdown()
    s.server_close()


def call(url, body=None, **headers):
    data = json.dumps(body).encode() if body is not None else None
    if data:
        headers = {"Content-Type": "application/json", **headers}
    try:
        with urllib.request.urlopen(urllib.request.Request(url, data, headers), timeout=5) as r:
            return r.status, r.read()
    except urllib.error.HTTPError as e:
        return e.code, e.read()


def test_page_and_list(server):
    assert b"<html" in call(server + "/")[1]
    code, body = call(server + "/api/events")
    assert code == 200 and len(json.loads(body)) == 6


def test_label_from_the_page_reaches_the_file(server, out):
    assert call(server + "/api/label", {"id": "c", "plate": "51C-333.33"})[0] == 200
    assert by_event(out)["c"]["bien_so"] == "51C33333"


def test_unreadable_and_no_truck(server, out):
    call(server + "/api/label", {"id": "c", "plate": "KHONG_DOC_DUOC"})
    assert by_event(out)["c"]["bien_so"] == "KHONG_DOC_DUOC"


def test_label_can_be_taken_back(server, out):
    call(server + "/api/label", {"id": "c", "plate": "51C33333"})
    call(server + "/api/label", {"id": "c", "plate": ""})
    assert (by_event(out)["c"]["bien_so"], by_event(out)["c"]["cach_gan"]) == ("", "")


def test_picture_is_served_but_nothing_else_is(server, out):
    code, body = call(server + "/anh/co_xe/c_1.jpg")
    assert code == 200 and body[:2] == b"\xff\xd8"
    assert call(server + "/anh/danh_sach.csv")[0] == 404
    assert call(server + "/anh/../../../Windows/win.ini")[0] == 404


def test_other_web_sites_cannot_write(server, out):
    assert call(server + "/api/label", {"id": "c", "plate": "X"}, Origin="http://evil.example")[0] == 403
    assert call(server + "/api/events", Host="evil.example")[0] == 403
    assert by_event(out)["c"]["bien_so"] == ""


def test_locked_list_is_told_to_the_person(server, monkeypatch):
    def locked(*a):
        raise PermissionError
    monkeypatch.setattr(extract, "_write_csv", locked)
    code, body = call(server + "/api/label", {"id": "c", "plate": "51C33333"})
    assert code == 409 and "Excel" in body.decode()


def test_command_line_without_samples(tmp_path, capsys):
    assert main(["dan-nhan", "--ra", str(tmp_path)]) == 1
    assert main(["doc-bien", "--ra", str(tmp_path)]) == 1
    assert "chưa có ảnh mẫu" in capsys.readouterr().err


def test_an_unsure_reading_that_is_no_plate_is_not_offered(out):
    class Noise(FakeReader):
        def read(self, *a):
            raise AssertionError

        def read_file(self, path):
            return ("1114", .14, (1, 2, 3, 4)) if path.stem in ("c_1", "d_1") else ("", 0.0, None)
    labels.pre_read(out, Noise())
    got = {e["id"]: (e["state"], e["machine"]) for e in labels.events(out)}
    assert got["c"] == ("khong_co", "") and got["d"] == ("chi_phieu", "")
