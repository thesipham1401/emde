#!/usr/bin/env python3
"""test_checker.py - tools/check_config.py (R5-1): a passing and a failing fixture per rule and per source (ARXML, snapshot
registers, wire), the layer naming, --reveal, the exit code and "not measured". Hermetic: the ARXML is the reference fixture
(tests/config/aurix/Mcal.arxml, variant set aurix-1) and the snapshot is built in code from the generator's own numbers
(the same arithmetic the QSPI model applies), then one field is mutated. No build. Run:
    python tests/test_checker.py
"""
import contextlib
import copy
import io
import json
import os
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import check_config as cc  # noqa: E402
import gen_config  # noqa: E402
import traffic  # noqa: E402
from variants import load_set, pin_by_name, spi_module  # noqa: E402

ARXML = os.path.join(ROOT, "tests", "config", "aurix", "Mcal.arxml")
VS = load_set("aurix-1")
BASE_MODULES = gen_config.read_arxml(ARXML)
TCAN, PAIR, CDEV = "TCAN2451", "L9966 A/B", "L9966 C"


def make_snapshot(vs, modules):
    """What a correct driver leaves behind: ECON/BACON from the generator's HwTiming/HwDelays, a frame per device."""
    g = cc._Capture("aurix", "", "", vs=vs)
    g.gen_spi(modules["Spi"])
    assert not g.errors, g.errors
    cap, f = g.cap, g.spi_clock_hz
    by_id = {c["id"]: c for c in cap["channels"]}
    regs = {"GLOBALCON": {"raw": 0x01000000, "fields": {"TQ": 0, "EN": 1, "MS": 0}},
            "PISEL": {"raw": vs["mcu"]["pins"]["miso"]["select"], "fields": {"MRIS": vs["mcu"]["pins"]["miso"]["select"]}},
            "SSOC": {"raw": 0, "fields": {"AOL": 0, "OEN": 7}}}
    for n in range(8):
        regs["ECON%d" % n] = {"raw": 0, "fields": {"Q": 0, "A": 0, "B": 0, "C": 0, "CPH": 0, "CPOL": 0, "BE": 0}}
    lines = []
    for i, d in enumerate(cap["devices"]):
        t, dl = d["timing"], d["delays"]
        regs["ECON%d" % (d["cs"] & 7)] = {"raw": 0x1000 + d["cs"], "fields": {
            "Q": t & 0x3F, "A": (t >> 6) & 3, "B": (t >> 8) & 3, "C": (t >> 10) & 3, "CPH": 1 - d["cpha"], "CPOL": d["cpol"], "BE": 0}}
        job = next(j for j in cap["jobs"] if j["dev"] == i)
        chans = [by_id[k] for k in job["chans"]]
        bits = chans[0]["width"]
        unit = ((t & 0x3F) + 1) * 1e9 / f
        lead, trail, idle = ((dl >> 10) & 7), ((dl >> 16) & 7), ((dl >> 4) & 7)
        lsb = int(any(c["lsb"] for c in chans))
        lines.append({"cs": d["cs"],
                      "bacon": {"raw": 1, "fields": {"LAST": 1, "IDLE": idle, "LEAD": lead, "TRAIL": trail, "MSB": 1 - lsb, "BYTE": 0, "DL": bits - 1, "CS": d["cs"]}},
                      "frame": {"sclkHz": d["hz"], "leadNs": round((lead + 1) * unit), "trailNs": round((trail + 1) * unit),
                                "idleNs": round((idle + 1) * unit), "cpol": d["cpol"], "cpha": d["cpha"], "lsbFirst": lsb, "bits": bits,
                                "windowBits": cc.window_options(chans)[0], "windows": 2, "csInFunction": 1}})
    # Spi_SetAsyncMode(SPI_INTERRUPT_MODE) as the generator's DmaEnable / IrqPriority / channels say it routes the requests
    en, tx, rx = cap["dma"]
    mod, prio = spi_module(vs["mcu"]), cap["irq"]
    src = {"QSPI%d%s" % (m, k): src_node(0, 0, 0) for m in range(4) for k in ("TX", "RX", "PT", "ERR")}
    src.update({"DMACH%d" % c: src_node(0, 0, 0) for c in range(16)})
    if en:
        src["QSPI%dTX" % mod], src["QSPI%dRX" % mod], src["DMACH%d" % rx] = src_node(tx, 1, 1), src_node(rx, 1, 1), src_node(prio, 1, 0)
    else:
        src["QSPI%dRX" % mod] = src_node(prio, 1, 0)
    regs["GLOBALCON1"] = {"raw": 3 if en else 2, "fields": {"TXEN": int(bool(en)), "RXEN": 1, "PT1EN": 0, "ERREN": 0}}
    return {"format": 1, "variant": vs["name"], "build": "ref", "module": spi_module(vs["mcu"]), "moduleOk": 1,
            "benchModule": spi_module(vs["mcu"]), "benchMisoSelect": vs["mcu"]["pins"]["miso"]["select"], "fQspiHz": f,
            "asyncMode": "interrupt", "asyncModeResult": 0,
            "sequences": [{"id": 0, "result": 0}], "regs": regs, "src": src, "lines": lines}


def src_node(srpn, sre, tos):
    return {"raw": srpn | sre << 10 | tos << 11, "fields": {"SRPN": srpn, "SRE": sre, "TOS": tos, "SRR": 0}}


BASE_SNAP = make_snapshot(VS, BASE_MODULES)


def modules():
    return copy.deepcopy(BASE_MODULES)


def snapshot():
    return copy.deepcopy(BASE_SNAP)


def device(mods, name):
    return next(c for c in gen_config.walk(mods["Spi"], "SpiExternalDevice") if c.name == name)


def channel(mods, name):
    return next(c for c in gen_config.walk(mods["Spi"], "SpiChannel") if c.name == name)


def line(snap, cs):
    return next(l for l in snap["lines"] if l["cs"] == cs)


def run(mods=None, snap=None, **kw):
    return cc.check({"vs": VS, "arxml": mods, "snapshot": snap, "image": None, **kw})


def get(F, device_label, area, title):
    return [f for f in F if f.device == device_label and f.area == area and title in f.title]


def errors(F):
    return [f for f in F if f.severity == "error"]


class Reference(unittest.TestCase):
    def test_clean_on_the_reference(self):
        F = run(modules(), snapshot())
        self.assertEqual([f.title for f in errors(F)], [])
        self.assertEqual(cc.count(F)[0], 0)

    def test_every_rule_runs_for_every_device(self):
        F = run(modules(), snapshot())
        for dev in (TCAN, PAIR, CDEV):
            for area, title in (("Frame", "SPI mode"), ("Frame", "bit order"), ("Frame", "channel width"), ("Frame", "window"),
                                ("Timing", "SCLK maximum"), ("Timing", "lead"), ("Timing", "trail"), ("Timing", "idle"), ("Wiring", "chip-select"),
                                ("Sources", "SPI mode")):
                self.assertEqual(len(get(F, dev, area, title)), 1, (dev, area, title))
                self.assertEqual(get(F, dev, area, title)[0].severity in ("ok", "warning"), True)
        self.assertEqual(len(get(F, "Board", "Pins", "SPI module")), 1)
        self.assertEqual(len(get(F, "Board", "Clock", "clock")), 1)

    def test_sources_alone_are_checked_alone(self):
        self.assertEqual(errors(run(modules(), None)), [])
        self.assertEqual(errors(run(None, snapshot())), [])


class FrameRules(unittest.TestCase):
    def test_mode_in_each_source(self):
        m = modules()
        device(m, "L9966C").params["SpiDataShiftEdge"] = ["TRAILING"]
        f = get(run(m, None), CDEV, "Frame", "SPI mode")[0]
        self.assertEqual((f.severity, f.layer), ("error", "configuration"))
        s = snapshot()
        s["regs"]["ECON2"]["fields"]["CPH"] = 1   # the L9966 needs CPHA 1, which is CPH 0
        F = run(modules(), s)
        f = get(F, CDEV, "Frame", "SPI mode")[0]
        self.assertEqual((f.severity, f.layer), ("error", "the driver wrote ECON.CPH"))
        self.assertEqual([r.status for r in f.rows], ["ok", "bad", "ok"])
        s = snapshot()
        line(s, 2)["frame"]["cpha"] = 0
        f = get(run(modules(), s), CDEV, "Frame", "SPI mode")[0]
        self.assertEqual(f.layer, "the driver sent this frame")
        self.assertEqual([r.status for r in f.rows], ["ok", "ok", "bad"])

    def test_cpol(self):
        m = modules()
        device(m, "Tcan").params["SpiShiftClockIdleLevel"] = ["HIGH"]
        self.assertEqual(get(run(m, None), TCAN, "Frame", "SPI mode")[0].severity, "error")

    def test_bit_order(self):
        m = modules()
        channel(m, "L9966Frame").params["SpiTransferStart"] = ["LSB"]
        self.assertEqual(get(run(m, None), PAIR, "Frame", "bit order")[0].layer, "configuration")
        s = snapshot()
        line(s, 1)["bacon"]["fields"]["MSB"] = 0
        self.assertEqual(get(run(None, s), PAIR, "Frame", "bit order")[0].layer, "the driver wrote BACON.MSB")
        s = snapshot()
        line(s, 1)["frame"]["lsbFirst"] = 1
        self.assertEqual(get(run(None, s), PAIR, "Frame", "bit order")[0].layer, "the driver sent this frame")

    def test_channel_width_is_a_multiple_of_the_chips_field(self):
        m = modules()
        ch = channel(m, "L9966Frame")
        ch.params["SpiDataWidth"] = ["24"]   # 24 bits: not a multiple of the L9966's 16-bit words
        F = run(m, None)
        self.assertEqual(get(F, PAIR, "Frame", "channel width")[0].severity, "error")
        s = snapshot()
        line(s, 1)["bacon"]["fields"]["DL"] = 23
        self.assertEqual(get(run(None, s), PAIR, "Frame", "channel width")[0].layer, "the driver wrote BACON.DL")

    def test_window_per_job(self):
        m = modules()
        channel(m, "TcanWide").params["SpiDataWidth"] = ["32"]   # a 32-bit window: neither 16 nor 24
        f = get(run(m, None), TCAN, "Frame", "window")[0]
        self.assertEqual((f.severity, f.layer), ("error", "configuration"))
        self.assertEqual(get(run(m, None), TCAN, "Frame", "channel width")[0].severity, "ok")   # 32 is whole bytes
        s = snapshot()
        line(s, 1)["frame"]["windowBits"] = 16   # an L9966 window of 16 bits
        f = get(run(None, s), PAIR, "Frame", "window")[0]
        self.assertEqual((f.severity, f.layer), ("error", "the driver sent this frame"))

    def test_the_burst_job_is_a_window_of_n_words(self):
        F = run(modules(), None)
        row = get(F, PAIR, "Frame", "window")[0].rows[0]
        self.assertIn("PairBurstJob", row.text)
        self.assertEqual(row.status, "ok")


class TimingRules(unittest.TestCase):
    def test_sclk_maximum(self):
        m = modules()
        device(m, "Tcan").params["SpiBaudrate"] = ["6000000"]
        f = get(run(m, None), TCAN, "Timing", "SCLK")[0]
        self.assertEqual((f.severity, f.layer), ("error", "configuration"))
        s = snapshot()
        line(s, 0)["frame"]["sclkHz"] = 6000000
        f = get(run(None, s), TCAN, "Timing", "SCLK")[0]
        self.assertEqual((f.severity, f.layer), ("error", "the driver sent this frame"))
        s = snapshot()
        s["regs"]["ECON0"]["fields"]["Q"] = 0   # 100 MHz / (1 * 26)... no: Q 0, A+B+C+1 = 2 gives 50 MHz
        f = get(run(None, s), TCAN, "Timing", "SCLK")[0]
        self.assertEqual((f.severity, f.layer), ("error", "the driver wrote ECON.Q/A/B/C"))

    def test_a_value_at_the_limit_passes_and_just_past_it_fails(self):
        m = modules()
        device(m, "Tcan").params["SpiBaudrate"] = ["4000000"]   # exactly the 4 MHz limit
        self.assertEqual(get(run(m, None), TCAN, "Timing", "SCLK maximum")[0].severity, "ok")
        s = snapshot()
        line(s, 0)["bacon"]["fields"]["LEAD"] = 1   # 100 ns = the minimum
        self.assertEqual(get(run(None, s), TCAN, "Timing", "lead")[0].severity, "ok")
        self.assertEqual(cc.judge_max(4000000, 4000000), "ok")
        self.assertEqual(cc.judge_max(4000001, 4000000), "bad")
        self.assertEqual(cc.judge_min(100, 100), "ok")
        self.assertEqual(cc.judge_min(99, 100), "bad")

    def test_cs_times(self):
        m = modules()
        device(m, "Tcan").params["SpiLabTimeCs2ClkNs"] = ["10"]   # the generator keeps at least one 50 ns unit: below the 100 ns
        f = get(run(m, None), TCAN, "Timing", "lead")[0]
        self.assertEqual((f.severity, f.layer), ("error", "configuration"))
        m = modules()
        device(m, "L9966Pair").params["SpiLabTimeCsIdleNs"] = ["100"]
        self.assertEqual(get(run(m, None), PAIR, "Timing", "idle")[0].severity, "error")
        m = modules()
        device(m, "Tcan").params["SpiTimeClk2Cs"] = ["0.00000002"]
        self.assertEqual(get(run(m, None), TCAN, "Timing", "trail")[0].severity, "error")
        # the Tcan needs 100 ns lead and trail, the L9966 400 ns idle: one unit (50 ns) is too short for each
        for key, field, bad_ns, label, cs in (("lead", "LEAD", 50, TCAN, 0), ("trail", "TRAIL", 50, TCAN, 0), ("idle", "IDLE", 50, PAIR, 1)):
            s = snapshot()
            line(s, cs)["frame"][key + "Ns"] = bad_ns
            f = get(run(None, s), label, "Timing", key)[0]
            self.assertEqual((f.severity, f.layer), ("error", "the driver sent this frame"), key)
            s = snapshot()
            line(s, cs)["bacon"]["fields"][field] = 0
            f = get(run(None, s), label, "Timing", key)[0]
            self.assertEqual((f.severity, f.layer), ("error", "the driver wrote BACON." + field), key)

    def test_idle_on_the_wire_includes_other_traffic(self):
        s = snapshot()
        line(s, 2)["frame"]["idleNs"] = 32450   # far above the unit's own IDLE: fine
        self.assertEqual(get(run(None, s), CDEV, "Timing", "idle")[0].severity, "ok")
        self.assertEqual(get(run(modules(), s), CDEV, "Sources", "idle")[0].severity, "ok")


class WiringRules(unittest.TestCase):
    def test_cs_line_per_the_board(self):
        m = modules()
        device(m, "Tcan").params["SpiCsIdentifier"] = ["CS5"]
        f = get(run(m, None), TCAN, "Wiring", "chip-select")[0]
        self.assertEqual((f.severity, f.layer), ("error", "configuration"))
        self.assertEqual(get(run(modules(), None), TCAN, "Wiring", "chip-select")[0].severity, "ok")

    def test_driver_on_another_line(self):
        s = snapshot()
        line(s, 0)["cs"] = 4   # frames and BACON on CS4, none on CS0
        F = run(modules(), s)
        self.assertTrue(get(F, TCAN, "Wiring", "no BACONENTRY") and get(F, TCAN, "Wiring", "no frame"))
        self.assertTrue(get(F, "Board", "Wiring", "traffic on CS4"))

    def test_device_missing(self):
        m = modules()
        drv = gen_config.walk(m["Spi"], "SpiDriver")[0]
        drv.subs = [c for c in drv.subs if c.name != "L9966C"]
        d = [c for c in drv.subs if c.definition == "SpiJob"]
        drv.subs = [c for c in drv.subs if not (c.definition == "SpiJob" and c.name == "CJob")]
        for c in drv.subs:
            if c.definition == "SpiSequence":
                c.refs["SpiJobAssignment"] = [r for r in c.refs["SpiJobAssignment"] if not r.endswith("/CJob")]
        F = run(m, None)
        self.assertTrue(get(F, CDEV, "Wiring", "not configured") or get(F, "Board", "Configuration", ""))

    def test_no_frame_and_no_bacon(self):
        s = snapshot()
        line(s, 1)["frame"] = None
        f = get(run(modules(), s), PAIR, "Wiring", "no frame")[0]
        self.assertEqual((f.severity, f.rows[-1].status), ("error", "nm"))
        s = snapshot()
        line(s, 1)["bacon"] = None
        self.assertEqual(get(run(modules(), s), PAIR, "Wiring", "no BACONENTRY")[0].severity, "error")


class PinsAndClock(unittest.TestCase):
    def test_pin_rule_from_step_8(self):
        m = modules()
        pid = pin_by_name("aurix", VS["mcu"]["pins"]["sclk"]["pin"])
        pin = next(c for c in gen_config.walk(m["Port"], "PortPin") if int(c.value("PortPinId"), 0) == pid)
        pin.params["PortPinInitialMode"] = ["PORT_PIN_MODE_DIO"]
        F = [f for f in run(m, None) if f.area == "Pins" and f.severity == "error"]
        self.assertTrue(F)
        self.assertEqual(F[0].layer, "configuration")
        self.assertIn("PortPinInitialMode", F[0].rows[0].text)

    def test_module_miso_and_clock_in_each_source(self):
        for param, area, title, snapkey in (("SpiLabModule", "Pins", "SPI module", "module"), ("SpiLabMisoSelect", "Pins", "MISO", None),
                                            ("SpiLabModuleClockHz", "Clock", "clock", "fQspiHz")):
            m = modules()
            drv = gen_config.walk(m["Spi"], "SpiDriver")[0]
            drv.params[param] = ["1" if param == "SpiLabModule" else "7" if param == "SpiLabMisoSelect" else "50000000"]
            f = get(run(m, None), "Board", area, title)[0]
            self.assertEqual((f.severity, f.layer), ("error", "configuration"), param)
        s = snapshot()
        s["module"] = 1
        self.assertEqual(get(run(None, s), "Board", "Pins", "SPI module")[0].layer, "the driver wrote Spi_Config.Module")
        s = snapshot()
        s["regs"]["PISEL"]["fields"]["MRIS"] = (s["regs"]["PISEL"]["fields"]["MRIS"] + 1) % 8
        self.assertEqual(get(run(None, s), "Board", "Pins", "MISO")[0].layer, "the driver wrote PISEL.MRIS")
        s = snapshot()
        s["fQspiHz"] = 50000000
        self.assertEqual(get(run(None, s), "Board", "Clock", "clock")[0].severity, "error")

    def test_a_module_the_chip_does_not_have_leaves_no_registers(self):
        s = snapshot()
        s["module"], s["moduleOk"], s["regs"] = 9, 0, None
        F = run(modules(), s)
        self.assertEqual(get(F, "Board", "Pins", "SPI module")[0].severity, "error")
        self.assertEqual(get(F, "Board", "Pins", "MISO")[0].rows[1].status, "nm")


class SourceRules(unittest.TestCase):
    def test_snapshot_registers_against_the_arxml(self):
        s = snapshot()
        s["regs"]["ECON1"]["fields"]["Q"] = 1   # Q 1: 100 MHz / (2 * 2) = 25 MHz instead of the configured 10 MHz
        F = run(modules(), s)
        f = get(F, PAIR, "Sources", "SCLK")[0]
        self.assertEqual(f.severity, "error")
        self.assertEqual([r.status for r in f.rows][:2], ["ok", "bad"])
        s = snapshot()
        line(s, 1)["bacon"]["fields"]["LEAD"] = 7   # a longer lead is allowed by the chip, but is not what was configured
        F = run(modules(), s)
        self.assertEqual(get(F, PAIR, "Timing", "lead")[0].severity, "ok")
        f = get(F, PAIR, "Sources", "lead")[0]
        self.assertEqual((f.severity, f.layer), ("error", "the driver wrote BACON.LEAD"))

    def test_wire_against_the_registers(self):
        s = snapshot()
        line(s, 0)["frame"]["sclkHz"] = line(s, 0)["frame"]["sclkHz"] // 2
        f = get(run(modules(), s), TCAN, "Sources", "SCLK")[0]
        self.assertEqual((f.severity, f.layer), ("error", "the driver sent this frame"))
        self.assertEqual([r.status for r in f.rows], ["ok", "ok", "bad"])

    def test_sclk_rounding_is_tolerated(self):
        s = snapshot()
        fr = line(s, 1)["frame"]
        half = round(1e9 / (2 * fr["sclkHz"]))
        fr["sclkHz"] = int(1e9 / (2 * (half + 0.4)))   # the wire's half period is rounded to whole ns
        self.assertEqual(get(run(modules(), s), PAIR, "Sources", "SCLK")[0].severity, "ok")

    def test_window_the_wire_sends_is_one_the_arxml_defines(self):
        s = snapshot()
        line(s, 0)["frame"]["windowBits"] = 40
        self.assertEqual(get(run(modules(), s), TCAN, "Sources", "window")[0].severity, "error")

    def test_snapshot_of_another_board_and_failed_sequences(self):
        s = snapshot()
        s["variant"] = "aurix-2"
        self.assertTrue(get(run(modules(), s), "Board", "Sources", "another variant"))
        s = snapshot()
        s["sequences"][0]["result"] = 1
        self.assertTrue(get(run(modules(), s), "Board", "Driver", "failed"))


class MoreCases(unittest.TestCase):
    def test_cs_8_or_more_uses_econ_n_and_7(self):
        m = modules()
        device(m, "Tcan").params["SpiCsIdentifier"] = ["CS8"]   # shares ECON0 (8 & 7)
        s = make_snapshot(VS, m)
        F = run(m, s)
        self.assertEqual(get(F, TCAN, "Wiring", "chip-select")[0].severity, "error")   # the board wires the chip to CS0
        f = get(F, TCAN, "Frame", "SPI mode")[0]
        self.assertEqual(f.severity, "ok")
        self.assertIn("ECON0 = ", f.rows[1].text)
        self.assertEqual(get(F, TCAN, "Sources", "SPI mode")[0].severity, "ok")

    def test_window_options_of_ib_and_eb_channels(self):
        self.assertEqual(cc.window_options([{"eb": True, "len": 4, "width": 16}]), [16, 32, 48, 64])
        self.assertEqual(cc.window_options([{"eb": False, "len": 2, "width": 8}]), [16])
        self.assertEqual(cc.window_options([{"eb": False, "len": 1, "width": 16}, {"eb": True, "len": 2, "width": 16}]), [32, 48])

    def test_an_eb_channel_that_can_only_send_a_wrong_window_fails(self):
        m = modules()
        ch = channel(m, "L9966Burst")
        ch.params["SpiDataWidth"] = ["8"]
        ch.params["SpiEbMaxLength"] = ["1"]   # a single 8-bit element: never a 32-bit or 16 * n window
        self.assertEqual(get(run(m, None), PAIR, "Frame", "window")[0].severity, "error")
        ch.params["SpiEbMaxLength"] = ["8"]   # 8, 16 ... 64 bits: a burst of 32 or more bits is possible
        self.assertEqual(get(run(m, None), PAIR, "Frame", "window")[0].severity, "ok")


class Robustness(unittest.TestCase):
    def test_generator_error_hides_the_expected_unit_and_is_one_finding(self):
        m = modules()
        device(m, "L9966C").params["SpiHwUnit"] = ["QSPI3"]
        F = run(m, None)
        self.assertEqual(len(errors(F)), 1)
        text = cc.render(F, False)
        self.assertIn("is not the SPI unit", text)
        self.assertIn("device rules skipped", text)
        self.assertNotIn("QSPI0", text)
        self.assertIn("QSPI0", cc.render(F, True))

    def test_wrong_spilab_module_names_the_root_cause_first_and_once(self):
        m = modules()
        gen_config.walk(m["Spi"], "SpiDriver")[0].params["SpiLabModule"] = ["1"]
        F = run(m, None)
        errs = errors(F)
        self.assertEqual([f.area for f in errs], ["Pins", "Configuration"])
        text = cc.render(F, False)
        self.assertNotIn("(QSPI1)", text)
        self.assertRegex(text, r"\(\+\d+ more\)")
        self.assertIn("QSPI1", cc.render(F, True))
        self.assertEqual(text.count("is not the SPI unit"), 1)

    def test_malformed_snapshots_are_findings_not_tracebacks(self):
        bad = []
        bad.append([])
        s = snapshot()
        del s["regs"]["ECON2"]
        bad.append(s)
        s = snapshot()
        del line(s, 1)["frame"]["cpha"]
        bad.append(s)
        s = snapshot()
        del s["regs"]["GLOBALCON"]
        bad.append(s)
        for s in bad:
            F = run(modules(), s)
            self.assertTrue(any(f.title.startswith("snapshot malformed") and f.severity == "error" for f in F), s if s == [] else "")

    def test_snapshot_only_names_no_cs_line_without_reveal(self):
        s = snapshot()
        line(s, 1)["frame"] = None
        F = run(None, s)
        text = cc.render(F, False)
        self.assertIn("no frame for the device", text)
        self.assertNotIn("CS1", text)
        self.assertIn("CS1", cc.render(F, True))

    def test_root_causes_come_before_the_per_device_cascade(self):
        s = snapshot()
        s["module"], s["moduleOk"], s["regs"] = 9, 0, None
        errs = errors(run(modules(), s))
        self.assertEqual(errs[0].area, "Pins")

    def test_snapshot_of_another_boards_wiring(self):
        s = snapshot()
        s["benchMisoSelect"] = (s["benchMisoSelect"] + 1) % 8
        F = run(modules(), s)
        self.assertTrue(get(F, "Board", "Sources", "another board's wiring"))
        s = snapshot()
        s["benchModule"] = (s["benchModule"] + 1) % 4
        self.assertTrue(get(run(modules(), s), "Board", "Sources", "another board's wiring"))


class NotMeasured(unittest.TestCase):
    def test_null_is_an_error_never_a_pass(self):
        for key in ("leadNs", "trailNs", "idleNs"):
            s = snapshot()
            line(s, 0)["frame"][key] = None
            F = run(None, s)
            f = get(F, TCAN, "Timing", key[:-2])[0]
            self.assertEqual((f.severity, f.rows[-1].status), ("error", "nm"), key)
        s = snapshot()
        fr = line(s, 2)["frame"]
        fr["csInFunction"], fr["leadNs"], fr["trailNs"], fr["idleNs"] = 0, None, None, None
        F = run(None, s)
        f = get(F, CDEV, "Timing", "lead")[0]
        self.assertEqual(f.severity, "error")
        self.assertIn("GPIO", f.rows[-1].note)

    def test_zero_sclk_is_not_measured(self):
        s = snapshot()
        line(s, 0)["frame"]["sclkHz"] = 0
        f = get(run(None, s), TCAN, "Timing", "SCLK")[0]
        self.assertEqual((f.severity, f.rows[-1].status), ("error", "nm"))


class Report(unittest.TestCase):
    def test_layer_in_the_report_and_reveal(self):
        s = snapshot()
        s["regs"]["ECON2"]["fields"]["CPH"] = 1   # the L9966 needs CPHA 1, which is CPH 0
        F = run(modules(), s)
        text = cc.render(F, False)
        self.assertIn("ERROR L9966 C  Frame  SPI mode", text)
        self.assertIn("MISMATCH: the driver wrote ECON.CPH", text)
        self.assertNotIn("expected", text)
        self.assertIn("ECON2 = ", text)
        revealed = cc.render(F, True)
        self.assertIn("expected     CPOL 0, CPHA 1", revealed)
        self.assertNotIn("MISMATCH: configuration", text)   # the ARXML is right: the driver is named, not the configuration

    def test_arxml_wrong_names_the_configuration(self):
        m = modules()
        device(m, "L9966C").params["SpiDataShiftEdge"] = ["TRAILING"]
        text = cc.render(run(m, None), False)
        self.assertIn("MISMATCH: configuration", text)
        self.assertNotIn("the driver wrote", text)

    def test_reference_has_no_warnings_and_the_category_still_renders(self):
        F = run(modules(), snapshot())
        self.assertEqual(cc.count(F), (0, 0))
        f = cc.Finding("Board", "Sources", "a note", "", "", [cc.Row("ARXML", "x", "warn")])
        self.assertIn("WARNING Board", cc.render([f], False))
        self.assertEqual(cc.count([f]), (0, 1))


def dma_off(mods):
    """The reference configuration with SpiLabDmaEnable false (the interrupt mode alone)."""
    mods["Spi"] and next(c for c in gen_config.walk(mods["Spi"], "SpiDriver")).params.__setitem__("SpiLabDmaEnable", ["false"])
    return mods


def node(F, name):
    return next(f for f in F if f.area == "Interrupts" and f.title.endswith("SRC_" + name))


class InterruptRouting(unittest.TestCase):
    """Rule "Interrupt routing": the SRC nodes and GLOBALCON1 after Spi_SetAsyncMode(SPI_INTERRUPT_MODE), MCU §4, §5"""

    def routing(self, F):
        return [f for f in F if f.area == "Interrupts"]

    def test_reference_dma_mode_is_routed(self):
        F = run(modules(), snapshot())
        self.assertEqual(sorted(f.title for f in self.routing(F)), sorted(
            ["service request node SRC_QSPI0TX", "service request node SRC_QSPI0RX", "service request node SRC_DMACH5",
             "request enables in QSPI0.GLOBALCON1"]))
        self.assertEqual([f.severity for f in self.routing(F)], ["ok"] * 4)
        self.assertTrue(all(f.cite == "MCU §4, §5" for f in self.routing(F)))

    def test_reference_interrupt_mode_without_dma_is_routed(self):
        m = dma_off(modules())
        F = run(m, make_snapshot(VS, m))
        self.assertEqual(sorted(f.title for f in self.routing(F)), ["request enables in QSPI0.GLOBALCON1", "service request node SRC_QSPI0RX"])
        self.assertEqual(errors(F), [])
        self.assertEqual(node(F, "QSPI0RX").rows[1].text, "SRC_QSPI0RX: SRE = 1, TOS = 0, SRPN = 10")

    def test_dma_mode_mismatches_name_the_driver(self):
        for mutate, title, where in (
                (lambda s: s["src"]["QSPI0TX"]["fields"].update(SRPN=5), "SRC_QSPI0TX", "SRC_QSPI0TX"),
                (lambda s: s["src"]["QSPI0RX"]["fields"].update(TOS=0), "SRC_QSPI0RX", "SRC_QSPI0RX"),
                (lambda s: s["src"]["QSPI0RX"]["fields"].update(SRE=0), "SRC_QSPI0RX", "SRC_QSPI0RX"),
                (lambda s: s["src"]["DMACH5"]["fields"].update(SRPN=11), "SRC_DMACH5", "SRC_DMACH5"),
                (lambda s: s["src"]["DMACH5"]["fields"].update(TOS=1), "SRC_DMACH5", "SRC_DMACH5"),
                (lambda s: s["src"]["DMACH4"].update(fields={"SRPN": 10, "SRE": 1, "TOS": 0, "SRR": 0}), None, None),   # a stray node: not judged
                (lambda s: s["regs"]["GLOBALCON1"]["fields"].update(TXEN=0), "GLOBALCON1", "GLOBALCON1.RXEN/TXEN"),
                (lambda s: s["regs"]["GLOBALCON1"]["fields"].update(RXEN=0), "GLOBALCON1", "GLOBALCON1.RXEN/TXEN")):
            s = snapshot()
            mutate(s)
            F = run(modules(), s)
            if title is None:
                self.assertEqual(errors(F), [])
                continue
            bad = errors(F)
            self.assertEqual(len(bad), 1, title)
            self.assertIn(title, bad[0].title)
            self.assertEqual(bad[0].layer, "the driver wrote " + where)
            self.assertEqual([r.status for r in bad[0].rows], ["ok", "bad"])

    def test_interrupt_mode_mismatches(self):
        m = dma_off(modules())
        for mutate in (lambda s: s["src"]["QSPI0RX"]["fields"].update(TOS=1), lambda s: s["src"]["QSPI0RX"]["fields"].update(SRPN=3),
                       lambda s: s["src"]["QSPI0RX"]["fields"].update(SRE=0), lambda s: s["regs"]["GLOBALCON1"]["fields"].update(RXEN=0)):
            s = make_snapshot(VS, m)
            mutate(s)
            bad = errors(run(m, s))
            self.assertEqual(len(bad), 1)
            self.assertTrue(bad[0].layer.startswith("the driver wrote "), bad[0].layer)

    def test_the_arxml_decides_what_the_snapshot_must_show(self):
        s = snapshot()   # a driver that ignored SpiLabDmaEnable = false and the changed priority
        m = dma_off(modules())
        self.assertEqual([f.title for f in errors(run(m, s))], ["service request node SRC_QSPI0RX"])
        m = modules()
        next(c for c in gen_config.walk(m["Spi"], "SpiDriver")).params["SpiLabIrqPriority"] = ["20"]
        bad = errors(run(m, snapshot()))
        self.assertEqual([f.title for f in bad], ["service request node SRC_DMACH5"])
        self.assertEqual(bad[0].layer, "the driver wrote SRC_DMACH5")

    def test_interrupt_mode_that_cannot_be_switched_on_is_one_finding(self):
        s = snapshot()
        s["asyncMode"], s["asyncModeResult"] = "failed", 1
        bad = errors(run(modules(), s))
        self.assertEqual([f.title for f in bad], ["interrupt mode switched on"])
        self.assertEqual(bad[0].layer, "the driver: interrupt mode cannot be switched on")
        self.assertIn("returned 1", bad[0].rows[1].why)

    def test_an_old_snapshot_is_not_measured_never_a_pass(self):
        s = snapshot()
        del s["asyncMode"], s["asyncModeResult"], s["src"]
        bad = errors(run(modules(), s))
        self.assertEqual([f.title for f in bad], ["interrupt mode switched on"])
        self.assertEqual(bad[0].rows[1].status, "nm")
        s = snapshot()
        del s["src"]
        self.assertEqual([r.status for f in errors(run(modules(), s)) for r in f.rows if r.source == "snapshot"], ["nm"] * 3)
        s = snapshot()
        del s["regs"]["GLOBALCON1"]
        self.assertEqual([r.status for f in errors(run(modules(), s)) for r in f.rows if r.source == "snapshot"], ["nm"])

    def test_report_and_reveal(self):
        s = snapshot()
        s["src"]["DMACH5"]["fields"]["SRPN"] = 11
        F = run(modules(), s)
        text = cc.render(F, False)
        self.assertIn("ERROR Board  Interrupts  service request node SRC_DMACH5 (MCU §4, §5)", text)
        self.assertIn("SRC_DMACH5: SRE = 1, TOS = 0, SRPN = 11", text)
        self.assertIn("MISMATCH: the driver wrote SRC_DMACH5", text)
        self.assertNotIn("expected", text)
        self.assertIn("expected     SRE = 1, TOS = 0, SRPN = 10 (the end interrupt of DMA channel 5 goes to CPU0 with priority 10)", cc.render(F, True))

    def test_no_arxml_no_routing_rule(self):
        self.assertEqual(self.routing(run(None, snapshot())), [])


def slow(mods, div=20, burst_words=64, width=32):
    """The L9966 devices at 1/div of the SCLK, the burst channel at its largest."""
    for n in ("L9966Pair", "L9966C"):
        d = device(mods, n)
        d.params["SpiBaudrate"] = [str(int(float(d.params["SpiBaudrate"][0]) / div))]
    ch = channel(mods, "L9966Burst")
    ch.params["SpiEbMaxLength"] = [str(burst_words)]
    ch.params["SpiDataWidth"] = [str(width)]
    return mods


def estimate(F):
    return next(f for f in F if f.title == "bus load estimate")


class BusLoadEstimate(unittest.TestCase):
    """Rule "Bus load estimate": the ARXML (and the image) against traffic.BUS_BUDGET_PCT; Requirements §4"""

    def test_reference_is_inside_the_budget_and_shows_the_estimate(self):
        f = estimate(run(modules(), snapshot()))
        self.assertEqual((f.severity, f.cite, [r.source for r in f.rows]), ("ok", "Requirements §4", ["ARXML"]))
        self.assertRegex(f.rows[0].text, r"^estimated bus load 0\.\d\d % in the busiest 10 ms window \(TcanSeq [\d.]+ us \+ PairSeq [\d.]+ us \+ "
                                         r"CSeq [\d.]+ us; PairBurstSeq [\d.]+ us every 100 ms\), budget 30 %$")

    def test_the_estimate_is_the_sum_of_lead_bits_and_trail_of_the_jobs(self):
        arx = cc.decode_arxml(modules(), VS)
        bus = arx["bus"]
        d = bus["devs"][bus["jobs"][arx["bus"]["seqs"]["TcanSeq"][0]]["dev"]]
        want = d["lead"] + 16 * 1e9 / d["hz"] + d["trail"]   # the TCAN2451 frame: one 16-bit channel
        self.assertAlmostEqual(cc.item_ns(bus, arx["bus"]["seqs"]["TcanSeq"]), want, places=6)
        items, worst, pct = cc.bus_estimate(bus, bus["seqs"])
        self.assertAlmostEqual(worst, sum(ns for _, _, _, ns in items), places=6)   # the 100 ms item starts in the 10 ms items' window
        self.assertAlmostEqual(pct, 100.0 * worst / 1e7, places=9)

    def test_slow_l9966_clock_and_a_large_burst_is_an_error_in_the_configuration(self):
        bus = cc.decode_arxml(modules(), VS)["bus"]
        base = cc.bus_estimate(bus, bus["seqs"])[2]
        f = estimate(run(slow(modules()), None))
        self.assertEqual((f.severity, f.layer), ("error", "configuration"))
        pct = float(f.rows[0].text.split()[3])
        self.assertGreater(pct, traffic.BUS_BUDGET_PCT)
        self.assertGreater(pct, base)
        self.assertIn("budget 30 %", f.rows[0].text)

    def test_sclk_divided_by_20_multiplies_the_bus_time_of_the_l9966_items(self):
        base = cc.decode_arxml(modules(), VS)["bus"]
        m = modules()
        for n in ("L9966Pair", "L9966C"):
            d = device(m, n)
            d.params["SpiBaudrate"] = [str(int(float(d.params["SpiBaudrate"][0]) / 20))]
        arx = cc.decode_arxml(m, VS)
        self.assertEqual(arx["errors"], [])
        for seq, lo in (("PairSeq", 12), ("CSeq", 12), ("PairBurstSeq", 12)):
            a, b = cc.item_ns(base, base["seqs"][seq]), cc.item_ns(arx["bus"], arx["bus"]["seqs"][seq])
            self.assertGreater(b / a, lo, seq)
        self.assertAlmostEqual(cc.item_ns(base, base["seqs"]["TcanSeq"]), cc.item_ns(arx["bus"], arx["bus"]["seqs"]["TcanSeq"]), places=6)

    def test_a_sequence_the_configuration_lacks_is_left_out_with_a_note(self):
        arx = cc.decode_arxml(modules(), VS)
        del arx["bus"]["seqs"]["PairBurstSeq"]
        f = cc.load_findings(arx, None, "config.elf")[0]
        self.assertEqual(f.severity, "warning")
        self.assertEqual(f.rows[0].status, "warn")
        self.assertIn("traffic item l9966_adc (PairBurstSeq): no sequence PairBurstSeq, left out of the estimate", f.rows[0].text)
        self.assertEqual(f.rows[1].status, "ok")
        self.assertNotIn("every 100 ms", f.rows[1].text)

    def test_the_image_is_estimated_too_and_names_the_image_when_it_differs(self):
        arx = cc.decode_arxml(modules(), VS)
        bus = arx["bus"]
        slowed = {"devs": [dict(d, hz=d["hz"] / 20) for d in bus["devs"]], "jobs": {k: dict(j) for k, j in bus["jobs"].items()}}
        slowed["jobs"][2] = {"dev": bus["jobs"][2]["dev"], "chans": [(32, 64)] * 8}
        fine = cc.load_findings(arx, {"bus": bus}, "config.elf")[0]
        self.assertEqual((fine.severity, [r.source for r in fine.rows]), ("ok", ["ARXML", "image"]))
        bad = cc.load_findings(arx, {"bus": slowed}, "config.elf")[0]
        self.assertEqual((bad.severity, bad.layer, [r.status for r in bad.rows]), ("error", "image built from another configuration", ["ok", "bad"]))
        self.assertTrue(bad.rows[1].text.startswith("estimated bus load "))

    def test_an_arxml_the_generator_rejects_has_no_estimate(self):
        m = modules()
        device(m, "L9966C").params["SpiBaudrate"] = ["10"]
        self.assertEqual([f for f in run(m, None) if f.title == "bus load estimate"], [])

    def test_the_table_is_the_one_in_traffic_py(self):
        self.assertEqual([t[1] for t in traffic.TRAFFIC], ["TcanSeq", "PairSeq", "CSeq", "PairBurstSeq"])
        self.assertEqual((traffic.BUS_BUDGET_PCT, traffic.WINDOW_MS), (30.0, 10))


class CommandLine(unittest.TestCase):
    NO_IMAGE = os.path.join(tempfile.gettempdir(), "no-such-dir", "config.elf")   # the default build/aurix/image is not these tests' business

    def main(self, *args):
        if "--image" not in args:
            args += ("--image", self.NO_IMAGE)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = cc.main(list(args))
        return code, out.getvalue()

    def write(self, snap):
        d = tempfile.mkdtemp()
        p = os.path.join(d, "snapshot.json")
        with open(p, "w", encoding="utf-8") as f:
            json.dump(snap, f)
        return p

    def test_exit_code_and_result_line(self):
        code, out = self.main("--arxml", ARXML, "--snapshot", self.write(snapshot()))
        self.assertEqual(code, 0, out)
        last = out.strip().splitlines()[-1]
        self.assertRegex(last, r"^RESULT checker \(aurix-1\) \(partial: image skipped\): 0 errors, \d+ warnings$")
        s = snapshot()
        s["regs"]["ECON2"]["fields"]["CPH"] = 1   # the L9966 needs CPHA 1, which is CPH 0
        code, out = self.main("--arxml", ARXML, "--snapshot", self.write(s))
        self.assertEqual(code, 1)
        self.assertRegex(out.strip().splitlines()[-1], r"^RESULT checker \(aurix-1\) \(partial: image skipped\): [1-9]\d* errors, \d+ warnings$")
        self.assertNotIn("expected", out)
        code, out = self.main("--arxml", ARXML, "--snapshot", self.write(s), "--reveal")
        self.assertIn("expected     CPOL 0, CPHA 1", out)

    def test_missing_source_is_skipped_with_a_note(self):
        code, out = self.main("--arxml", ARXML, "--snapshot", os.path.join(tempfile.mkdtemp(), "none.json"))
        self.assertEqual(code, 0, out)
        self.assertIn("NOTE snapshot skipped", out)

    def test_a_missing_image_is_a_note_and_the_result_says_partial(self):
        code, out = self.main("--arxml", ARXML, "--snapshot", self.write(snapshot()), "--image", "x.elf")
        self.assertEqual(code, 0)
        self.assertIn("NOTE image skipped: no such file x.elf", out)
        self.assertIn("(partial: image skipped)", out)

    def test_corrupt_arxml_is_an_error_finding_not_a_skip(self):
        d = tempfile.mkdtemp()
        bad = os.path.join(d, "bad.arxml")
        with open(bad, "w", encoding="utf-8") as f:
            f.write("<AUTOSAR><not closed")
        code, out = self.main("--arxml", bad, "--snapshot", self.write(snapshot()))
        self.assertEqual(code, 1, out)
        self.assertIn("ERROR Board  Sources  ARXML cannot be read", out)
        self.assertIn("bad.arxml", out)
        self.assertNotIn("NOTE ARXML skipped", out)
        self.assertIn("(partial: image skipped)", out.strip().splitlines()[-1])

    def test_corrupt_snapshot_json_is_an_error_finding(self):
        d = tempfile.mkdtemp()
        bad = os.path.join(d, "s.json")
        with open(bad, "w", encoding="utf-8") as f:
            f.write("{not json")
        code, out = self.main("--arxml", ARXML, "--snapshot", bad)
        self.assertEqual(code, 1, out)
        self.assertIn("snapshot cannot be read", out)

    def test_partial_result_line(self):
        code, out = self.main("--arxml", ARXML, "--snapshot", os.path.join(tempfile.mkdtemp(), "none.json"))
        self.assertIn("RESULT checker (aurix-1) (partial: snapshot, image skipped): 0 errors", out)

    def test_a_snapshot_of_the_wrong_shape_exits_1(self):
        code, out = self.main("--arxml", ARXML, "--snapshot", self.write([]))
        self.assertEqual(code, 1, out)
        self.assertIn("snapshot malformed", out)

    def test_no_source_at_all(self):
        d = tempfile.mkdtemp()
        code, out = self.main("--arxml", os.path.join(d, "a.arxml"), "--snapshot", os.path.join(d, "s.json"))
        self.assertEqual(code, 2)


class RealSnapshot(unittest.TestCase):
    def test_the_reference_snapshot_of_the_last_build_is_clean(self):
        path = os.path.join(ROOT, "build", "aurix", "snapshot.json")
        if not os.path.exists(path):
            self.skipTest("no build/aurix/snapshot.json (python tools/build.py snapshot --ref)")
        with open(path, encoding="utf-8") as f:
            snap = json.load(f)
        if snap.get("build") != "ref":
            self.skipTest("the snapshot is of a learner build")
        vs = load_set(snap["variant"])
        if snap["variant"] == "aurix-1":
            arxml = ARXML
        else:
            import build
            arxml = build.test_arxml("aurix", snap["variant"])
        F = cc.check({"vs": vs, "arxml": gen_config.read_arxml(arxml), "snapshot": snap, "image": None})
        self.assertEqual([f.title for f in errors(F)], [])


class Step15Hint(unittest.TestCase):
    """The command the step 15 FAIL line ends with: it must check the same board, configuration and snapshot as the build."""

    def hint(self, ref, vset):
        import build
        return build.step15_hint(ref, vset, os.path.join(build.STEP15_DIR, "snapshot.json"))

    def test_learner_build_names_its_board_and_snapshot_and_keeps_config_aurix(self):
        h = self.hint(False, "aurix-1")
        self.assertIn("--variant aurix-1", h)
        self.assertIn("step15", h)
        self.assertNotIn("--arxml", h)   # check_config's default is config/aurix/Mcal.arxml, the learner's file
        self.assertNotIn("--test-mcu", h)

    def test_learner_build_on_a_seed_board_uses_variant_never_test_mcu(self):
        h = self.hint(False, "seed:7:aurix")
        self.assertIn("--variant seed:7:aurix", h)
        self.assertNotIn("--test-mcu", h)

    def test_reference_build_on_a_seed_board_uses_test_mcu(self):
        h = self.hint(True, "seed:6:aurix")
        self.assertIn("--test-mcu seed:6:aurix", h)
        self.assertIn("--snapshot", h)

    def test_reference_build_on_the_default_board_uses_the_fixture(self):
        h = self.hint(True, "aurix-1")
        self.assertIn("tests/config/aurix/Mcal.arxml", h)


if __name__ == "__main__":
    unittest.main()
