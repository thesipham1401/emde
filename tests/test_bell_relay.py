import pytest

from gate_bell.relay import RelayError, SerialRelay

ON, OFF = b"\xa0\x01\x01\xa2", b"\xa0\x01\x00\xa1"


class Port:
    """Stands in for the USB relay: records the bytes, can be unplugged."""

    def __init__(self, log, fail_on=()):
        self.log, self.fail_on = log, fail_on

    def write(self, data):
        if data in self.fail_on:
            raise OSError("unplugged")
        self.log.append(data)

    def flush(self):
        pass

    def close(self):
        self.log.append("close")


def test_pulse_switches_on_then_off_and_frees_the_port():
    log = []
    SerialRelay("COM5", open_port=lambda: Port(log), sleep=lambda s: log.append(s)).pulse(1.5)
    assert log == [ON, 1.5, OFF, "close"]


def test_missing_relay_is_reported_with_its_port():
    def nothing():
        raise OSError("no such port")

    with pytest.raises(RelayError, match="COM5"):
        SerialRelay("COM5", open_port=nothing, sleep=lambda s: None).pulse(1)


def test_off_is_sent_again_on_a_fresh_port_when_the_first_one_dies():
    log = []
    ports = [Port(log, fail_on=[OFF]), Port(log)]
    SerialRelay("COM5", open_port=lambda: ports.pop(0), sleep=lambda s: None).pulse(1)
    assert log[-2:] == [OFF, "close"]


def test_bell_that_cannot_be_switched_off_is_called_out():
    relay = SerialRelay("COM5", open_port=lambda: Port([], fail_on=[OFF]), sleep=lambda s: None)
    with pytest.raises(RelayError, match="còn kêu"):
        relay.pulse(1)


def test_off_is_sent_even_when_switching_on_fails_half_way():
    log = []
    ports = [Port(log, fail_on=[ON]), Port(log)]
    with pytest.raises(RelayError):
        SerialRelay("COM5", open_port=lambda: ports.pop(0), sleep=lambda s: None).pulse(1)
    assert OFF in log


def test_off_alone_silences_a_bell_left_on_by_a_crash():
    log = []
    SerialRelay("COM5", open_port=lambda: Port(log), sleep=lambda s: None).off()
    assert log == [OFF, "close"]
