import json
import os
import subprocess
import sys
from types import SimpleNamespace

import pytest

from gate_bell import __main__ as cli
from gate_bell import tailscale


def test_needs_a_relay_or_simulation():
    with pytest.raises(SystemExit):
        cli.main([])
    with pytest.raises(SystemExit):
        cli.main(["--com", "COM5", "--gia-lap"])


def test_ring_time_is_kept_short():
    for bad in ("0", "-1", "60", "nan"):
        with pytest.raises(SystemExit):
            cli.main(["--gia-lap", "--giay", bad])


def test_lists_ports_with_their_names(capsys, monkeypatch):
    monkeypatch.setattr(cli, "ports", lambda: [("COM3", "USB-SERIAL CH340 (COM3)")])
    assert cli.main(["--liet-ke"]) == 0
    assert "COM3" in capsys.readouterr().out


def test_name_from_tailscale(monkeypatch):
    out = json.dumps({"Node": {"ComputedName": "dt-an"}, "UserProfile": {"DisplayName": "An"}})
    monkeypatch.setattr(subprocess, "run", lambda *a, **k: SimpleNamespace(returncode=0, stdout=out))
    assert tailscale.who("100.1.2.3", 5000) == "An (dt-an)"


@pytest.mark.parametrize("result", [FileNotFoundError(), subprocess.TimeoutExpired("x", 2),
                                    SimpleNamespace(returncode=1, stdout=""),
                                    SimpleNamespace(returncode=0, stdout="null")])
def test_name_falls_back_to_the_address(monkeypatch, result):
    def run(*a, **k):
        if isinstance(result, Exception):
            raise result
        return result

    monkeypatch.setattr(subprocess, "run", run)
    assert tailscale.who("100.1.2.3", 5000) == "100.1.2.3"


def test_vietnamese_output_survives_an_old_windows_code_page():
    # a task started by Windows has no console and falls back to this encoding
    env = {**os.environ, "PYTHONIOENCODING": "cp1252", "PYTHONUTF8": "0"}
    r = subprocess.run([sys.executable, "-m", "gate_bell", "--help"], env=env, capture_output=True)
    assert r.returncode == 0, r.stderr.decode("cp1252", "replace")
