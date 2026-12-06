from __future__ import annotations

import pytest

from pricetrack.adapters.base import BlockedError, NotFoundError
from pricetrack.fetch.http import HttpSession


class FakeResponse:
    def __init__(self, status_code=200, payload=None, text="ok"):
        self.status_code = status_code
        self._payload = payload
        self.text = text

    def json(self):
        if self._payload is None:
            raise ValueError("không phải JSON")
        return self._payload


class FakeCurl:
    def __init__(self, response):
        self.response = response
        self.calls = []

    def get(self, url, params=None, headers=None):
        self.calls.append((url, params, headers))
        return self.response

    def close(self):
        self.closed = True


def test_get_json_returns_payload():
    curl = FakeCurl(FakeResponse(payload={"price": 100}))
    assert HttpSession(session=curl).get_json("https://x.test/api") == {"price": 100}


def test_get_json_passes_params():
    curl = FakeCurl(FakeResponse(payload={}))
    HttpSession(session=curl).get_json("https://x.test/api", params={"spid": "1"})
    assert curl.calls[0][1] == {"spid": "1"}


@pytest.mark.parametrize("status", [403, 429, 503])
def test_blocked_statuses_raise_blocked_error(status):
    curl = FakeCurl(FakeResponse(status_code=status))
    with pytest.raises(BlockedError) as info:
        HttpSession(session=curl).get_json("https://x.test/api")
    assert str(status) in str(info.value)
    assert info.value.status == status


@pytest.mark.parametrize("status", [404, 410])
def test_not_found_statuses_raise_not_found_error(status):
    # 404/410: sản phẩm không còn tồn tại, không phải bị chặn. Không được bắt
    # nhầm là BlockedError vì đó là tín hiệu để giai đoạn 3 bật trình duyệt —
    # bật trình duyệt cho một SKU đã xoá thì chạy mãi không dừng.
    curl = FakeCurl(FakeResponse(status_code=status))
    with pytest.raises(NotFoundError):
        HttpSession(session=curl).get_json("https://x.test/api")


def test_non_json_body_raises_blocked_error():
    # Trang captcha trả HTTP 200 kèm HTML, không phải JSON.
    curl = FakeCurl(FakeResponse(payload=None, text="<html>captcha</html>"))
    with pytest.raises(BlockedError):
        HttpSession(session=curl).get_json("https://x.test/api")


def test_other_error_status_raises_blocked_error():
    curl = FakeCurl(FakeResponse(status_code=500))
    with pytest.raises(BlockedError) as info:
        HttpSession(session=curl).get_json("https://x.test/api")
    assert info.value.status == 500


def test_close_delegates():
    curl = FakeCurl(FakeResponse(payload={}))
    HttpSession(session=curl).close()
    assert curl.closed is True
