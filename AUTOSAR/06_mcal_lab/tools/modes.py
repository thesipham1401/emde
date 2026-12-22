"""modes.py - the ECU's modes on the OS (integration lab I6, step 24): Requirements §7 and the scripted run that checks them.

The application on the OS has an ignition input, KL15 (P00.8, the board's Kl15Switch: closed = on). BswM (bswm/, configured by the
BswM module) runs the ECU's life: with KL15 on the ECU runs; once KL15 has been off for the post-run the ECU stops its SPI
traffic and shuts down (EcuM_GoDownHaltPoll: ShutdownOS, then the TCAN2451 cuts VCC1); a CAN wake-up boots it again.

SCRIPT is step 24's run: KL15 and the CAN bus driven at set times (os_app.exe --at). analyze() reads the run's events, problems()
holds them against §7 and report() formats them for 'build.py modes'. Standard library only.
"""
import json

KL15_PIN = "P00.8"
KL15_DEBOUNCE_MS = 20      # Modes_Kl15Request: three equal samples, one per 10 ms (the first counts)
POST_RUN_MS = 500          # §7: KL15 off this long before the ECU begins to shut down
SLEEP_MARGIN_MS = 60       # §7: then it is off (VCC1) within this: the debounce, Comms stopping, the shutdown itself
WAKE_BOOT_MS = 10          # a CAN wake-up boots the MCU within this (the TCAN2451 turns VCC1 on, the MCU leaves reset)
RUN_MS = 2500

_OFF = '{"cmd":"switch","pin":"%s","closed":false}' % KL15_PIN
_ON = '{"cmd":"switch","pin":"%s","closed":true}' % KL15_PIN
_WUP = '{"cmd":"wup"}'
# (ms, command, why): KL15 off briefly (no sleep), off for good (sleep), a wake-up with KL15 still off (sleep again), then
# KL15 on and a wake-up (the ECU runs to the end)
SCRIPT = [
    (200, _OFF, "KL15 off"),
    (400, _ON, "KL15 on again before the post-run ends: no sleep"),
    (600, _OFF, "KL15 off for good: the ECU sleeps after the post-run"),
    (1400, _WUP, "a CAN wake-up with KL15 still off: the ECU boots and sleeps again"),
    (2100, _ON, "KL15 on while the ECU sleeps"),
    (2150, _WUP, "a CAN wake-up: the ECU boots and runs to the end"),
]


def script_args(script=None):
    """The os_app.exe arguments of the script."""
    out = []
    for ms, cmd, _why in script or SCRIPT:
        out += ["--at", str(ms), cmd]
    return out


def analyze(lines, ms=RUN_MS):
    """lines: the run's stdout lines. Returns a dict: timeline (t, what, text), boots, offs (power off times), downs (ecumDown),
    episodes (each time KL15 was off while the ECU was up: start, end, cause of the end), bswm (meta per boot, main seen per boot),
    warns, dets, oserrs, ms."""
    res = {"ms": ms, "timeline": [], "boots": [0], "offs": [], "downs": [], "episodes": [], "warns": [], "dets": [], "oserrs": [],
           "bswmMeta": [], "bswmMain": [], "wakes": []}
    kl15 = True          # the OS board's Kl15Switch starts closed
    powered = True
    off_since = None     # KL15 off while powered: since when (the switch, or the boot that found it off)
    cur_meta, cur_main = None, False

    def add(t, what, text):
        res["timeline"].append({"t": t, "what": what, "text": text})

    def end_episode(t, cause):
        nonlocal off_since
        if off_since is not None:
            res["episodes"].append({"start": off_since, "end": t, "cause": cause})
            off_since = None

    for line in lines:
        try:
            ev = json.loads(line)
        except ValueError:
            continue
        t, ty = ev.get("t", 0), ev.get("type")
        if ty == "switch" and ev.get("pin") == KL15_PIN:
            kl15 = bool(ev.get("closed"))
            add(t, "kl15", "KL15 %s" % ("on" if kl15 else "off"))
            if kl15:
                end_episode(t, "on")
            elif powered and off_since is None:
                off_since = t
        elif ty == "power":
            if ev.get("state") == "off":
                powered = False
                res["offs"].append(t)
                add(t, "off", "VCC1 off: " + ev.get("text", ""))
                end_episode(t, "off")
            else:
                powered = True
                add(t, "on", "VCC1 on: " + ev.get("text", ""))
        elif ty == "boot":
            res["boots"].append(t)
            res["bswmMeta"].append(cur_meta)
            res["bswmMain"].append(cur_main)
            cur_meta, cur_main = None, False
            add(t, "boot", "boot %d" % ev.get("n", len(res["boots"])))
            if not kl15 and off_since is None:
                off_since = t   # the ECU came up with KL15 off: the post-run counts from the boot
        elif ty == "partner":
            res["wakes"].append(t)
            add(t, "wup", "CAN wake-up pattern on the bus")
        elif ty == "bswmMeta":
            cur_meta = ev
        elif ty == "bswm":
            e = ev.get("ev")
            if e == "main":
                cur_main = True
            elif e == "mode":
                add(t, "mode", "%s = %s" % (ev.get("port"), ev.get("text")))
            elif e == "rule":
                add(t, "rule", "%s %s" % (ev.get("rule"), ev.get("result")))
            elif e == "action":
                add(t, "action", "%s%s" % (ev.get("action"), "" if ev.get("ok", 1) else " E_NOT_OK"))
        elif ty == "ecumDown":
            res["downs"].append(t)
            add(t, "down", "EcuM_GoDownHaltPoll: target %s" % ev.get("target"))
        elif ty == "osDown":
            add(t, "osdown", "ShutdownOS")
        elif ty == "warn":
            res["warns"].append(ev)
            add(t, "warn", ev.get("text", ""))
        elif ty == "det":
            res["dets"].append(ev)
            add(t, "det", "Det: %s %s" % (ev.get("api"), ev.get("error")))
        elif ty == "oserr":
            res["oserrs"].append(ev)
        elif ty == "end":
            ms = t / 1e6
    res["bswmMeta"].append(cur_meta)
    res["bswmMain"].append(cur_main)
    end_episode(ms * 1e6, "end")
    res["ms"] = ms
    return res


def problems(res):
    """The failures of step 24 against §7 Modes."""
    out = []
    end_ns = res["ms"] * 1e6
    for i, meta in enumerate(res["bswmMeta"]):
        up_from = res["boots"][i] if i < len(res["boots"]) else 0
        if meta is None:
            if i == 0:
                out.append("BswM never started (no bswmMeta event): EcuM_StartupTwo calls BswM_Init; does Task_Init run?")
            continue
        if not meta.get("configured"):
            out.append("BswM has no configuration (no BswM module): nothing runs the ECU's modes, it never sleeps")
            break
        down = next((x for x in res["offs"] if x > up_from), end_ns)
        if not res["bswmMain"][i] and down - up_from > 50e6:
            out.append("boot at %.1f ms: BswM_MainFunction never ran (no 'main' event): BswM's timers do not count and its deferred "
                       "requests are never arbitrated; a task must call it every BswMMainFunctionPeriod" % (up_from / 1e6))
    for ep in res["episodes"]:
        start, end = ep["start"], ep["end"]
        need_from, need_to = start + POST_RUN_MS * 1e6, start + (POST_RUN_MS + SLEEP_MARGIN_MS) * 1e6
        if ep["cause"] == "off":
            if end < need_from:
                out.append("KL15 off at %.1f ms: the ECU slept at %.1f ms, %.0f ms later; §7 keeps it running for the %d ms post-run" % (
                    start / 1e6, end / 1e6, (end - start) / 1e6, POST_RUN_MS))
            elif end > need_to:
                out.append("KL15 off at %.1f ms: the ECU slept at %.1f ms, %.0f ms later; §7: within %d ms" % (
                    start / 1e6, end / 1e6, (end - start) / 1e6, POST_RUN_MS + SLEEP_MARGIN_MS))
        elif end > need_to:   # KL15 still off well past the post-run, and no sleep
            down = next((d for d in res["downs"] if start <= d <= end), None)
            why = (" (EcuM_GoDownHaltPoll ran at %.1f ms but VCC1 stayed on: see the warnings)" % (down / 1e6)) if down else ""
            out.append("KL15 off at %.1f ms: the ECU was still awake at %.1f ms; §7: asleep within %d ms%s" % (
                start / 1e6, need_to / 1e6, POST_RUN_MS + SLEEP_MARGIN_MS, why))
    for off in res["offs"]:
        if not any(ep["end"] == off and ep["cause"] == "off" for ep in res["episodes"]):
            out.append("the ECU slept at %.1f ms with KL15 on: §7 keeps it running while KL15 is on" % (off / 1e6))
    for d in res["downs"]:
        if not any(d <= o <= d + 5e6 for o in res["offs"]):
            out.append("EcuM_GoDownHaltPoll at %.1f ms: the ECU did not power off (the OS is down, the ECU stays on doing nothing)" % (d / 1e6))
    for w in res["wakes"]:
        prev_off = max([o for o in res["offs"] if o <= w], default=None)
        prev_boot = max([b for b in res["boots"] if b <= w], default=0)
        if prev_off is not None and prev_off > prev_boot:   # asleep when the pattern came
            if not any(w <= b <= w + WAKE_BOOT_MS * 1e6 for b in res["boots"]):
                out.append("the CAN wake-up at %.1f ms did not boot the ECU within %d ms" % (w / 1e6, WAKE_BOOT_MS))
    for w in res["warns"][:5]:
        out.append("warning at %.3f ms: %s" % (w["t"] / 1e6, w["text"]))
    for d in res["dets"][:3]:
        out.append("Det error at %.3f ms: %s %s" % (d["t"] / 1e6, d.get("api"), d.get("error")))
    for e in res["oserrs"][:3]:
        out.append("OS error at %.3f ms: %s %s" % (e["t"] / 1e6, e.get("service"), e.get("error")))
    return out


def sleeps(res):
    """Rows of the sleep table: (KL15 off since, why it ended, after ms, required, result)."""
    rows = []
    for ep in res["episodes"]:
        dur = (ep["end"] - ep["start"]) / 1e6
        if ep["cause"] == "off":
            ok = POST_RUN_MS <= dur <= POST_RUN_MS + SLEEP_MARGIN_MS
            rows.append((ep["start"], "asleep at %.1f ms" % (ep["end"] / 1e6), dur, ok))
        elif ep["cause"] == "on":
            ok = dur < POST_RUN_MS + SLEEP_MARGIN_MS
            rows.append((ep["start"], "KL15 on at %.1f ms" % (ep["end"] / 1e6), dur, ok))
        else:
            ok = dur <= POST_RUN_MS + SLEEP_MARGIN_MS
            rows.append((ep["start"], "run ended, awake", dur, ok))
    return rows


SHOWN = ("kl15", "boot", "wup", "on", "off", "down", "rule", "action", "warn", "det")


def timeline_rows(res):
    """The shown events as (t, text, count, last t): an event that comes again with nothing shown in between is one row."""
    rows = []
    for e in res["timeline"]:
        if e["what"] not in SHOWN:
            continue
        if rows and rows[-1][1] == e["text"]:
            rows[-1][2] += 1
            rows[-1][3] = e["t"]
        else:
            rows.append([e["t"], e["text"], 1, e["t"]])
    return [tuple(r) for r in rows]


def report(res, reasons=True):
    """The lines of 'build.py modes'. reasons False: the verdict without the reasons (a scenario's puzzle)."""
    out = ["Modes (I6; §7: KL15 off for %d ms -> asleep within %d ms; KL15 on -> running; a CAN wake-up boots the ECU)" % (
        POST_RUN_MS, POST_RUN_MS + SLEEP_MARGIN_MS)]
    out.append("  script: " + "; ".join("%d ms %s" % (ms, why.split(":")[0]) for ms, _c, why in SCRIPT))
    out.append("  %10s  %s" % ("ms", "event"))
    for t, text, n, last in timeline_rows(res):
        out.append("  %10.3f  %s" % (t / 1e6, text) + ("  (%d times, the last at %.3f ms)" % (n, last / 1e6) if n > 1 else ""))
    out.append("  KL15 off since   until                     after ms  result")
    for start, until, dur, ok in sleeps(res):
        out.append("  %10.1f ms   %-24s %9.1f  %s" % (start / 1e6, until, dur, "PASS" if ok else "FAIL"))
    p = problems(res)
    out.append("  modes against §7: %s" % ("PASS" if not p else "FAIL"))
    if reasons:
        out += ["    " + x for x in p]
    return out
