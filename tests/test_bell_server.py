import http.client
import json
import threading

import pytest

from gate_bell.bell import Bell
from gate_bell.relay import RelayError
from gate_bell.server import allowed_host, allowed_peer, make_server, namer


class Relay:
    def __init__(self):
        self.pulses, self.error = [], None

    def pulse(self, seconds):
        if self.error:
            raise self.error
        self.pulses.append(seconds)


@pytest.fixture
def site(tmp_path):
    relay = Relay()
    bell = Bell(relay, 1.5, 5, tmp_path / "log.csv")
    server = make_server(bell, 0, simulated=True, host="127.0.0.1")
    threading.Thread(target=server.serve_forever, args=(0.05,), daemon=True).start()
    server.relay = relay
    yield server
    server.shutdown()
    server.server_close()


def ask(site, method, path, body=None, headers=None):
    c = http.client.HTTPConnection("127.0.0.1", site.server_address[1], timeout=5)
    c.request(method, path, body, headers or {})
    r = c.getresponse()
    data = r.read().decode()
    c.close()
    return r.status, (json.loads(data) if "json" in r.getheader("Content-Type", "") else data)


def press(site, late=0.0, **headers):
    now = ask(site, "GET", "/trang-thai")[1]["now"]
    return ask(site, "POST", "/bam", json.dumps({"luc": now - late}), {"X-Chuong": "1", **headers})


def test_page_has_the_button(site):
    status, page = ask(site, "GET", "/")
    assert status == 200 and "Cho xe ra" in page


def test_press_rings_and_says_when(site):
    status, answer = press(site)
    assert status == 200 and answer["last"] and answer["last_by"] == "máy trạm"
    assert site.relay.pulses == [1.5]


def test_opening_a_link_never_rings(site):
    assert ask(site, "GET", "/bam")[0] == 404
    assert site.relay.pulses == []


def test_press_from_another_website_is_refused(site):
    now = ask(site, "GET", "/trang-thai")[1]["now"]
    assert ask(site, "POST", "/bam", json.dumps({"luc": now}))[0] == 403
    assert press(site, Host="evil.example.com")[0] == 403
    assert site.relay.pulses == []


def test_press_held_up_by_a_bad_network_does_not_ring_late(site):
    status, answer = press(site, late=20)
    assert status == 409 and "trễ" in answer["error"]
    assert site.relay.pulses == []


@pytest.mark.parametrize("body", ["", "{}", "[]", '{"luc": NaN}', '{"luc": "x"}', '{"luc": true}', "\xff"])
def test_broken_press_does_not_ring(site, body):
    assert ask(site, "POST", "/bam", body.encode("latin-1"), {"X-Chuong": "1"})[0] in (400, 409)
    assert site.relay.pulses == []


def test_press_too_soon_and_relay_failure_have_their_own_answers(site):
    site.relay.error = RelayError("không thấy rơ-le")
    status, answer = press(site)
    assert status == 502 and answer["error"] == "không thấy rơ-le"
    site.relay.error = None
    assert press(site)[0] == 200
    assert press(site)[0] == 429


def test_only_tailscale_and_this_computer_get_in():
    for ip in ("127.0.0.1", "100.101.2.3", "fd7a:115c:a1e0::1"):
        assert allowed_peer(ip)
    for ip in ("192.168.1.20", "8.8.8.8", "100.128.0.1", "100.63.255.255"):
        assert not allowed_peer(ip)


def test_host_names():
    for h in ("tram-can:8080", "tram-can.tail1234.ts.net:8080", "100.101.2.3:8080", "localhost:8080"):
        assert allowed_host(h)
    for h in ("evil.example.com", "ts.net.evil.com:8080", "", None, "8.8.8.8:8080"):
        assert not allowed_host(h)


def test_refused_peer_gets_nothing(site, monkeypatch):
    monkeypatch.setattr("gate_bell.server.allowed_peer", lambda ip: False)
    assert ask(site, "GET", "/")[0] == 403


def test_second_copy_on_the_same_port_does_not_start(site, tmp_path):
    with pytest.raises(OSError):
        make_server(Bell(Relay(), 1, 5, tmp_path / "l"), site.server_address[1], True, host="127.0.0.1")


def test_name_is_asked_once_for_each_device():
    asked = []

    def who(ip, port):
        asked.append(ip)
        return "An (dt-an)"

    name = namer(who)
    assert [name("100.1.2.3", 1), name("100.1.2.3", 2)] == ["An (dt-an)"] * 2
    assert asked == ["100.1.2.3"]


def test_unknown_name_is_asked_again():
    answers = ["100.1.2.3", "An (dt-an)"]
    name = namer(lambda ip, port: answers.pop(0))
    assert [name("100.1.2.3", 1), name("100.1.2.3", 2)] == ["100.1.2.3", "An (dt-an)"]
