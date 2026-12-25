"""USB relay with a CH340 chip (LCUS-1 type): four bytes switch it on or off."""
import time

ON, OFF = b"\xa0\x01\x01\xa2", b"\xa0\x01\x00\xa1"
OFF_TRIES = 3


class RelayError(Exception):
    """The message is shown to the operator."""


class SerialRelay:
    def __init__(self, port, open_port=None, sleep=time.sleep):
        self.port, self._open, self._sleep = port, open_port or self._serial, sleep

    def _serial(self):
        import serial
        return serial.Serial(self.port, 9600, timeout=1, write_timeout=1)

    def pulse(self, seconds):
        # opened for each ring, so a relay that was unplugged and put back works again
        try:
            port = self._open()
        except (OSError, ValueError) as e:
            raise RelayError(f"Không mở được rơ-le ở {self.port}. Kiểm tra dây USB.") from e
        try:
            self._send(port, ON)
            self._sleep(seconds)
        except OSError as e:
            raise RelayError(f"Rơ-le ở {self.port} không nhận lệnh. Kiểm tra dây USB.") from e
        finally:
            self.off(port)

    def off(self, port=None):
        """The relay stays on until told otherwise, so try more than once."""
        for i in range(OFF_TRIES):
            try:
                port = port or self._open()
                self._send(port, OFF)
                return
            except (OSError, ValueError) as e:
                error = e
                if i < OFF_TRIES - 1:
                    self._sleep(0.3)
            finally:
                if port:
                    try:
                        port.close()
                    except OSError:
                        pass
                port = None
        raise RelayError(f"Không tắt được rơ-le ở {self.port}. Nếu chuông còn kêu, rút dây USB của rơ-le.") from error

    @staticmethod
    def _send(port, data):
        port.write(data)
        port.flush()


class FakeRelay:
    def pulse(self, seconds):
        print(f"[giả lập] chuông kêu {seconds:g} giây", flush=True)
        time.sleep(seconds)

    def off(self):
        pass


def ports():
    from serial.tools import list_ports
    return [(p.device, p.description) for p in list_ports.comports()]
