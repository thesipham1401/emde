#!/usr/bin/env python3
"""scenario.py - M4: planted-fault scenarios on the real AURIX board (docs/2026-12-11-m4-scenarios-design.md); I5: scenarios of
the application on the OS ("os": true; integration lab design §14).

A scenario is scenarios/NN_<name>.json: a symptom to diagnose, the faults that cause it (applied to copies of the reference
configuration, drivers, application or board file in build/scenario/NN/), the symptom check its tests use, hints, the accepted
answers and an explanation. The learner gets the symptom and the usual tools (dashboard, checker, snapshot), never the faults.

    python tools/scenario.py --list
    python tools/scenario.py N              build scenario N, run it, print the symptom and where to look
    python tools/scenario.py N --hint       the next hint (three levels)
    python tools/scenario.py N --answer T   check a diagnosis: T is a parameter, register field or file name, case and punctuation ignored
    python tools/scenario.py N --give-up    the answer and the explanation
    python tools/scenario.py N --verify     (tests) the symptom shows with the faults
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build  # noqa: E402
import refcfg  # noqa: E402
import modes  # noqa: E402
import timing  # noqa: E402
from variants import load_set  # noqa: E402

ROOT = build.ROOT
SCEN_DIR = os.path.join(ROOT, "scenarios")
OUT_DIR = os.path.join(ROOT, "build", "scenario")
PROGRESS = os.path.join(OUT_DIR, "progress.json")
FAULT_KINDS = ("arxml", "driver", "app", "board")
EXPECT_OPS = ("where", "absent", "min")
KEYS = ("id", "title", "variant", "symptom", "faults", "expect", "runMs", "tools", "hints", "answer", "explanation")
OPTIONAL = ("os", "modes")   # I5: the application on the OS (os_app_arxml, app/os), observed with the Timeline tab and the timing report;
# I6 "modes": the run plays step 24's script (tools/modes.py SCRIPT: KL15 and CAN wake-ups) and the Modes report is shown


class ScenarioError(Exception):
    pass


# ----------------------------------------------------------------------------- loading
def files():
    return sorted(glob.glob(os.path.join(SCEN_DIR, "[0-9][0-9]_*.json")))


def load(n):
    """The scenario with id n (int)."""
    for f in files():
        if int(os.path.basename(f)[:2]) == int(n):
            s = load_file(f)
            if s["id"] != int(n):
                raise ScenarioError("%s: id %r does not match its file name" % (os.path.basename(f), s["id"]))
            return s
    raise ScenarioError("no scenario %s (python tools/scenario.py --list)" % n)


def load_file(path):
    with open(path, encoding="utf-8") as f:
        s = json.load(f)
    problems = validate(s)
    if problems:
        raise ScenarioError("%s: %s" % (os.path.basename(path), "; ".join(problems)))
    return s


def validate(s):
    """The format problems of a scenario (empty: valid)."""
    p = ["missing %s" % k for k in KEYS if k not in s]
    p += ["unknown key %s" % k for k in s if k not in KEYS + OPTIONAL]
    if p:
        return p
    if not isinstance(s["id"], int) or not 1 <= s["id"] <= 99:
        p.append("id must be 1..99")
    if not s["variant"].startswith("aurix"):
        p.append("variant must be an AURIX board (SPC58 has no SPI)")
    if not s["faults"]:
        p.append("no faults")
    for f in s["faults"]:
        k = f.get("kind")
        need = {"arxml": ("container", "param", "value"), "driver": ("file", "find", "replace"), "app": ("file", "find", "replace"),
                "board": ("key", "value")}.get(k)
        if need is None:
            p.append("fault kind %r is not one of %s" % (k, ", ".join(FAULT_KINDS)))
        else:
            p += ["fault %s needs %s" % (k, n) for n in need if n not in f]
    if not s["expect"]:
        p.append("no expect: the tests need the symptom")
    for e in s["expect"]:
        if "type" not in e or any(k not in ("type",) + EXPECT_OPS for k in e):
            p.append("expect %r: give type and any of where, absent, min" % (e,))
    if len(s["hints"]) != 3:
        p.append("three hints")
    if not s["answer"] or not all(isinstance(a, str) and norm(a) for a in s["answer"]):
        p.append("answer: a list of accepted tokens")
    if not isinstance(s["runMs"], int) or not 100 <= s["runMs"] <= 5000:
        p.append("runMs must be 100..5000")
    return p


# ----------------------------------------------------------------------------- answers and progress
def norm(t):
    return re.sub(r"[^a-z0-9]", "", str(t).lower())


def accepts(s, text):
    """True when text names the fault: equal to one of the accepted tokens, case and punctuation ignored (Tcan.SpiDataShiftEdge
    = tcan spidatashiftedge)."""
    t = norm(text)
    return bool(t) and any(t == norm(a) for a in s["answer"])


def progress():
    try:
        with open(PROGRESS, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def save_progress(p):
    os.makedirs(OUT_DIR, exist_ok=True)
    with open(PROGRESS, "w", encoding="utf-8", newline="\n") as f:
        json.dump(p, f, indent=1)


# ----------------------------------------------------------------------------- faults
def edit_arxml(text, container, param, value):
    """text with the parameter param (DEFINITION-REF ending /param) of the container named container set to value; value None
    removes the parameter. Only the container's own parameters, not those of the containers inside it."""
    ET.register_namespace("", refcfg.NS)
    root = ET.fromstring(text)
    q = lambda t: "{%s}%s" % (refcfg.NS, t)   # noqa: E731
    found = [c for c in root.iter(q("ECUC-CONTAINER-VALUE")) if c.find(q("SHORT-NAME")).text == container]
    if len(found) != 1:
        raise ScenarioError("ARXML container %s: found %d" % (container, len(found)))
    c = found[0]
    hits = []
    for kind in ("PARAMETER-VALUES", "REFERENCE-VALUES"):
        box = c.find(q(kind))
        if box is None:
            continue
        for v in list(box):
            ref = v.find(q("DEFINITION-REF"))
            if ref is not None and ref.text.strip().endswith("/" + param):
                hits.append((box, v))
    if len(hits) != 1:
        raise ScenarioError("ARXML %s/%s: found %d" % (container, param, len(hits)))
    box, v = hits[0]
    if value is None:
        box.remove(v)
    else:
        el = v.find(q("VALUE")) if v.find(q("VALUE")) is not None else v.find(q("VALUE-REF"))
        el.text = str(value).lower() if isinstance(value, bool) else str(value)
    return refcfg._xml(root)


def replace_once(path, find, repl):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    n = text.count(find)
    if n != 1:
        raise ScenarioError("%s: the text to replace occurs %d times: %r" % (build.rel(path), n, find[:60]))
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text.replace(find, repl))


def prepare(s, out):
    """build/scenario/NN/ with the scenario's copies: Mcal.arxml, drivers/, app/, board.json; the faults applied."""
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    vset = s["variant"]
    text = base_arxml(s)
    for f in s["faults"]:
        if f["kind"] == "arxml":
            text = edit_arxml(text, f["container"], f["param"], f["value"])
    with open(os.path.join(out, "Mcal.arxml"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)
    shutil.copytree(os.path.join(ROOT, "mcal", "reference"), os.path.join(out, "drivers"))
    shutil.copytree(os.path.join(ROOT, "app"), os.path.join(out, "app"))
    with open(build.OS_BOARD if s.get("os") else os.path.join(ROOT, "tests", "config", "aurix", "board.json"), encoding="utf-8") as fh:
        board = json.load(fh)
    for f in s["faults"]:
        if f["kind"] == "driver":
            replace_once(os.path.join(out, "drivers", f["file"]), f["find"], f["replace"])
        elif f["kind"] == "app":
            replace_once(os.path.join(out, "app", f["file"]), f["find"], f["replace"])
        elif f["kind"] == "board":
            board[f["key"]] = f["value"]
    with open(os.path.join(out, "board.json"), "w", encoding="utf-8", newline="\n") as fh:
        json.dump(board, fh, indent=2)


def base_arxml(s):
    """The reference configuration a scenario's faults change: the app's, or for an OS scenario the app on the OS's."""
    vs = load_set(s["variant"])
    return refcfg.os_app_arxml(vs) if s.get("os") else refcfg.app_arxml(vs)


def gen_dir(s, out):
    return build.gen("aurix", "test", s["variant"], os.path.join(out, "Mcal.arxml"), os.path.join(out, "gen"),
                     board=os.path.join(out, "board.json"))


def sources(out, gendir, main):
    """The program of the scenario: the vmcu, Det, the scenario's drivers and generated configuration, the scenario's app without
    its main.c, and main (app/main.c of the copy, or the snapshot's)."""
    drv = os.path.join(out, "drivers")
    src = sorted(glob.glob(os.path.join(ROOT, "vmcu", "*.c"))) + sorted(glob.glob(os.path.join(ROOT, "vmcu", "aurix", "*.c")))
    src += sorted(glob.glob(os.path.join(ROOT, "det", "*.c"))) + sorted(glob.glob(os.path.join(drv, "*.c"))) + sorted(glob.glob(os.path.join(drv, "aurix", "*.c")))
    src += sorted(glob.glob(os.path.join(gendir, "*.c")))
    src += [f for f in sorted(glob.glob(os.path.join(out, "app", "*.c"))) if os.path.basename(f) != "main.c"] + [main]
    src.append(build.write_test_stubs(gendir, os.path.join(out, "stubs.c")))
    inc = [os.path.join(ROOT, d) for d in ("vmcu", "det", os.path.join("mcal", "include"))] + [os.path.join(out, "app"), gendir]
    return src, inc


def build_scenario(s, quiet=True):
    """Builds build/scenario/NN/app.exe and snapshot.exe, its configuration image in image/ when the LLVM tools are there, and
    writes the datasheets of its board; returns (out, app exe)."""
    out = os.path.join(OUT_DIR, "%02d" % s["id"])
    prepare(s, out)
    if s.get("os"):   # I5: the application on the OS, as app.exe so that the dashboard's --scenario runs it
        exe = build.build_os_app(True, s["variant"], outdir=out, arxml=os.path.join(out, "Mcal.arxml"), quiet=quiet,
                                 appdir=os.path.join(out, "app"), board=os.path.join(out, "board.json"))
        app = os.path.join(out, "app" + build.EXE)
        shutil.copyfile(exe, app)
        build.datasheet.write_pages(load_set(s["variant"]), os.path.join(out, "datasheet"))
        return out, app
    gendir = gen_dir(s, out)
    src, inc = sources(out, gendir, os.path.join(out, "app", "main.c"))
    exe = os.path.join(out, "app" + build.EXE)
    build.compile_exe("aurix", True, src, inc, exe, quiet=quiet)
    src, inc = sources(out, gendir, os.path.join(ROOT, "tools", "snapshot", "main.c"))
    inc.append(os.path.join(ROOT, "vmcu"))
    build.compile_exe("aurix", True, src, inc, os.path.join(out, "snapshot" + build.EXE), quiet=quiet)
    build.datasheet.write_pages(load_set(s["variant"]), os.path.join(out, "datasheet"))
    try:
        build.build_image(True, s["variant"], os.path.join(out, "image"), gendir=gendir)
    except build.ImageToolchainMissing:
        pass   # the checker notes the missing image and checks the other sources
    except SystemExit:
        pass
    return out, exe


def run(s, out, exe):
    """Runs the scenario's program runMs with events; writes events.jsonl; returns the events."""
    extra = modes.script_args() if s.get("modes") else []
    r = subprocess.run([exe, "--events", "--max-ms", str(s["runMs"])] + extra, cwd=ROOT, capture_output=True, encoding="utf-8",
                       errors="replace", timeout=build.TEST_TIMEOUT_S)
    with open(os.path.join(out, "events.jsonl"), "w", encoding="utf-8", newline="\n") as f:
        f.write(r.stdout)
    evs = []
    for line in r.stdout.splitlines():
        try:
            evs.append(json.loads(line))
        except ValueError:
            pass
    return evs


def snapshot(s, out):
    return build.run_snapshot(os.path.join(out, "snapshot" + build.EXE), True, s["variant"], os.path.join(out, "snapshot.json"))


# ----------------------------------------------------------------------------- the symptom check
def field_ok(ev, key, want):
    """want: a value (equal), "~regex" (search in the text of the field), {"and": mask} (bits set), or for key late True/False:
    an ok job event whose latency is over its deadline."""
    if key == "late":
        got = ev.get("type") == "job" and ev.get("result") == "ok" and ev.get("latencyNs", 0) > ev.get("deadlineNs", 0)
        return got == want
    if key not in ev:
        return False
    v = ev[key]
    if isinstance(want, str) and want.startswith("~"):
        return re.search(want[1:], str(v)) is not None
    if isinstance(want, dict) and "and" in want:
        return isinstance(v, int) and (v & want["and"]) != 0
    if isinstance(want, dict) and "ne" in want:
        return v != want["ne"]
    if isinstance(want, dict) and "gt" in want:
        return isinstance(v, (int, float)) and v > want["gt"]
    return v == want


def matches(e, events):
    """One expect item against the events: type plus where; absent: none may match; min: at least that many (default 1)."""
    hits = [ev for ev in events if ev.get("type") == e["type"] and all(field_ok(ev, k, w) for k, w in e.get("where", {}).items())]
    if e.get("absent"):
        return not hits
    return len(hits) >= e.get("min", 1)


def describe(e):
    w = ", ".join("%s %s" % (k, v) for k, v in e.get("where", {}).items())
    return "%s%s event%s%s" % ("no " if e.get("absent") else "", e["type"], " with " + w if w else "",
                               "" if e.get("absent") else " (at least %d)" % e.get("min", 1))


def symptom_problems(s, events):
    """The expect items the events do not show (empty: the symptom is there)."""
    return [describe(e) for e in s["expect"] if not matches(e, events)]


# ----------------------------------------------------------------------------- what the learner sees
def summary(events):
    jobs = [e for e in events if e.get("type") == "job"]
    warns = [e for e in events if e.get("type") == "warn"]
    dets = [e for e in events if e.get("type") == "det"]
    boots = [e for e in events if e.get("type") == "boot"]
    end = next((e for e in reversed(events) if e.get("type") == "end"), None)
    line = "ran %.0f ms: %d warnings, %d DET reports, %d boots" % ((end or {}).get("t", 0) / 1e6, len(warns), len(dets), len(boots))
    return line + build.comms_summary(jobs, [e for e in events if e.get("type") == "load"])


def show_os(s, out, events):
    """I5: what the integrator sees of a run on the OS: the timing report of the run, the tools."""
    rel = build.rel
    print("Scenario %02d: %s (board %s, the application on the OS)" % (s["id"], s["title"], s["variant"]))
    print()
    print("Symptom: %s" % s["symptom"])
    print()
    res = timing.analyze([json.dumps(e) for e in events], s["runMs"])
    for w in list(dict.fromkeys(e["text"] for e in events if e.get("type") == "warn"))[:3]:
        print("warning: %s" % w)
    for line in timing.report(res, startup_reasons=False):
        print(line)
    if s.get("modes"):   # I6
        for line in modes.report(modes.analyze([json.dumps(e) for e in events], s["runMs"]), reasons=False):
            print(line)
    print()
    print("Look with:")
    print("  node tools/dashboard.mjs --scenario %d          (Timeline tab%s)" % (s["id"], ", Modes" if s.get("modes") else ""))
    print("  %s  (the configuration), %s  (the event log), %s/  (Requirements §5)" % (
        rel(os.path.join(out, "Mcal.arxml")), rel(os.path.join(out, "events.jsonl")), rel(os.path.join(out, "datasheet"))))
    print()
    print("Then: python tools/scenario.py %d --answer <parameter, container or file>   (--hint for a hint, --give-up)" % s["id"])


def show(s, out, events, snap_err):
    rel = build.rel
    print("Scenario %02d: %s (board %s)" % (s["id"], s["title"], s["variant"]))
    print()
    print("Symptom: %s" % s["symptom"])
    print()
    print(summary(events))
    warns = [e["text"] for e in events if e.get("type") == "warn"]
    for w in list(dict.fromkeys(warns))[:3]:
        print("  warning: %s" % w)
    print()
    print("Look with:")
    print("  node tools/dashboard.mjs --scenario %d          (Board and SPI tabs)" % s["id"])
    snap = os.path.join(out, "snapshot.json")
    if snap_err:
        print("  (no register snapshot: %s)" % snap_err)
    print("  python tools/check_config.py --variant %s --arxml %s%s --image %s" % (
        s["variant"], rel(os.path.join(out, "Mcal.arxml")), "" if snap_err else " --snapshot " + rel(snap),
        rel(os.path.join(out, "image", "config.elf"))))
    print("  %s  (the event log of the run), %s/" % (rel(os.path.join(out, "events.jsonl")), rel(os.path.join(out, "datasheet"))))
    print()
    print("Then: python tools/scenario.py %d --answer <parameter, register field or file>   (--hint for a hint, --give-up)" % s["id"])


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("n", nargs="?", type=int, help="scenario number")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--hint", action="store_true")
    ap.add_argument("--answer")
    ap.add_argument("--give-up", action="store_true")
    ap.add_argument("--verify", action="store_true", help="build, run and check that the symptom shows (exit 1 if not)")
    ap.add_argument("--build-only", action="store_true", help="build the scenario's programs (the dashboard uses this)")
    a = ap.parse_args(argv)
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")   # § and µ in the OS scenarios' report
    try:
        if a.list or a.n is None:
            p = progress()
            for f in files():
                s = load_file(f)
                st = p.get(str(s["id"]), {})
                mark = "solved" if st.get("solved") else "gave up" if st.get("gaveUp") else ("%d hints" % st["hints"]) if st.get("hints") else ""
                print("%2d  %-58s %s" % (s["id"], s["title"], mark))
            return 0
        s = load(a.n)
        key = str(s["id"])
        p = progress()
        st = p.setdefault(key, {"hints": 0, "solved": False, "gaveUp": False})
        if a.hint:
            if st["hints"] >= len(s["hints"]):
                print("no more hints: --give-up shows the answer")
            else:
                st["hints"] += 1
                save_progress(p)
                for i in range(st["hints"]):
                    print("Hint %d: %s" % (i + 1, s["hints"][i]))
            return 0
        if a.answer is not None:
            if accepts(s, a.answer):
                st["solved"] = True
                save_progress(p)
                print("Correct.\n\n%s" % s["explanation"])
                return 0
            print("Not this one. Look again%s." % ("" if st["hints"] >= 3 else " or ask for a hint (--hint)"))
            return 1
        if a.give_up:
            st["gaveUp"] = True
            save_progress(p)
            print("Answer: %s\n\n%s" % (s["answer"][0], s["explanation"]))
            return 0
        out, exe = build_scenario(s)
        if a.build_only:
            print("built %s" % build.rel(exe))
            return 0
        events = run(s, out, exe)
        if a.verify:
            missing = symptom_problems(s, events)
            for m in missing:
                print("symptom missing: %s" % m)
            print("scenario %02d: %s" % (s["id"], "symptom shows" if not missing else "SYMPTOM MISSING"))
            return 1 if missing else 0
        if s.get("os"):
            show_os(s, out, events)
        else:
            show(s, out, events, snapshot(s, out))
        return 0
    except (ScenarioError, build.VariantError) as e:
        print("scenario: %s" % e)
        return 2


if __name__ == "__main__":
    sys.exit(main())
