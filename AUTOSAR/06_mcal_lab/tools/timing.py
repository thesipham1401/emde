"""timing.py - the timing, shared-data, ISR, stack and start-up requirements of the application on the OS (integration lab,
I1–I4) and the report of a run.

RUNNABLES is §5 Timing of the Requirements page; app/os/Runnables.h holds the same values as C (a Python test checks that the
two agree). analyze() reads the JSON events of a run of the OS application (os_app.exe --events) and evaluates them;
report() formats the result for 'build.py timing'; problems() gives the failures of steps 19 to 23. Standard library only.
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
# I2: the shared data and the lock budgets (app/os/Runnables.h OS_APP_DATA, OS_APP_INT_LOCK_BUDGET_US, OS_APP_RESOURCE_BUDGET_US)
SHARED_DATA = [
    # name,      writer,                        readers,       exclusive area
    ("DiagData", "RE_Diag_100ms (8 words, 80 us)", "RE_Ctrl_5ms", "EA_DiagData"),
    ("Sample",   "the Gpt 10 ms interrupt (4 words, 8 us)", "RE_Ctrl_5ms", "EA_Sample"),
]
INT_LOCK_BUDGET_US = 20
RESOURCE_BUDGET_US = 200
# I3: ISR latency and stacks (app/os/Runnables.h OS_APP_DMA_LATENCY_US, OS_APP_STACK_*)
ISR_LATENCY_US = {"IsrSpiDmaRx": 5}   # worst case from its request to its start
STACK_USE = [
    # what,               bytes on top of the OS's frame (task 96, ISR 64)
    ("RE_Ctrl_5ms",       240),
    ("RE_Comms_10ms",     304),
    ("RE_DoorLock_10ms",  112),
    ("RE_Diag_100ms",     448),
    ("Gpt 10 ms sampler", 48),
]
TASK_FRAME_BYTES, ISR_FRAME_BYTES = 96, 64
STACK_MARGIN_PCT = 20
STACK_BUDGET_BYTES = 2048
OS_STEPS = (19, 20, 21, 22, 23)
# I4: the start-up order (§6 Start-up of the Requirements page). Every init function of the lab's EcuM (tools/gen_config.py
# ECUM_ITEMS) runs once; (item, an item that must have run before it, why)
ECUM_ORDER = [
    ("Mcu.InitClock",          "Mcu.Init",               "the clock settings are in the configuration Mcu_Init takes"),
    ("Mcu.WaitPllLocked",      "Mcu.InitClock",          "Mcu_InitClock starts the PLL"),
    ("Mcu.DistributePllClock", "Mcu.WaitPllLocked",      "switching to a PLL that has not locked fails (MCU_E_PLL_NOT_LOCKED)"),
    ("Port.Init",              "Mcu.Init",               "the MCU driver comes first: it sets up the clocks of the peripherals"),
    ("Gpt.Init",               "Mcu.DistributePllClock", "GptChannelTickFrequency is the timer clock after the PLL clock is distributed"),
    ("Spi.Init",               "Port.Init",              "the SPI pins are Port's: until Port_Init they are plain GPIOs"),
    ("Spi.Init",               "Mcu.DistributePllClock", "the SPI baud rate is a division of the module clock, the PLL's after it is distributed"),
    ("DoorLock.Init",          "Port.Init",              "it drives the LED and reads the switch on the pins Port_Init sets up"),
    ("Comms.Init",             "Spi.Init",               "it brings the chips up over SPI (BoardUp_Init)"),
    ("Comms.Init",             "Port.Init",              "it drives the chips' RST and SYNC lines and reads nINT on the pins Port_Init sets up"),
    ("Rte.Start",              "Gpt.Init",               "it starts the Gpt 10 ms channel"),
]
ECUM_FIRST = "Det.Init"   # before every other: a development error reported before Det_Init is lost
ECUM_AFTER_STARTOS = ["Rte.Start"]   # the RTE starts once the OS runs: EcuMLabDriverInitListTwo (EcuM_StartupTwo, in a task)
ECUM_ITEMS = sorted({ECUM_FIRST} | {i for i, _a, _w in ECUM_ORDER} | {a for _i, a, _w in ECUM_ORDER})


def analyze(lines, ms):
    """lines: the program's stdout lines; ms: the run's length. Returns a dict: meta, stats (the last osStats), oserrs, warns,
    runnables (per runnable: name, period, deadline, runs, expected, respMax, misses), tasks, isrs, load, ended."""
    meta, stats, oserrs, warns, other, races = None, None, [], [], [], []
    ecum_meta, ecum = None, []   # I4: the init lists and the items that ran, each with whether StartOS had run before it
    for line in lines:
        try:
            ev = json.loads(line)
        except ValueError:
            other.append(line)
            continue
        t = ev.get("type")
        if t == "ecumMeta":
            ecum_meta, ecum, meta, stats, races = ev, [], None, None, []   # a new start-up (a reboot)
        elif t == "ecum":
            ecum.append(dict(ev, afterStartOS=meta is not None))
        elif t == "osMeta":
            meta, stats, races = ev, None, []   # a new StartOS (a reboot): its statistics start again
        elif t == "osStats":
            stats = ev
        elif t == "oserr":
            oserrs.append(ev)
        elif t == "race":
            races.append(ev)
        elif t == "warn":
            warns.append(ev)
    res = {"meta": meta, "stats": stats, "oserrs": oserrs, "warns": warns, "other": other, "ms": ms,
           "runnables": [], "tasks": [], "isrs": [], "load": None, "locks": [], "data": [], "races": races, "stacks": [],
           "ecumMeta": ecum_meta, "ecum": ecum}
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
    for i, lk in enumerate(meta.get("locks", [])):
        s = stats.get("locks", [])[i] if i < len(stats.get("locks", [])) else {"n": 0, "holdMax": 0}
        res["locks"].append(dict(lk, **s))
    for i, name in enumerate(meta.get("data", [])):
        s = stats.get("data", [])[i] if i < len(stats.get("data", [])) else {"acc": 0, "races": 0, "torn": 0}
        res["data"].append(dict(s, name=name))
    for i, st in enumerate(meta.get("stacks", [])):
        s = stats.get("stacks", [])[i] if i < len(stats.get("stacks", [])) else {"peak": 0}
        res["stacks"].append(dict(st, **s))
    res["load"] = stats["load"]
    res["span_ms"] = span_ms
    return res


def latency(res, isr):
    """The worst case from isr's request to its start (ns) and its parts [(what, ns)]: the longest lock that masks it (an
    interrupt lock: DisableAll/SuspendAll always, SuspendOS for category 2; a resource whose mask is above its priority), then
    every more urgent ISR once. The ISRs below it cannot delay it: they nest. Priorities are the real ones (hw: the SRPN the
    driver set), which may differ from the configured ones; SuspendOS masks everything up to the highest category 2 ISR."""
    def hw(i):
        return i.get("hw", i["prio"])
    top2 = max([hw(i) for i in res["isrs"] if i.get("cat", 2) == 2] or [0])
    blocks = []
    for lk in res["locks"]:
        masks = (lk["name"] == "AllInterrupts" or (lk["name"] == "OSInterrupts" and (isr.get("cat", 2) == 2 or hw(isr) <= top2)) or
                 (lk["kind"] == "res" and lk.get("mask", 0) > hw(isr)))
        if masks and lk["n"]:
            blocks.append((lk["name"] + " held", lk["holdMax"]))
    parts = [max(blocks, key=lambda b: b[1])] if blocks else []
    parts += [(o["name"], o["execMax"]) for o in res["isrs"] if o is not isr and hw(o) > hw(isr) and o["n"]]
    return sum(p[1] for p in parts), parts


def interrupt_stack_need(res):
    """Every ISR nested at once: the sum of what each used of the interrupt stack itself, and the parts."""
    parts = [(i["name"], i.get("stack", 0)) for i in res["isrs"] if i.get("stack", 0)]
    return sum(p[1] for p in parts), parts


def stack_need(res, st):
    """The bytes a stack must hold: its peak, and for the interrupt stack every ISR nested."""
    if st["name"] == "Interrupt stack":
        return max(st["peak"], interrupt_stack_need(res)[0])
    return st["peak"]


def stack_ok(res, st):
    return stack_need(res, st) * 100 <= st["size"] * (100 - STACK_MARGIN_PCT)


def lock_budget_us(lock):
    return INT_LOCK_BUDGET_US if lock["kind"] == "int" else RESOURCE_BUDGET_US


def run_count_ok(r):
    """Once per period: the run's edges may cut one off."""
    return abs(r["runs"] - r["expected"]) <= 1


def startup_problems(res):
    """Step 23: the start-up of the EcuM configuration against §6 Start-up."""
    out = []
    em = res.get("ecumMeta")
    if em is None:
        return ["EcuM_Init never ran (no ecumMeta event): app/os/main_os.c must call it"]
    if not em["configured"]:
        out.append("no EcuM module in config/aurix/Mcal.arxml: the drivers started in the lab's default order, all before StartOS "
                   "(add EcuMDriverInitListZero, EcuMDriverInitListOne and EcuMLabDriverInitListTwo; see the README, step 23)")
        return out
    ran = res["ecum"]
    pos = {}
    for k, e in enumerate(ran):
        pos.setdefault(e["item"], k)
    listed = {n: key for key, names in em["lists"].items() for n in names}
    for item in ECUM_ITEMS:
        if item in pos:
            continue
        if listed.get(item) == "Two":
            out.append("%s never ran: it is in EcuMLabDriverInitListTwo, which EcuM_StartupTwo runs: call that from an autostart task "
                       "(OsTaskAutostart) in app/os/Tasks.c" % item)
        else:
            out.append("%s is in no init list: every init function runs once" % item)
    if ECUM_FIRST in pos and pos[ECUM_FIRST] != 0:
        out.append("%s ran after %s: it runs first (EcuMDriverInitListZero), or the development errors before it are lost" % (
            ECUM_FIRST, ran[0]["item"]))
    for item, a, why in ECUM_ORDER:
        if item in pos and a in pos and pos[item] < pos[a]:
            out.append("%s ran before %s: %s" % (item, a, why))
    if any(e["list"] == "Two" and not e["afterStartOS"] for e in ran):
        out.append("EcuM_StartupTwo ran before StartOS: call it from an autostart task, not from main")
    for e in ran:
        if e["item"] in ECUM_AFTER_STARTOS and not e["afterStartOS"] and e["list"] != "Two":
            out.append("%s ran before StartOS (EcuMDriverInitList%s): the RTE starts once the OS runs, from EcuMLabDriverInitListTwo" % (
                e["item"], e["list"]))
    for e in ran:
        if e["afterStartOS"] and e["item"] not in ECUM_AFTER_STARTOS:
            out.append("%s ran after StartOS: the tasks may already use the driver; it belongs in EcuMDriverInitListOne" % e["item"])
    for e in ran:   # last: a failure is often what a wrong order above leads to
        if not e["ok"]:
            out.append("%s returned E_NOT_OK at %.3f ms (the warnings say why)" % (e["item"], e["t"] / 1e6))
    return out


def problems(res, step):
    """The failures of step 19 (the application runs on the OS), 20 (it meets §5 Timing), 21 (its shared data is protected
    within the lock budgets), 22 (its ISRs start in time and its stacks fit) or 23 (its start-up follows §6)."""
    if step == 23:
        return startup_problems(res)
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
    if step == 21:
        firsts = {}
        for r in res["races"]:
            firsts.setdefault((r["data"], r["kind"]), r)
        for d in res["data"]:
            if d["races"] or d["torn"]:
                out.append("%s: %d unprotected access(es)%s" % (d["name"], d["races"], ", %d torn" % d["torn"] if d["torn"] else ""))
                for kind in ("possible", "torn"):
                    ev = firsts.get((res["data"].index(d), kind))
                    if ev:
                        out.append("  first at %.3f ms: %s" % (ev["t"] / 1e6, ev["text"]))
            elif d["acc"] == 0:
                out.append("%s was never accessed: does the runnable that uses it run?" % d["name"])
        for lk in res["locks"]:
            if lk["n"] and lk["holdMax"] > lock_budget_us(lk) * 1000:
                out.append("%s was held up to %.1f us, the budget of %s is %d us" % (
                    lk["name"], lk["holdMax"] / 1e3, "an interrupt lock" if lk["kind"] == "int" else "a resource", lock_budget_us(lk)))
        return out
    if step == 22:
        for name, budget in ISR_LATENCY_US.items():
            isr = next((i for i in res["isrs"] if i["name"] == name), None)
            if isr is None:
                out.append("%s is not configured: its interrupt has no OsIsr" % name)
                continue
            worst, parts = latency(res, isr)
            if worst > budget * 1000:
                out.append("%s can start up to %.1f us after its request (%s), the requirement is %d us" % (
                    name, worst / 1e3, " + ".join("%s %.1f us" % (w, ns / 1e3) for w, ns in parts), budget))
        if not res["stacks"]:
            out.append("no stack statistics: is the OS older than I3?")
        for st in res["stacks"]:
            need, size = stack_need(res, st), st["size"]
            if st["peak"] > size:
                out.append("%s overflowed: it needs %d bytes, its stack has %d (E_OS_STACKFAULT)" % (st["name"], st["peak"], size))
            elif not stack_ok(res, st):
                if st["name"] == "Interrupt stack" and need > st["peak"]:
                    _n, parts = interrupt_stack_need(res)
                    out.append("the interrupt stack must hold every ISR nested: %d bytes (%s) is more than %d %% of its %d bytes" % (
                        need, ", ".join("%s %d" % p for p in parts), 100 - STACK_MARGIN_PCT, size))
                else:
                    out.append("%s uses %d of its %d stack bytes (%.0f %%): keep at least %d %% free" % (
                        st["name"], need, size, 100.0 * need / size, STACK_MARGIN_PCT))
        total = sum(st["size"] for st in res["stacks"])
        if res["stacks"] and total > STACK_BUDGET_BYTES:
            out.append("the stacks take %d bytes of RAM, the budget is %d (%s)" % (
                total, STACK_BUDGET_BYTES, ", ".join("%s %d" % (st["name"], st["size"]) for st in res["stacks"])))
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


def report(res, startup_reasons=True):
    """The lines of 'build.py timing'. startup_reasons False: the start-up's verdict without its reasons (a scenario's puzzle)."""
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
    out.append("ISRs (times in us; latency: the worst case from the request to the start, I3; prio a!b: configured a, the SRPN is b)")
    out.append("  %-14s %-10s %3s %4s %6s %9s %6s %8s %4s  %s" % ("isr", "source", "cat", "prio", "count", "exec max", "CPU %", "latency", "req", "result"))
    for i in res["isrs"]:
        worst, _p = latency(res, i)
        req = ISR_LATENCY_US.get(i["name"])
        prio = "%d" % i["prio"] if i.get("hw", i["prio"]) == i["prio"] else "%d!%d" % (i["prio"], i["hw"])   # configured!real
        out.append("  %-14s %-10s %3d %4s %6d %9s %6.2f %8s %4s  %s" % (i["name"], i["source"], i.get("cat", 2), prio, i["n"], us(i["execMax"]),
                                                                    100.0 * i["exec"] / span, us(worst), req if req else "-",
                                                                    ("PASS" if worst <= req * 1000 else "FAIL") if req else "-"))
    out.append("Runnables against §5 Timing (times in us)")
    out.append("  %-17s %8s %9s %9s %6s %7s  %s" % ("runnable", "period", "deadline", "resp max", "runs", "misses", "result"))
    for r in res["runnables"]:
        ok = r["misses"] == 0 and run_count_ok(r)
        out.append("  %-17s %8d %9d %9s %6d %7d  %s" % (r["name"], r["periodUs"], r["deadlineUs"], us(r["respMax"]), r["runs"], r["misses"],
                                                        "PASS" if ok else "FAIL"))
    load = res["load"]
    out.append("CPU load per %d ms window: max %.1f %%, average %.1f %% (budget %g %%): %s" % (
        WINDOW_MS, load["max"] / 100.0, load["avg"] / 100.0, LOAD_BUDGET_PCT, "PASS" if load["max"] <= LOAD_BUDGET_PCT * 100 else "FAIL"))
    if res["locks"]:
        out.append("Locks (I2; times in us)")
        out.append("  %-14s %-9s %6s %9s %7s  %s" % ("lock", "kind", "count", "hold max", "budget", "result"))
        for lk in res["locks"]:
            ok = lk["holdMax"] <= lock_budget_us(lk) * 1000
            out.append("  %-14s %-9s %6d %9s %7d  %s" % (lk["name"], "interrupt" if lk["kind"] == "int" else "resource", lk["n"],
                                                        us(lk["holdMax"]), lock_budget_us(lk), ("PASS" if ok else "FAIL") if lk["n"] else "-"))
    if res["data"]:
        out.append("Shared data (I2)")
        out.append("  %-10s %8s %11s %5s  %s" % ("data", "accesses", "unprotected", "torn", "result"))
        for d in res["data"]:
            out.append("  %-10s %8d %11d %5d  %s" % (d["name"], d["acc"], d["races"], d["torn"], "PASS" if not d["races"] and not d["torn"] else "FAIL"))
        shown = set()
        for r in res["races"]:
            if (r["data"], r["kind"]) not in shown and len(shown) < 6:
                shown.add((r["data"], r["kind"]))
                out.append("  %.3f ms  %s" % (r["t"] / 1e6, r["text"]))
    if res["stacks"]:
        total = sum(st["size"] for st in res["stacks"])
        out.append("Stacks (I3; bytes; keep %d %% free; all of them within %d bytes of RAM)" % (STACK_MARGIN_PCT, STACK_BUDGET_BYTES))
        out.append("  %-16s %5s %5s %5s %5s  %s" % ("stack", "size", "peak", "need", "use %", "result"))
        for st in res["stacks"]:
            need = stack_need(res, st)
            out.append("  %-16s %5d %5d %5d %5.0f  %s" % (st["name"], st["size"], st["peak"], need, 100.0 * need / (st["size"] or 1),
                                                         "PASS" if stack_ok(res, st) else "FAIL"))
        n, parts = interrupt_stack_need(res)
        out.append("  the interrupt stack's need is every ISR nested: %s = %d" % (" + ".join("%s %d" % p for p in parts) or "none", n))
        out.append("  total %d bytes, budget %d: %s" % (total, STACK_BUDGET_BYTES, "PASS" if total <= STACK_BUDGET_BYTES else "FAIL"))
    if res.get("ecumMeta"):
        em = res["ecumMeta"]
        out.append("Start-up (I4; EcuM %s; times in us from reset)" % ("configuration" if em["configured"] else "default order: no EcuM module"))
        out.append("  %-24s %-5s %10s %9s  %s" % ("init function", "list", "start", "takes", "result"))
        start_os = res["meta"]["t"] if res["meta"] else None
        shown = False
        for e in res["ecum"]:
            if e["afterStartOS"] and not shown and start_os is not None:
                out.append("  %-24s %-5s %10s" % ("StartOS", "", us(start_os)))
                shown = True
            out.append("  %-24s %-5s %10s %9s  %s" % (e["item"], e["list"], us(e["t"]), us(e["ns"]), "E_OK" if e["ok"] else "E_NOT_OK"))
        if not shown and start_os is not None:
            out.append("  %-24s %-5s %10s" % ("StartOS", "", us(start_os)))
        p = startup_problems(res)
        out.append("  order against §6 Start-up: %s" % ("PASS" if not p else "FAIL"))
        if startup_reasons:
            out += ["    " + x for x in p]
    if res["oserrs"]:
        out.append("OS errors: %d" % len(res["oserrs"]))
        for e in res["oserrs"][:10]:
            out.append("  %.3f ms  %s %s: %s" % (e["t"] / 1e6, e["service"], e["error"], e["text"]))
    else:
        out.append("OS errors: none")
    return out
