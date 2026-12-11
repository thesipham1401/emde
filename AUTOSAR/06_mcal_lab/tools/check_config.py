#!/usr/bin/env python3
"""check_config.py - the configuration checker (R5-1): what was configured (ARXML), what the Spi driver wrote into the QSPI
registers and what the SPI wire carried (snapshot.json), against the data sheets of the chips on the board (tools/chipspec.py).

    python tools/check_config.py [--variant SET] [--test-mcu M] [--arxml F] [--snapshot F] [--image F] [--hex F] [--reveal]

Defaults, as in build.py: the variant set is the default one (aurix-1), the sources are config/aurix/Mcal.arxml and
build/aurix/snapshot.json (python tools/build.py snapshot). --test-mcu M is the reference test setup: the fixture configuration
moved onto board M (the ARXML 'build.py test --test-mcu M' uses) and set M. --reveal prints the expected values too.
--image F is the configuration image of the flash (config.elf of python tools/build.py image; default build/aurix/image/config.elf); the Intel
HEX is config.hex next to it, or --hex F. The checker decodes Spi_Config from the ELF (tools/image.py) as its third source and checks
that the HEX holds exactly the ELF's bytes. A missing source is skipped with a note and the RESULT line says partial. Exit code 1 if any error was found.

Layers. Every finding lists each source on its own line. The first source that is wrong names the layer: the ARXML is
wrong -> "configuration"; the ARXML is right but the image (ELF) is wrong -> "image built from another configuration"; the ARXML
is right but the snapshot registers are wrong -> "the driver wrote ..."; the registers are right but the wire differs -> "the
driver sent ..."; the HEX differs from the ELF -> "stale HEX".

Severity. A broken limit or a disagreement between sources is an error; a value at or inside a data-sheet limit is ok (the
limit already holds the chip maker's margin). The warning category is kept for notes that do not fail a rule. A value the snapshot could not measure (null: a CS driven by a GPIO, no second window, no frame) is an
ERROR, never a pass: a rule that cannot be verified must not be reported as met, and a driver that leaves the chip-select to
a GPIO or never transmits to a device has not met the lab's requirements.

Two rules of the SPI traffic (Requirements §4, tools/traffic.py): "Interrupt routing" (the snapshot, taken after
Spi_SetAsyncMode(SPI_INTERRUPT_MODE): the SRC nodes and GLOBALCON1 against SpiLabDmaEnable, SpiLabIrqPriority and the DMA channels
of the ARXML) and "Bus load estimate" (ARXML, and the image when given: the time the four traffic sequences keep the bus busy in
the busiest 10 ms window, with the real SCLK and CS lead and trail of the devices, against the bus budget; no deadline estimate).

For import (step 15 of build.py): check(sources) -> [Finding], render(findings, reveal) -> text, count(findings) -> (errors, warnings).
Standard library only.
"""
import argparse
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import chipspec  # noqa: E402
import image as imagemod  # noqa: E402
import traffic  # noqa: E402
from gen_config import Gen, read_arxml, spi_wiring_problems, walk  # noqa: E402
from variants import VariantError, default_set, load_set, spi_module  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FLAVOR = "aurix"
LABEL = {"tcan": "TCAN2451", "l9966ab": "L9966 A/B", "l9966c": "L9966 C"}
CHIP_OF_DEVICE = {v: k for k, v in chipspec.DEVICE_OF_CHIP.items()}
PIN_CITE = "MCU §1, §3; Board §4"
IRQ_CITE = "MCU §4, §5"
LOAD_CITE = "Requirements §4"


# ----------------------------------------------------------------------------- findings
class Row:
    """One source of a finding. status: ok, warn (a note that fails no rule), bad (MISMATCH), nm (NOT MEASURED)."""

    def __init__(self, source, text, status, where="", why="", detail="", layer=""):
        """where: the register or field that is wrong (names the layer); why: why a value could not be measured; detail: an
        expected value, shown only with --reveal; layer: replaces the default layer text."""
        self.source, self.text, self.status, self.where, self.note = source, text, status, where, ""
        self.why, self.detail, self.layer = why, detail, layer


class Finding:
    def __init__(self, device, area, title, cite, expected, rows):
        self.device, self.area, self.title, self.cite, self.expected, self.rows = device, area, title, cite, expected, rows
        self.layer = ""
        bad = [r for r in rows if r.status in ("bad", "nm")]
        self.severity = "error" if bad else "warning" if any(r.status == "warn" for r in rows) else "ok"
        if bad:
            first = bad[0]
            self.layer = first.layer or {"ARXML": "configuration", "snapshot": "the driver wrote " + (first.where or "this"),
                                         "wire": "the driver sent " + (first.where or "this frame"),
                                         "image": "image built from another configuration"}[first.source]
            if first.status == "bad":
                first.note = self.layer
            else:
                first.note = first.why or first.where   # why it could not be measured


def count(findings):
    return (sum(f.severity == "error" for f in findings), sum(f.severity == "warning" for f in findings))


def render(findings, reveal=False):
    """The report lines of the errors and warnings (the findings that are ok are not listed)."""
    out = []
    for f in findings:
        if f.severity == "ok":
            continue
        out.append("%s %s  %s  %s%s" % (f.severity.upper(), f.device, f.area, f.title, " (%s)" % f.cite if f.cite else ""))
        if reveal and f.expected:
            out.append("  %-12s %s" % ("expected", f.expected))
        texts = [r.text + (" [%s]" % r.detail if reveal and r.detail else "") for r in f.rows]
        width = max([62] + [len(t) for t in texts])   # image rows are longer than the others: the status column still lines up
        for r, text in zip(f.rows, texts):
            tag = {"ok": "ok", "warn": "note", "bad": "MISMATCH", "nm": "NOT MEASURED"}[r.status]
            if r.note:
                tag += ": " + r.note
            out.append("  %-12s %-*s %s" % (r.source, width, text, tag))
    return "\n".join(out)


# ----------------------------------------------------------------------------- judging
def judge_max(v, lim, tol=0.0):
    if v is None:
        return "nm"
    if v > lim * (1 + tol) + 1e-6:
        return "bad"
    return "ok"


def judge_min(v, lim):
    if v is None:
        return "nm"
    if v < lim - 1e-6:
        return "bad"
    return "ok"


def hz_text(hz):
    return "%g MHz" % (hz / 1e6) if hz >= 1e6 else "%g kHz" % (hz / 1e3)


def ns_text(v):
    return "%g ns" % round(v, 1)


# ----------------------------------------------------------------------------- decoders
def record(cs):
    return {"cs": cs, "cpol": None, "cpha": None, "lsb": None, "widths": [], "windows": [], "hz": None, "lead": None,
            "trail": None, "idle": None, "txt": {}, "where": {}}


def window_options(chans):
    """The window sizes (bits) a job can clock: an IB channel always sends its SpiIbNBuffers elements; an EB channel sends any
    n = 1 .. SpiEbMaxLength elements (n is set at run time by Spi_SetupEB, which a static check cannot see)."""
    totals = {0}
    for c in chans:
        counts = range(1, c["len"] + 1) if c["eb"] else (c["len"],)
        totals = {t + c["width"] * n for t in totals for n in counts}
    return sorted(totals)


def options_text(o):
    return "%d bits" % o[0] if len(o) == 1 else "%d to %d bits (a burst of n words, n set at run time)" % (o[0], o[-1])


class _Capture(Gen):
    """The generator's Spi pass without writing: keeps the devices, channels and jobs it computed."""

    def write_spi(self, devices, channels, jobs, seqs, miso, module, irq_prio=None, dma=None, *rest):
        self.cap = {"devices": devices, "channels": channels, "jobs": jobs, "seqs": seqs, "miso": miso, "module": module,
                    "irq": irq_prio, "dma": dma}


def arxml_bus(cap, f):
    """What the bus load estimate needs from the ARXML, as bus_model: per device the real SCLK and CS lead and trail (the
    generator's prescaler arithmetic), per job its device and channel sizes, per sequence the ids of its jobs."""
    by_id = {c["id"]: c for c in cap["channels"]}
    devs = []
    for d in cap["devices"]:
        unit = ((d["timing"] & 0x3F) + 1) * 1e9 / f
        devs.append({"hz": d["hz"], "lead": (((d["delays"] >> 10) & 7) + 1) * unit, "trail": (((d["delays"] >> 16) & 7) + 1) * unit})
    jobs = {j["id"]: {"dev": j["dev"], "chans": [(by_id[k]["width"], by_id[k]["len"]) for k in j["chans"]]} for j in cap["jobs"]}
    return {"devs": devs, "jobs": jobs, "seqs": {q["name"]: list(q["jobs"]) for q in cap["seqs"]}}


def decode_arxml(modules, vs):
    """The ARXML as {chip key: record} through the generator (its prescaler arithmetic gives the real SCLK and CS times), plus the
    module, MISO select and module clock of the SpiDriver and the generator's errors."""
    out = {"devices": {}, "errors": [], "driver": {}, "bus": None, "irq": None}
    if "Spi" not in modules:
        out["errors"].append("%s: no Spi module" % "ARXML")
        return out
    drivers = walk(modules["Spi"], "SpiDriver")
    if drivers:
        for p in ("SpiLabModule", "SpiLabMisoSelect", "SpiLabModuleClockHz"):
            out["driver"][p] = drivers[0].values(p)[0] if drivers[0].values(p) else None
    g = _Capture(FLAVOR, "", "", vs=vs)
    try:
        g.gen_spi(modules["Spi"])
    except (KeyError, AttributeError, ValueError, IndexError, TypeError) as e:   # a corrupt structure the generator does not expect
        g.errors.append("ERROR %s: cannot be read (%s: %s)" % (modules["Spi"].path, type(e).__name__, e))
    out["errors"] = g.errors
    cap = getattr(g, "cap", None)
    if g.errors or cap is None:
        return out
    f = g.spi_clock_hz
    out["bus"] = arxml_bus(cap, f)
    out["irq"] = {"module": cap["module"], "prio": cap["irq"], "dma": cap["dma"][0] if cap["dma"] else None,
                  "tx": cap["dma"][1] if cap["dma"] else None, "rx": cap["dma"][2] if cap["dma"] else None}
    for d in cap["devices"]:
        chip = CHIP_OF_DEVICE.get(d["name"])
        if chip is None:
            continue
        unit = ((d["timing"] & 0x3F) + 1) * 1e9 / f
        r = record(d["cs"])
        r["idx"] = cap["devices"].index(d)
        r.update(cpol=d["cpol"], cpha=d["cpha"], hz=d["hz"], lead=(((d["delays"] >> 10) & 7) + 1) * unit,
                 trail=(((d["delays"] >> 16) & 7) + 1) * unit, idle=(((d["delays"] >> 4) & 7) + 1) * unit)
        idx = cap["devices"].index(d)
        jobs = [j for j in cap["jobs"] if j["dev"] == idx]
        # SpiChannelId is the table index (spi_ids checks ids are 0..n-1), jobs refer to channels by id
        by_id = {c["id"]: c for c in cap["channels"]}
        chans = [by_id[k] for j in jobs for k in j["chans"]]
        r["widths"] = sorted({c["width"] for c in chans})
        r["windows"] = [(j["name"], window_options([by_id[k] for k in j["chans"]])) for j in jobs]
        r["lsb"] = int(any(c["lsb"] for c in chans)) if chans else None
        t = r["txt"]
        t["mode"] = "SpiShiftClockIdleLevel = %s, SpiDataShiftEdge = %s" % ("HIGH" if d["cpol"] else "LOW", "LEADING" if d["cpha"] else "TRAILING")
        t["order"] = ("SpiTransferStart = %s" % ("LSB" if r["lsb"] else "MSB")) if chans else "no channel on this device's jobs"
        t["width"] = "SpiDataWidth = %s" % (", ".join(str(w) for w in r["widths"]) or "(no channel)")
        t["window"] = ", ".join("%s: %s" % (n, options_text(o)) for n, o in r["windows"]) or "no job uses this device"
        t["sclk"] = "SpiBaudrate %.0f Hz gives %s" % (d["baud"], hz_text(d["hz"]))
        t["lead"] = "SpiLabTimeCs2ClkNs %d gives %s" % (d["lead"], ns_text(r["lead"]))
        t["trail"] = "SpiTimeClk2Cs gives %s" % ns_text(r["trail"])
        t["idle"] = "SpiLabTimeCsIdleNs %d gives %s" % (d["idle"], ns_text(r["idle"]))
        t["cs"] = "SpiCsIdentifier = CS%d" % d["cs"]
        out["devices"][chip] = r
    return out


def decode_image(img, vs):
    """The image as {"module", "miso", "faddr", "devices": [record per Spi_Devices entry, in table order]}: Spi_Config read from the ELF
    by the layout, the real SCLK and CS times through the MCU formula with the module clock of the variant set (an image does not
    hold it). Raises imagemod.ImageError for an image that cannot be read."""
    d = img.decode(vs["mcu"]["spiClockHz"])
    nm = img.elf.name
    out = {"module": d["module"], "miso": d["miso"], "faddr": d["faddr"], "devices": []}
    for dev in d["devices"]:
        fa = dev["faddr"]
        r = record(dev["cs"])
        chans = [c for j in dev["jobs"] for c in j["chans"]]
        r.update(cpol=dev["cpol"], cpha=dev["cpha"], hz=dev["hz"], lead=dev["lead"], trail=dev["trail"], idle=dev["idle"],
                 widths=sorted({c["width"] for c in chans}), lsb=int(any(c["lsb"] for c in chans)) if chans else None,
                 windows=[("job %d" % j["idx"], window_options(j["chans"])) for j in dev["jobs"]], idx=dev["idx"])
        t = r["txt"]
        first = chans[0]["faddr"] if chans else {}
        sd = "Spi_Devices[%d]" % dev["idx"]
        t["mode"] = "%s 0x%08X: %s.Cpol = %d, 0x%08X: Cpha = %d" % (nm, fa["Cpol"], sd, dev["cpol"], fa["Cpha"], dev["cpha"])
        t["order"] = ("%s 0x%08X: %s jobs: LsbFirst = %d" % (nm, first["LsbFirst"], sd, r["lsb"])) if chans else "%s: no channel on this device's jobs" % nm
        t["width"] = "%s 0x%08X: %s jobs: DataWidth = %s" % (nm, first.get("DataWidth", dev["addr"]), sd, ", ".join(str(w) for w in r["widths"]) or "(no channel)")
        t["window"] = "%s 0x%08X: %s jobs: %s" % (nm, dev["jobs"][0]["addr"] if dev["jobs"] else dev["addr"], sd,
                                         ", ".join("%s: %s" % (n, options_text(o)) for n, o in r["windows"]) or "no job uses this device")
        t["sclk"] = "%s 0x%08X: %s.BaudrateHz %d, HwTiming 0x%X gives %s" % (nm, fa["HwTiming"], sd, dev["baud"], dev["timing"], hz_text(dev["hz"]))
        dl = dev["delays"]
        t["lead"] = "%s 0x%08X: %s.HwDelays 0x%X, lead field %d gives %s" % (nm, fa["HwDelays"], sd, dl, (dl >> 10) & 7, ns_text(dev["lead"]))
        t["trail"] = "%s 0x%08X: %s.HwDelays 0x%X, trail field %d gives %s" % (nm, fa["HwDelays"], sd, dl, (dl >> 16) & 7, ns_text(dev["trail"]))
        t["idle"] = "%s 0x%08X: %s.HwDelays 0x%X, idle field %d gives %s" % (nm, fa["HwDelays"], sd, dl, (dl >> 4) & 7, ns_text(dev["idle"]))
        t["cs"] = "%s 0x%08X: %s.CsId = CS%d" % (nm, fa["CsId"], sd, dev["cs"])
        out["devices"].append(r)
    out["bus"] = {"devs": [{"hz": dev["hz"], "lead": dev["lead"], "trail": dev["trail"]} for dev in d["devices"]],
                  "jobs": {j["idx"]: {"dev": j["dev"], "chans": [(c["width"], c["len"]) for c in j["chans"]]} for j in d["jobs"]}}
    return out


def decode_snapshot(snap, vs, cs_of):
    """The snapshot as {"header": ..., chip key: (registers record or None, wire record or None, problem texts)}.
    cs_of: the CS line each chip is looked up on."""
    out = {"devices": {}, "lines": {l["cs"]: l for l in snap.get("lines", [])}}
    regs = snap.get("regs")
    fq = snap.get("fQspiHz") or vs["mcu"]["spiClockHz"]
    for chip, cs in cs_of.items():
        line = out["lines"].get(cs)
        reg, wire, why = None, None, {}
        bacon = line.get("bacon") if line else None
        if regs is not None and bacon is not None:
            reg = record(cs)
            e, bf, tq = regs["ECON%d" % (cs & 7)], bacon["fields"], regs["GLOBALCON"]["fields"]["TQ"]
            ef = e["fields"]
            div = (ef["A"] + ef["B"] + ef["C"] + 1)
            unit = (tq + 1) * (ef["Q"] + 1) * 1e9 / fq
            reg.update(cpol=ef["CPOL"], cpha=1 - ef["CPH"], lsb=1 - bf["MSB"], widths=[bf["DL"] + 1], hz=fq / ((tq + 1) * (ef["Q"] + 1) * div),
                       lead=(bf["LEAD"] + 1) * unit, trail=(bf["TRAIL"] + 1) * unit, idle=(bf["IDLE"] + 1) * unit)
            t, w = reg["txt"], reg["where"]
            t["mode"] = "ECON%d = 0x%08X: CPH = %d, CPOL = %d" % (cs & 7, e["raw"], ef["CPH"], ef["CPOL"])
            w["mode"] = "ECON.CPH" if reg["cpha"] != chipspec.CHIPS[chipspec.SPEC_OF_CHIP[chip]]["cpha"] else "ECON.CPOL"
            t["order"], w["order"] = "BACON.MSB = %d" % bf["MSB"], "BACON.MSB"
            t["width"], w["width"] = "BACON.DL = %d (%d bits)" % (bf["DL"], bf["DL"] + 1), "BACON.DL"
            t["sclk"] = "ECON%d Q %d, A+B+C+1 = %d, TQ %d gives %s" % (cs & 7, ef["Q"], div, tq, hz_text(reg["hz"]))
            w["sclk"] = "ECON.Q/A/B/C"
            t["lead"], w["lead"] = "BACON.LEAD = %d gives %s" % (bf["LEAD"], ns_text(reg["lead"])), "BACON.LEAD"
            t["trail"], w["trail"] = "BACON.TRAIL = %d gives %s" % (bf["TRAIL"], ns_text(reg["trail"])), "BACON.TRAIL"
            t["idle"], w["idle"] = "BACON.IDLE = %d gives %s" % (bf["IDLE"], ns_text(reg["idle"])), "BACON.IDLE"
            t["cs"] = "BACONENTRY.CS = %d" % bacon["fields"]["CS"]
            reg["bacon_cs"] = bacon["fields"]["CS"]
        fr = line.get("frame") if line else None
        if fr is not None:
            wire = record(cs)
            wire.update(cpol=fr["cpol"], cpha=fr["cpha"], lsb=fr["lsbFirst"], widths=[fr["bits"]], windows=[("last window", [fr["windowBits"]])],
                        hz=fr["sclkHz"] or None, lead=fr["leadNs"], trail=fr["trailNs"], idle=fr["idleNs"])
            t, w = wire["txt"], wire["where"]
            nm = "" if fr.get("csInFunction", 1) else "the CS pin is not in its SPI function (a GPIO drives it)"
            t["mode"] = "CS%d: CPOL %d, CPHA %d" % (cs, fr["cpol"], fr["cpha"])
            t["order"] = "CS%d: %s first" % (cs, "LSB" if fr["lsbFirst"] else "MSB")
            t["width"] = "CS%d: last frame %d bits" % (cs, fr["bits"])
            t["window"] = "CS%d: last window %d bits" % (cs, fr["windowBits"])
            t["sclk"] = "CS%d: %s" % (cs, hz_text(fr["sclkHz"]) if fr["sclkHz"] else "SCLK pin not in its SPI function")
            if not fr["sclkHz"]:
                w["sclk"] = "the SCLK pin is not in its SPI function"
            for k, v, label in (("lead", fr["leadNs"], "lead"), ("trail", fr["trailNs"], "trail"), ("idle", fr["idleNs"], "idle")):
                t[k] = "CS%d: %s" % (cs, ns_text(v) if v is not None else "%s not measured" % label)
                if v is None:
                    w[k] = nm or ("only one window on this line" if k == "idle" else "no closed window yet" if k == "trail" else "")
            t["cs"] = "frame on CS%d" % cs
            wire["windows_n"] = fr.get("windows")
        out["devices"][chip] = (reg, wire)
    return out


# ----------------------------------------------------------------------------- the rules
def sclk_tol(hz):
    """The wire rounds the half period to whole ns: a relative tolerance of one ns of half period."""
    return 1.0 / max(1.0, 1e9 / (2.0 * hz)) if hz else 0.0


def rules(spec):
    """(key, area, title, cite key, expected text, judge(record, source) -> status) of the device rules."""
    def mode(r, s):
        return "nm" if r["cpol"] is None else "ok" if (r["cpol"], r["cpha"]) == (spec["cpol"], spec["cpha"]) else "bad"

    def order(r, s):
        return "nm" if r["lsb"] is None else "ok" if r["lsb"] == int(spec["lsb_first"]) else "bad"

    def width(r, s):
        return "nm" if not r["widths"] else "ok" if all(w % spec["field_bits"] == 0 for w in r["widths"]) else "bad"

    def window(r, s):
        return "nm" if not r["windows"] else "ok" if all(any(chipspec.window_ok(spec, b) for b in o) for _, o in r["windows"]) else "bad"

    return [
        ("mode", "Frame", "SPI mode", "cpol", "CPOL %d, CPHA %d" % (spec["cpol"], spec["cpha"]), mode),
        ("order", "Frame", "bit order", "lsb_first", "%s first" % ("LSB" if spec["lsb_first"] else "MSB"), order),
        ("width", "Frame", "channel width", "field_bits", "a multiple of %d bits" % spec["field_bits"], width),
        ("window", "Frame", "bits per CS-low window (per job)", "window_bits", chipspec.window_text(spec), window),
        ("sclk", "Timing", "SCLK maximum", "sclk_max_hz", "at most %s" % hz_text(spec["sclk_max_hz"]),
         lambda r, s: judge_max(r["hz"], spec["sclk_max_hz"], sclk_tol(r["hz"] or 0) if s == "wire" else 0.0)),
        ("lead", "Timing", "CS lead time (CS to first SCLK edge)", "lead_min_ns", "at least %d ns" % spec["lead_min_ns"],
         lambda r, s: judge_min(r["lead"], spec["lead_min_ns"])),
        ("trail", "Timing", "CS trail time (last SCLK edge to CS)", "trail_min_ns", "at least %d ns" % spec["trail_min_ns"],
         lambda r, s: judge_min(r["trail"], spec["trail_min_ns"])),
        ("idle", "Timing", "CS idle time between frames", "idle_min_ns", "at least %d ns" % spec["idle_min_ns"],
         lambda r, s: judge_min(r["idle"], spec["idle_min_ns"])),
    ]


# ----------------------------------------------------------------------------- SPI traffic rules
def item_ns(bus, job_ids):
    """The time a sequence keeps the bus busy: per job one CS-low window = lead + all its bits at the real SCLK + trail (the
    jobs' frames follow each other with CS low; the idle gap after the window is not counted). An EB channel counts its
    SpiEbMaxLength elements. None if a job or its device is missing or has no SCLK."""
    total = 0.0
    for k in job_ids:
        job = bus["jobs"].get(k)
        if job is None or job["dev"] >= len(bus["devs"]):
            return None
        d = bus["devs"][job["dev"]]
        if not d["hz"]:
            return None
        total += d["lead"] + sum(w * n for w, n in job["chans"]) * 1e9 / d["hz"] + d["trail"]
    return total


def bus_estimate(bus, seq_jobs):
    """(items, worst window ns, worst window pct): items = [(traffic item, ns or None)]; None = the sequence is not in the
    configuration (or cannot be timed) and is left out. A 10 ms window holds the items whose period starts in it; the 100 ms
    item starts in its window together with the 10 ms items, which is the busiest one."""
    items = []
    for name, seq, period, _, _ in traffic.TRAFFIC:
        ids = seq_jobs.get(seq)
        items.append((name, seq, period, item_ns(bus, ids) if ids is not None else None))
    horizon = 1
    for _, _, period, _ in items:
        horizon = max(horizon, period // traffic.WINDOW_MS)
    worst = 0.0
    for k in range(horizon):
        t = sum(ns for _, _, period, ns in items if ns is not None and (k * traffic.WINDOW_MS) % period == 0)
        worst = max(worst, t)
    return items, worst, 100.0 * worst / (traffic.WINDOW_MS * 1e6)


def us_text(ns):
    return "%.1f us" % (ns / 1000.0)


def load_findings(arx, idec, imgname):
    """Rule "Bus load estimate": the estimate of the ARXML, and of the image when it is given, against traffic.BUS_BUDGET_PCT.
    A traffic sequence the configuration does not have is left out of the estimate with a note."""
    if arx is None or arx.get("bus") is None:
        return []
    seq_jobs = arx["bus"]["seqs"]
    rows = []
    for source, bus, label in (("ARXML", arx["bus"], "ARXML"), ("image", idec["bus"] if idec is not None else None, imgname)):
        if bus is None:
            continue
        items, worst, pct = bus_estimate(bus, seq_jobs)
        for name, seq, _, ns in items:
            if ns is None:
                why = "no sequence %s" % seq if seq not in seq_jobs else "its jobs cannot be timed in %s" % label
                rows.append(Row(source, "traffic item %s (%s): %s, left out of the estimate" % (name, seq, why), "warn"))
        parts = " + ".join("%s %s" % (seq, us_text(ns)) for _, seq, period, ns in items if ns is not None and period == traffic.WINDOW_MS)
        slow = ", ".join("%s %s every %d ms" % (seq, us_text(ns), period) for _, seq, period, ns in items if ns is not None and period != traffic.WINDOW_MS)
        text = "estimated bus load %.2f %% in the busiest %d ms window (%s%s), budget %g %%" % (
            pct, traffic.WINDOW_MS, parts or "no 10 ms item", "; " + slow if slow else "", traffic.BUS_BUDGET_PCT)
        rows.append(Row(source, text, "bad" if pct > traffic.BUS_BUDGET_PCT + 1e-9 else "ok"))
    if not rows:
        return []
    return [Finding("Board", "Load", "bus load estimate", LOAD_CITE, "at most %g %% of the bus busy in every %d ms window" % (
        traffic.BUS_BUDGET_PCT, traffic.WINDOW_MS), rows)]


def src_text(name, f):
    return "SRC_%s: SRE = %d, TOS = %d, SRPN = %d" % (name, f["SRE"], f["TOS"], f["SRPN"])


def routing_findings(arx, snap):
    """Rule "Interrupt routing": after Spi_SetAsyncMode(SPI_INTERRUPT_MODE) the SRC nodes and GLOBALCON1 of the snapshot are routed as
    SpiLabDmaEnable, SpiLabIrqPriority, SpiLabDmaTxChannel and SpiLabDmaRxChannel say. Without DMA the module's RX request goes to
    CPU0 (TOS 0) with SRPN = SpiLabIrqPriority; with DMA the TX and RX requests go to the DMA (TOS 1, SRPN = the channel) and the RX
    channel's end interrupt SRC_DMACHn goes to CPU0 with SRPN = SpiLabIrqPriority."""
    irq = arx.get("irq") if arx is not None else None
    if irq is None or irq["module"] is None or irq["prio"] is None:
        return []
    n, dma = irq["module"], bool(irq["dma"])
    arx_text = ("SpiLabDmaEnable = true, SpiLabDmaTxChannel = %d, SpiLabDmaRxChannel = %d, SpiLabIrqPriority = %d" % (irq["tx"], irq["rx"], irq["prio"])
                if dma else "SpiLabDmaEnable = false, SpiLabIrqPriority = %d" % irq["prio"])
    arx_row = Row("ARXML", arx_text, "ok")
    mode = snap.get("asyncMode")
    if mode != "interrupt":
        why = "the snapshot has no asyncMode (take it again: python tools/build.py snapshot)" if mode is None else \
            "Spi_SetAsyncMode(SPI_INTERRUPT_MODE) returned %s" % snap.get("asyncModeResult")
        return [Finding("Board", "Interrupts", "interrupt mode switched on", IRQ_CITE, "Spi_SetAsyncMode(SPI_INTERRUPT_MODE) returns E_OK",
                        [arx_row, Row("snapshot", "asyncMode = %s" % (mode if mode is not None else "(missing)"), "bad" if mode else "nm",
                                      "Spi_SetAsyncMode", why=why, layer="the driver: interrupt mode cannot be switched on" if mode else "")])]
    src, regs = snap.get("src"), snap.get("regs")
    want = ([("QSPI%dTX" % n, 1, 1, irq["tx"], "the TX request triggers DMA channel %d" % irq["tx"]),
             ("QSPI%dRX" % n, 1, 1, irq["rx"], "the RX request triggers DMA channel %d" % irq["rx"]),
             ("DMACH%d" % irq["rx"], 1, 0, irq["prio"], "the end interrupt of DMA channel %d goes to CPU0 with priority %d" % (irq["rx"], irq["prio"]))]
            if dma else [("QSPI%dRX" % n, 1, 0, irq["prio"], "the RX request goes to CPU0 with priority %d" % irq["prio"])])
    F = []
    for node, sre, tos, srpn, what in want:
        got = src.get(node) if isinstance(src, dict) else None
        expected = "SRE = %d, TOS = %d, SRPN = %d (%s)" % (sre, tos, srpn, what)
        if got is None:
            row = Row("snapshot", "SRC_%s: not in the snapshot" % node, "nm", why="the snapshot has no SRC nodes (take it again: python tools/build.py snapshot)")
        else:
            f = got["fields"]
            row = Row("snapshot", src_text(node, f), "ok" if (f["SRE"], f["TOS"], f["SRPN"]) == (sre, tos, srpn) else "bad", "SRC_" + node,
                      detail="SRE = %d, TOS = %d, SRPN = %d" % (sre, tos, srpn))
        F.append(Finding("Board", "Interrupts", "service request node SRC_%s" % node, IRQ_CITE, expected, [arx_row, row]))
    g = regs["GLOBALCON1"]["fields"] if isinstance(regs, dict) and "GLOBALCON1" in regs else None
    need = (("RXEN", "TXEN") if dma else ("RXEN",))
    if g is None:
        row = Row("snapshot", "GLOBALCON1: not in the snapshot", "nm", why="no GLOBALCON1 register (no registers of the module, or an old snapshot)")
    else:
        row = Row("snapshot", "GLOBALCON1 = 0x%X: %s" % (regs["GLOBALCON1"]["raw"], ", ".join("%s = %d" % (k, g[k]) for k in need)),
                  "ok" if all(g[k] == 1 for k in need) else "bad", "GLOBALCON1." + "/".join(need), detail=" and ".join("%s = 1" % k for k in need))
    F.append(Finding("Board", "Interrupts", "request enables in QSPI%d.GLOBALCON1" % n, IRQ_CITE,
                     " and ".join("%s = 1" % k for k in need) + (" (both requests are used)" if dma else " (the RX request is used)"), [arx_row, row]))
    return F


def short_cite(spec, key):
    return spec["cite"][key].replace(spec["doc"], spec["name"])


def agree(key, src, v, ref):
    """Does the value v of source src agree with the reference value ref (same key)? Returns a status."""
    if v is None:
        return "nm"
    if ref is None:
        return "ok"
    if key == "mode":
        return "ok" if v == ref else "bad"
    if key == "order":
        return "ok" if v == ref else "bad"
    if key == "sclk":
        tol = sclk_tol(ref) if src == "wire" else 1.0 / max(ref, 1)
        return "ok" if abs(v - ref) <= ref * tol + 1e-9 else "bad"
    if key == "idle" and src == "wire":
        return "ok" if v >= ref - 1 else "bad"   # the wire's gap includes other lines' traffic: at least the unit's idle time
    return "ok" if abs(v - ref) <= 1.0 else "bad"


def value_of(r, key):
    return {"mode": (r["cpol"], r["cpha"]), "order": r["lsb"], "sclk": r["hz"], "lead": r["lead"], "trail": r["trail"], "idle": r["idle"]}[key]


AGREE = (("mode", "SPI mode"), ("order", "bit order"), ("sclk", "SCLK"), ("lead", "CS lead time"), ("trail", "CS trail time"), ("idle", "CS idle time"))


def to_int(v):
    try:
        return int(v, 0)
    except (TypeError, ValueError):
        return None


UNIT_EXPECTED = re.compile(r"^(.*is not the SPI unit of this \w+) \((QSPI\d)\)$")


def generator_findings(errors):
    """One finding for the generator's rejection: the first message (the root cause; the rest repeat it per device), with the
    expected unit moved behind --reveal (decision: the known message is split into its text and its expected value), and a note that the
    device rules were skipped."""
    first = errors[0].replace("ERROR ", "", 1)
    m = UNIT_EXPECTED.match(first)
    detail = "the generator expects the unit of SpiLabModule: %s" % m.group(2) if m else ""
    text = (m.group(1) if m else first)[:120] + (" (+%d more)" % (len(errors) - 1) if len(errors) > 1 else "")
    return [Finding("Board", "Configuration", "the generator rejects the ARXML", "", "a configuration the generator accepts",
                    [Row("ARXML", text, "bad", detail=detail)]),
            Finding("Board", "Configuration", "device rules skipped", "", "",
                    [Row("ARXML", "the ARXML could not be generated: fix the error above first", "warn")])]


def snapshot_findings(snap, vs):
    """The snapshot's own header against the variant set, and its sequences."""
    F, mcu = [], vs["mcu"]
    if snap.get("variant") != vs["name"]:
        F.append(Finding("Board", "Sources", "snapshot was taken on another variant set", "", vs["name"],
                         [Row("snapshot", "variant %s" % snap.get("variant"), "bad", layer="a snapshot of another board")]))
    for key, want, what in (("benchModule", spi_module(mcu), "the SPI module of the board"),
                            ("benchMisoSelect", mcu["pins"]["miso"]["select"], "the MISO select of the board")):
        if key in snap and snap[key] != want:
            F.append(Finding("Board", "Sources", "snapshot was taken on another board's wiring", "", "%s: %s" % (what, want),
                             [Row("snapshot", "%s = %s" % (key, snap[key]), "bad", layer="a snapshot of another board")]))
    for q in snap.get("sequences", []):
        if q.get("result") != 0:
            F.append(Finding("Board", "Driver", "sequence %s failed" % q.get("id"), "", "Spi_SyncTransmit returns E_OK (0)",
                             [Row("snapshot", "Spi_SyncTransmit returned %s" % q.get("result"), "bad", layer="the driver: the sequence did not complete")]))
    return F


def board_findings(vs, modules, arx, snap, idec=None, imgname="config.elf"):
    """Pins and Clock: the SPI module, MISO select and module clock, and the other step 8 rules."""
    F, mcu = [], vs["mcu"]
    wanted = {"SpiLabModule": spi_module(mcu), "SpiLabMisoSelect": mcu["pins"]["miso"]["select"], "SpiLabModuleClockHz": mcu["spiClockHz"]}
    regs = snap.get("regs") if snap is not None else None
    snapvals = {}
    if snap is not None:
        snapvals = {"SpiLabModule": (snap.get("module") if snap.get("moduleOk", 1) else None, "Spi_Config.Module = %s" % snap.get("module"),
                                     "the driver configured a module the chip does not have"),
                    "SpiLabMisoSelect": (regs["PISEL"]["fields"]["MRIS"] if regs else None,
                                         "PISEL.MRIS = %s" % (regs["PISEL"]["fields"]["MRIS"] if regs else "(no registers)"),
                                         "no register values: module %s is not a QSPI of the chip" % snap.get("module")),
                    "SpiLabModuleClockHz": (snap.get("fQspiHz") or None, "fQSPI = %s" % (hz_text(snap["fQspiHz"]) if snap.get("fQspiHz") else "0 (not set)"),
                                            "the snapshot reports no module clock")}
    imgvals = {}
    if idec is not None:
        imgvals = {"SpiLabModule": ("Module", idec["module"]), "SpiLabMisoSelect": ("MisoSelect", idec["miso"])}
    for param, area, title in (("SpiLabModule", "Pins", "SPI module"), ("SpiLabMisoSelect", "Pins", "MISO select (PISEL.MRIS)"),
                               ("SpiLabModuleClockHz", "Clock", "SPI module clock")):
        rows = []
        if arx is not None:
            got = arx["driver"].get(param)
            rows.append(Row("ARXML", "%s = %s" % (param, got if got is not None else "(not set)"), "ok" if to_int(got) == wanted[param] else "bad"))
        if snap is not None:
            v, text, why = snapvals[param]
            rows.append(Row("snapshot", text, "ok" if v == wanted[param] else "nm" if v is None else "bad",
                            {"SpiLabModule": "Spi_Config.Module", "SpiLabMisoSelect": "PISEL.MRIS", "SpiLabModuleClockHz": "the module clock"}[param], why=why))
        if param in imgvals:
            fld, v = imgvals[param]
            rows.append(Row("image", "%s 0x%08X: Spi_Config.%s = %d" % (imgname, idec["faddr"][fld], fld, v), "ok" if v == wanted[param] else "bad"))
        if rows:
            exp = "%d" % wanted[param] if param != "SpiLabModuleClockHz" else "%d Hz" % wanted[param]
            F.append(Finding("Board", area, title, PIN_CITE, "%s on %s" % (exp, mcu["name"]), rows))
    if modules is not None:
        problems = [p for p in spi_wiring_problems(modules, vs) if not re.search(r"/SpiLab(Module|MisoSelect|ModuleClockHz): ", p)]
        for p in problems:
            F.append(Finding("Board", "Pins", "SPI and side pins (step 8)", PIN_CITE,
                             "the pins and levels the board needs", [Row("ARXML", p, "bad")]))
        if not problems:
            F.append(Finding("Board", "Pins", "SPI pins and side lines routed", PIN_CITE, "", [Row("ARXML", "all pins as the board needs", "ok")]))
    return F


def hex_findings(img):
    """The ELF = HEX rule: every byte of the ELF's loadable data is in the HEX at the same address, and the HEX has nothing else."""
    diff = img.compare()
    en, hn = img.elf.name, img.hex.name
    if diff is None:
        row = Row("image", "%s: %d bytes, identical to %s" % (hn, len(img.hex.mem), en), "ok")
    else:
        a, e, h, n = diff
        show = lambda v: "0x%02X" % v if v is not None else "no byte"
        row = Row("image", "%s 0x%08X: %s, %s has %s (%d byte%s differ%s)" % (hn, a, show(h), en, show(e), n, "" if n == 1 else "s", "s" if n == 1 else ""), "bad", layer="stale HEX")
    return [Finding("Board", "Image", "ELF and HEX contents identical", "", "every byte of %s in %s, and no other byte" % (en, hn), [row])]


def check(sources):
    """sources: {"vs": the variant set, "arxml": read_arxml result or None, "snapshot": the snapshot dict or None, "image": an
    image.Image (the ELF, its HEX or None, the layout) or None}. Returns the list of Findings (ok ones included), in report order: the board (pins, clock, snapshot header), the
    generator's rejection, then the devices."""
    vs, modules, snap = sources["vs"], sources.get("arxml"), sources.get("snapshot")
    F = []
    for source, path, why in sources.get("damaged", []):   # a file that exists but cannot be read is an error, not a skipped source
        F.append(Finding("Board", "Sources", "%s cannot be read" % source, "", "a readable %s file" % source,
                         [Row(source, "%s: %s" % (path, why), "bad", layer="the %s file" % source)]))
    chips = chipspec.chips_of(vs)
    board_cs = {k: cs for k, _, cs in chips}
    arx = decode_arxml(modules, vs) if modules is not None else None
    from_arxml = {k for k in board_cs if arx is not None and k in arx["devices"]}
    cs_used = {k: (arx["devices"][k]["cs"] if k in from_arxml else board_cs[k]) for k in board_cs}
    sn = None
    if snap is not None:
        try:
            if not isinstance(snap, dict):
                raise TypeError("the JSON is not an object")
            sn = decode_snapshot(snap, vs, cs_used)
            board_findings(vs, None, None, snap)   # reads the header fields the board rules need
            snapshot_findings(snap, vs)
        except (KeyError, TypeError, AttributeError, IndexError, ValueError) as e:
            F.append(Finding("Board", "Sources", "snapshot malformed: %s %s" % (type(e).__name__, e), "", "a snapshot of the format in tools/snapshot/main.c",
                             [Row("snapshot", "cannot read the snapshot (%s)" % e, "bad", layer="the snapshot file")]))
            snap = sn = None
    img, idec = sources.get("image"), None
    if img is not None:
        try:
            idec = decode_image(img, vs)
        except imagemod.ImageError as e:
            F.append(Finding("Board", "Sources", "image cannot be read", "", "an image of the format in tools/image.py",
                             [Row("image", "%s: %s" % (img.elf.name, e), "bad", layer="the image file")]))
        if img.hex_error:   # a HEX that exists but cannot be read cannot be shown equal to the ELF
            hname = os.path.basename(img.hex_path) if img.hex_path else "config.hex"
            F.append(Finding("Board", "Image", "ELF and HEX contents identical", "", "every byte of %s in %s, and no other byte" % (img.elf.name, hname),
                             [Row("image", "%s cannot be read: %s" % (hname, img.hex_error), "bad", layer="stale HEX")]))
        elif img.hex is not None and img.elf.segments:
            F += hex_findings(img)
    F += board_findings(vs, modules, arx, snap, idec, img.elf.name if img is not None else "config.elf")
    if snap is not None:
        F += snapshot_findings(snap, vs)
    if arx is not None and arx["errors"]:
        return F + generator_findings(arx["errors"])

    for key, spec, cs in chips:
        label = LABEL[key]
        A = arx["devices"].get(key) if arx is not None else None
        S, W = sn["devices"][key] if sn is not None else (None, None)
        I = None
        if idec is not None:
            if A is not None:
                I = idec["devices"][A["idx"]] if A["idx"] < len(idec["devices"]) else None
            else:
                I = next((d for d in idec["devices"] if d["cs"] == cs), None)
            if I is None:
                F.append(Finding(label, "Wiring", "device not in the image", "Board §4", "a Spi_Devices entry for the device",
                                 [Row("image", "%s: no Spi_Devices entry for the device (the image holds %d devices)" % (img.elf.name, len(idec["devices"])), "bad")]))
        if arx is not None and A is None:
            F.append(Finding(label, "Wiring", "device %s is not configured" % chipspec.DEVICE_OF_CHIP[key], "Board §4",
                             "a SpiExternalDevice %s on CS%d" % (chipspec.DEVICE_OF_CHIP[key], cs),
                             [Row("ARXML", "no SpiExternalDevice %s" % chipspec.DEVICE_OF_CHIP[key], "bad")]))
        # the line the snapshot is read on: the ARXML's, else (no ARXML or no device) the board's, which is not shown without --reveal
        if key in from_arxml:
            line_name, line_detail = "CS%d" % cs_used[key], ""
        else:
            line_name, line_detail = "the device's chip-select line", "CS%d" % cs
        if sn is not None:
            if S is None:
                F.append(Finding(label, "Wiring", "no BACONENTRY for the device", "Board §4", "the driver selects the device on CS%d" % cs,
                                 [Row("snapshot", "no BACONENTRY with CS = %s (the driver never selected the device, or no registers)" % (
                                     cs_used[key] if key in from_arxml else "its line"), "nm", detail=line_detail)]))
            if W is None:
                F.append(Finding(label, "Wiring", "no frame for the device", "Board §4", "frames on CS%d" % cs,
                                 [Row("wire", "no frame seen on %s (the driver never transmitted to the device)" % line_name, "nm", detail=line_detail)]))
        # Wiring: the CS line
        rows = []
        if A is not None:
            rows.append(Row("ARXML", A["txt"]["cs"], "ok" if A["cs"] == cs else "bad"))
        if I is not None:
            rows.append(Row("image", I["txt"]["cs"], "ok" if I["cs"] == cs else "bad"))
        if S is not None:
            rows.append(Row("snapshot", S["txt"]["cs"], "ok" if S["bacon_cs"] == cs else "bad", "BACONENTRY.CS"))
        if W is not None:
            rows.append(Row("wire", W["txt"]["cs"], "ok" if W["cs"] == cs else "bad", "the frame on CS%d" % W["cs"]))
        if rows:
            F.append(Finding(label, "Wiring", "chip-select line", "Board §4", "CS%d" % cs, rows))
        # Frame and Timing
        for rkey, area, title, ck, expected, judge in rules(spec):
            rows = [Row(sname, rec["txt"][rkey], judge(rec, sname), rec["where"].get(rkey, ""))
                    for sname, rec in (("ARXML", A), ("image", I), ("snapshot", S), ("wire", W)) if rec is not None and rkey in rec["txt"]]
            if rows:
                F.append(Finding(label, area, title, short_cite(spec, ck), expected, rows))
        # Sources: the registers agree with the measured frame, the ARXML agrees with the snapshot
        for rkey, title in AGREE:
            present = [(n, r) for n, r in (("ARXML", A), ("image", I), ("snapshot", S), ("wire", W)) if r is not None and rkey in r["txt"]]
            if len(present) < 2:
                continue
            rows, vals = [], {}
            for n, r in present:   # the image and the registers are compared with the ARXML (else the image), the wire with the registers
                v = vals[n] = value_of(r, rkey)
                order = {"image": ("ARXML",), "snapshot": ("ARXML", "image"), "wire": ("snapshot", "ARXML", "image")}.get(n, ())
                prev = next((vals[o] for o in order if vals.get(o) is not None), None)
                st = "nm" if v is None else "ok" if prev is None else agree(rkey, n, v, prev)
                rows.append(Row(n, r["txt"][rkey], st, r["where"].get(rkey, "")))
            F.append(Finding(label, "Sources", "%s agrees across the sources" % title, "", "the same value in every source", rows))
        if A is not None and I is not None and A["windows"]:   # the jobs of the device, in table order
            same = [a[1] for a in A["windows"]] == [i[1] for i in I["windows"]]
            F.append(Finding(label, "Sources", "job window sizes agree across the sources", "", "the same windows per job in every source",
                             [Row("ARXML", A["txt"]["window"], "ok"), Row("image", I["txt"]["window"], "ok" if same else "bad")]))
        for n, r in (("ARXML", A), ("wire", W)):
            if r is not None and "window" in r["txt"] and n == "wire" and A is not None and A["windows"]:
                ok = any(r["windows"][0][1][0] in o for _, o in A["windows"])
                F.append(Finding(label, "Sources", "window size agrees across the sources", "", "a window size of one of the device's jobs",
                                 [Row("ARXML", A["txt"]["window"], "ok"),
                                  Row("wire", r["txt"]["window"], "ok" if ok else "bad", "a frame no job of the ARXML sends")]))

    # the SPI traffic: interrupt routing (snapshot) and the bus load estimate (ARXML, image)
    if arx is not None and snap is not None:
        F += routing_findings(arx, snap)
    if arx is not None:
        F += load_findings(arx, idec, img.elf.name if img is not None else "config.elf")
    # CS lines nobody is configured on
    if sn is not None:
        used = set(cs_used.values())
        for cs, line in sorted(sn["lines"].items()):
            if cs not in used:
                F.append(Finding("Board", "Wiring", "traffic on CS%d, no device there" % cs, "Board §4", "frames only on CS %s" % ", ".join(str(c) for c in sorted(used)),
                                 [Row("snapshot", "BACONENTRY / frame on CS%d" % cs, "bad", "BACONENTRY.CS")]))
    return F


# ----------------------------------------------------------------------------- command line
def build_module():
    import build   # noqa: E402  (tools/build.py: test_arxml, the same fixture the tests use)
    return build


def rel_path(p):
    try:
        return os.path.relpath(p, ROOT) if os.path.abspath(p).startswith(ROOT) else p
    except ValueError:   # another drive
        return p


def load_sources(args):
    notes, skipped = [], []
    try:
        vs = load_set(args.test_mcu or args.variant or default_set(FLAVOR))
    except VariantError as e:
        sys.exit("ERROR " + str(e).replace("\n", "\nERROR "))
    arxml = args.arxml
    if arxml is None:
        arxml = build_module().test_arxml(FLAVOR, args.test_mcu) if args.test_mcu else os.path.join(ROOT, "config", FLAVOR, "Mcal.arxml")
    snapf = args.snapshot or os.path.join(ROOT, "build", FLAVOR, "snapshot.json")
    src = {"vs": vs, "arxml": None, "snapshot": None, "image": None}
    src["damaged"] = []

    def damaged(source, path, why):
        src["damaged"].append((source, rel_path(path), why))

    if not os.path.exists(arxml):
        notes.append("NOTE ARXML skipped: no such file %s" % arxml)
        skipped.append("ARXML")
    else:
        try:
            src["arxml"] = read_arxml(arxml)
        except Exception as e:   # noqa: BLE001 - any unreadable file is an error finding with its reason
            damaged("ARXML", arxml, "%s: %s" % (type(e).__name__, e))
    if not os.path.exists(snapf):
        notes.append("NOTE snapshot skipped: no such file %s; run: python tools/build.py snapshot" % snapf)
        skipped.append("snapshot")
    else:
        try:
            with open(snapf, encoding="utf-8") as f:
                src["snapshot"] = json.load(f)
        except (OSError, ValueError) as e:   # ValueError includes JSON errors and bad encodings
            damaged("snapshot", snapf, str(e))
    elf = args.image or os.path.join(ROOT, "build", FLAVOR, "image", "config.elf")
    if not os.path.exists(elf):
        notes.append("NOTE image skipped: no such file %s; run: python tools/build.py image" % rel_path(elf))
        skipped.append("image")
    else:
        try:
            img = imagemod.Image.load(elf, args.hex)
            src["image"] = img
            if img.hex_error:
                notes.append("NOTE image: %s (the HEX %s is reported by the ELF = HEX rule)" % (rel_path(elf), "named by --hex" if args.hex else "next to it"))
            elif img.hex is None:
                notes.append("NOTE config.hex not found next to %s (or give --hex F): ELF = HEX not checked; run: python tools/build.py image" % rel_path(elf))
                skipped.append("HEX")
            else:
                notes.append("NOTE image: %s with %s%s" % (rel_path(elf), rel_path(img.hex_path), " (--hex)" if args.hex else " next to it"))
        except (OSError, ValueError, imagemod.ImageError) as e:
            damaged("image", elf, str(e))
    return src, notes, skipped


def main(argv=None):
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description="MCAL lab configuration checker")
    ap.add_argument("--variant", help="variant set, e.g. aurix-2 or seed:7:aurix (default aurix-1)")
    ap.add_argument("--test-mcu", help="the reference test setup on this MCU variant: the fixture configuration moved onto it")
    ap.add_argument("--arxml", help="default config/aurix/Mcal.arxml (with --test-mcu: the fixture of that board)")
    ap.add_argument("--snapshot", help="default build/aurix/snapshot.json")
    ap.add_argument("--image", help="the configuration image, config.elf; the HEX is config.hex next to it unless --hex says otherwise "
                    "(default build/aurix/image/config.elf: python tools/build.py image)")
    ap.add_argument("--hex", help="the Intel HEX of the image (default: config.hex next to the ELF)")
    ap.add_argument("--reveal", action="store_true", help="also print the expected values")
    args = ap.parse_args(argv)
    if args.test_mcu and args.variant:
        sys.exit("ERROR give --variant or --test-mcu, not both")
    src, notes, skipped = load_sources(args)
    for n in notes:
        print(n)
    if src["arxml"] is None and src["snapshot"] is None and src["image"] is None and not src["damaged"]:
        print("RESULT checker (%s): no source to check" % src["vs"]["name"])
        return 2
    findings = check(src)
    text = render(findings, args.reveal)
    if text:
        print(text)
    errors, warnings = count(findings)
    part = " (partial: %s skipped)" % ", ".join(skipped) if skipped else ""
    print("RESULT checker (%s)%s: %d errors, %d warnings" % (src["vs"]["name"], part, errors, warnings))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
