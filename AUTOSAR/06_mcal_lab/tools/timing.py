"""timing.py - the timing requirements of the application on the OS (integration lab, I1) and the report of a run.

RUNNABLES is §5 Timing of the Requirements page; app/os/Runnables.h holds the same values as C (a Python test checks that the
two agree). analyze() reads the JSON events of a run of the OS application (os_app.exe --events) and evaluates them;
report() formats the result for 'build.py timing'; problems() gives the failures of steps 19 and 20. Standard library only.
"""
import json

RUNNABLES = [
    # name,              period_us, deadline_us, cost_us, what it does
    ("RE_Ctrl_5ms",       5000,      1000,        400,    "a control loop stand-in: computes for its whole cost"),
    ("RE_Comms_10ms",     10000,     1000,        0,      "Comms_MainFunction: starts the SPI items that are due (§4)"),
    ("RE_DoorLock_10ms",  10000,     5000,        50,     "DoorLock_MainFunction: switch debounce and the LED"),
    ("RE_Diag_100ms",     100000,    50000,       4000,   "a diagnostic job stand-in: long, rare, not urgent"),
]
LOAD_BUDGET_PCT = 60.0   # CPU load (tasks and ISRs) in every 10 ms window
WINDOW_MS = 10
RUN_MS = 1000            # the steps' run


def analyze(lines, ms):
    """lines: the program's stdout lines; ms: the run's length. Returns a dict: meta, stats (the last osStats), oserrs, warns,
    runnables (per runnable: name, period, deadline, runs, expected, respMax, misses), tasks, isrs, load, ended."""
    meta, stats, oserrs, warns, other = None, None, [], [], []
    for line in lines:
        try:
            ev = json.loads(line)
        except ValueError:
            other.append(line)
            continue
        t = ev.get("type")
        if t == "osMeta":
            meta, stats = ev, None   # a new StartOS (a reboot): its statistics start again
        elif t == "osStats":
            stats = ev
        elif t == "oserr":
            oserrs.append(ev)
        elif t == "warn":
            warns.append(ev)
    res = {"meta": meta, "stats": stats, "oserrs": oserrs, "warns": warns, "other": other, "ms": ms,
           "runnables": [], "tasks": [], "isrs": [], "load": None}
    if meta is None or stats is None:
        return res
    span_ms = (stats["t"] - meta["t"]) / 1e6
    for i, r in enumerate(meta["runnables"]):
        s = stats["runs"][i] if i < len(stats["runs"]) else {"runs": 0, "miss": 0, "respMax": 0}
        res["runnables"].append({"name": r["name"], "periodUs": r["periodUs"], "deadlineUs": r["deadlineUs"], "runs": s["runs"],
                                 "expected": int(span_ms * 1000 // r["periodUs"]), "respMax": s["respMax"], "misses": s["miss"]})
    for i, t in enumerate(meta["tasks"]):
        s = stats["tasks"][i]
        res["tasks"].append(dict(t, **s))
    for i, t in enumerate(meta["isrs"]):
        s = stats["isrs"][i]
        res["isrs"].append(dict(t, **s))
    res["load"] = stats["load"]
    res["span_ms"] = span_ms
    return res


def run_count_ok(r):
    """Once per period: the run's edges may cut one off."""
    return abs(r["runs"] - r["expected"]) <= 1


def problems(res, step):
    """The failures of step 19 (the application runs on the OS) or 20 (it meets §5 Timing)."""
    out = []
    if res["meta"] is None:
        return ["the OS never started (no osMeta event): StartOS returned at once? Look at the warnings above"]
    if res["stats"] is None:
        return ["the OS started but reported no statistics: the run stopped early?"]
    if step == 19:
        for e in res["oserrs"]:
            out.append("OS error at %.3f ms: %s %s: %s" % (e["t"] / 1e6, e["service"], e["error"], e["text"]))
            if len(out) >= 5:
                out.append("... %d OS errors in all" % len(res["oserrs"]))
                break
        for r in res["runnables"]:
            if r["runs"] == 0:
                out.append("%s never ran: call it from a TASK() in app/os/Tasks.c, in a task an alarm activates" % r["name"])
            elif not run_count_ok(r):
                out.append("%s ran %d times in %.0f ms, but it runs once per %g ms (%d times)" % (
                    r["name"], r["runs"], res["span_ms"], r["periodUs"] / 1000.0, r["expected"]))
        return out
    for t in res["tasks"]:
        if t["lost"]:
            out.append("%s lost %d activation(s) (E_OS_LIMIT): a job was still running or ready when its next activation came" % (t["name"], t["lost"]))
    for r in res["runnables"]:
        if r["misses"]:
            out.append("%s missed its deadline %d time(s): response up to %.3f ms, deadline %.3f ms" % (
                r["name"], r["misses"], r["respMax"] / 1e6, r["deadlineUs"] / 1000.0))
        elif not run_count_ok(r):
            out.append("%s ran %d times, expected %d (once per %g ms)" % (r["name"], r["runs"], r["expected"], r["periodUs"] / 1000.0))
    if res["load"]["max"] > LOAD_BUDGET_PCT * 100:
        out.append("CPU load reached %.1f %% in a %d ms window, the budget is %g %%" % (res["load"]["max"] / 100.0, WINDOW_MS, LOAD_BUDGET_PCT))
    return out


def us(ns):
    return "%.1f" % (ns / 1e3)


def report(res):
    """The lines of 'build.py timing'."""
    out = []
    if res["meta"] is None or res["stats"] is None:
        out.append("no OS statistics: " + (problems(res, 20)[0]))
        return out
    span = res["span_ms"] * 1e6 or 1
    out.append("Tasks (a higher priority runs first; times in us)")
    out.append("  %-14s %4s %-5s %5s %4s %5s %9s %9s %6s" % ("task", "prio", "sched", "act", "lost", "pre", "exec max", "resp max", "CPU %"))
    for t in sorted(res["tasks"], key=lambda t: -t["prio"]):
        out.append("  %-14s %4d %-5s %5d %4d %5d %9s %9s %6.1f" % (t["name"], t["prio"], t["sched"], t["act"], t["lost"], t["pre"],
                                                              us(t["execMax"]), us(t["respMax"]), 100.0 * t["exec"] / span))
    out.append("ISRs (times in us)")
    out.append("  %-14s %-10s %4s %6s %9s %6s" % ("isr", "source", "prio", "count", "exec max", "CPU %"))
    for i in res["isrs"]:
        out.append("  %-14s %-10s %4d %6d %9s %6.2f" % (i["name"], i["source"], i["prio"], i["n"], us(i["execMax"]), 100.0 * i["exec"] / span))
    out.append("Runnables against §5 Timing (times in us)")
    out.append("  %-17s %8s %9s %9s %6s %7s  %s" % ("runnable", "period", "deadline", "resp max", "runs", "misses", "result"))
    for r in res["runnables"]:
        ok = r["misses"] == 0 and run_count_ok(r)
        out.append("  %-17s %8d %9d %9s %6d %7d  %s" % (r["name"], r["periodUs"], r["deadlineUs"], us(r["respMax"]), r["runs"], r["misses"],
                                                        "PASS" if ok else "FAIL"))
    load = res["load"]
    out.append("CPU load per %d ms window: max %.1f %%, average %.1f %% (budget %g %%): %s" % (
        WINDOW_MS, load["max"] / 100.0, load["avg"] / 100.0, LOAD_BUDGET_PCT, "PASS" if load["max"] <= LOAD_BUDGET_PCT * 100 else "FAIL"))
    if res["oserrs"]:
        out.append("OS errors: %d" % len(res["oserrs"]))
        for e in res["oserrs"][:10]:
            out.append("  %.3f ms  %s %s: %s" % (e["t"] / 1e6, e["service"], e["error"], e["text"]))
    else:
        out.append("OS errors: none")
    return out
