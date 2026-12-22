#!/usr/bin/env python3
"""build.py - MCAL lab build driver: generate -> compile -> link -> run.

    python tools/build.py test --flavor aurix [--ref] [--step N]   build and run the tests
    python tools/build.py run  --flavor aurix [--ref] [--ms N]     build and run the door-lock app (no pacing)
    python tools/build.py gen  --flavor aurix                      run the configuration generator only
    python tools/build.py app  --flavor aurix [--ref]              build build/<flavor>/app.exe only
    python tools/build.py sheets --flavor aurix [--seed N] [--out DIR]   write the datasheets of the variant set
    python tools/build.py image [--ref] [--test-mcu M] [--out DIR]       configuration image (AURIX): build/aurix/image/config.elf|hex|map
    python tools/build.py snapshot [--ref] [--test-mcu M] [--out FILE]   register snapshot of the SPI unit (AURIX): build/aurix/snapshot.json
    python tools/build.py seeds [--count N] [--start S]          the reference suite on seed boards S..S+N-1 (default 20 from 0)
    python tools/build.py app --os [--ref]                       the application on the OS (integration lab, AURIX): build/aurix/os_app.exe
    python tools/build.py timing [--ref] [--ms N]                build and run it, print the timing report against Requirements §5
    python tools/build.py modes [--ref]                          build it, run step 24's script (KL15, CAN wake-up), report §7 Modes

--ref links mcal/reference instead of your drivers in mcal/src.
--step N runs only the tests of exercise steps 0..N.
--variant MCU picks the board (devices/mcu/<name>.json) of the app build, for example aurix-2; the MCU variant
fixes the flavour, so --flavor may be left out. Default: aurix-1. SPC58 has no SPI board: no variant set, no
datasheets, no step 8 check (variant arguments and 'sheets' report it). --seed N picks the random
set seed:N:<flavor> instead. The tests always use the default set of their flavour; the step 8 check holds
config/<flavor>/Mcal.arxml against --variant or --seed (with --ref: the fixture configuration against the
default set). 'test --test-mcu NAME' runs the tests on MCU variant NAME instead of the default one (a test-only
board such as aurix-fx-q2 in tests/devices/mcu/, or a seed board such as seed:6:aurix), with the fixture configuration moved onto its pins
(tools/refcfg.py fixture_arxml); with --ref the step 8 check then holds that configuration against that board. 'app' and 'sheets' write the set's datasheets to build/<flavor>/datasheet/ (open index.html); 'sheets --out DIR' writes them to DIR instead.
'seeds' proves the AURIX seed boards: for each seed it generates the reference configuration of seed:N:aurix
(tools/refcfg.py) and runs the reference suite on its board ('test --ref --test-mcu seed:N:aurix'); it is not part of 'test'.
Needs clang and Python 3 (standard library only).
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
import datasheet  # noqa: E402
import modes  # noqa: E402
import timing  # noqa: E402
import traffic  # noqa: E402
from gen_config import read_arxml, spi_wiring_problems  # noqa: E402
from refcfg import app_arxml, fixture_arxml, os_app_arxml, solve  # noqa: E402
from variants import VariantError, default_set, load_set  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = ".exe" if os.name == "nt" else ""
TEST_TIMEOUT_S = 30

# register fields of both flavours: drivers may only reach them through the VMCU_* macros
REG_FIELDS = ("OUT|OMR|IOCR|IN|TIM0|CMP|CMCON|ICR|ISCR|STMSR|OSCCON|SYSPLLCON0|SYSPLLCON1|SYSPLLSTAT|CCUCON0|"
              "MSCR|GPDO|GPDI|MCR|LDVAL|CVAL|TCTRL|TFLG|PSR|PLL0DV|PLL0SR|GS|MCTL|DRUN_MC|SC_DC0")
# symbols that only exist in one flavour: the application must not use any of them
FLAVOR_SYMBOLS = (r"\b(P\d\d|STM[01]|SRC|SCU|SIUL2|PIT|INTC|PLLDIG|MC_ME|MC_CGM|VMCU_AURIX|VMCU_SPC58|"
                  r"Vmcu_Aurix\w*|Vmcu_Spc58\w*|IRQ_STM\w*|IRQ_PIT\w*|PORT_PC_\w+|SIUL2_\w+|PORT_OMR_\w+|PORT_IOCR_\w+)\b")


def rel(p):
    try:
        return os.path.relpath(p, ROOT)
    except ValueError:   # another drive
        return p


def gen(flavor, kind, variant, arxml=None, out=None, board=None):
    """kind 'app' uses config/<flavor>, kind 'test' uses the fixture in tests/config/<flavor> (or arxml). out: the folder
    of the generated files (default build/<flavor>/gen/<kind>). board: another board.json (scenarios)."""
    src = os.path.join(ROOT, "config" if kind == "app" else os.path.join("tests", "config"), flavor)
    arxml = arxml or os.path.join(src, "Mcal.arxml")
    out = out or os.path.join(ROOT, "build", flavor, "gen", kind)
    shutil.rmtree(out, ignore_errors=True)   # no file of an older configuration (a retired Spi_PBcfg.c) may be compiled
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_config.py"), "--flavor", flavor,
                        "--arxml", arxml, "--board", board or os.path.join(src, "board.json"), "--out", out] +
                       (["--variant", variant] if variant is not None else []))
    if r.returncode != 0:
        sys.exit("configuration generator failed (%s)" % rel(arxml))
    return out


def test_set(flavor, test_mcu):
    """The variant set of the tests: the default one, or the MCU variant test_mcu."""
    return default_set(flavor) if test_mcu is None else test_mcu


def test_arxml(flavor, test_mcu):
    """The configuration of the tests: the fixture, or (test_mcu) the fixture moved onto that board."""
    if test_mcu is None:
        return os.path.join(ROOT, "tests", "config", flavor, "Mcal.arxml")
    path = os.path.join(ROOT, "build", flavor, "test-mcu", "Mcal.arxml")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(fixture_arxml(load_set(test_set(flavor, test_mcu))))
    return path


def driver_sources(flavor, ref):
    base = os.path.join(ROOT, "mcal", "reference" if ref else "src")
    files = sorted(glob.glob(os.path.join(base, "*.c"))) + sorted(glob.glob(os.path.join(base, flavor, "*.c")))
    if flavor == "spc58":   # SPC58 has no SPI steps: neither Spi.c, a Spi_Hw.c nor BoardUp.c (step 13) is ever compiled, whatever the tree holds
        files = [f for f in files if not os.path.basename(f).startswith(("Spi", "BoardUp"))]
    return files


def compile_exe(flavor, ref, sources, includes, out, hint="", quiet=False):
    cmd = ["clang", "-std=c99", "-Wall", "-Wextra", "-D_CRT_SECURE_NO_WARNINGS", "-DVMCU_" + flavor.upper()]
    if ref:
        cmd.append("-Werror")
    cmd += ["-I" + i for i in includes] + sources + ["-o", out]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    r = subprocess.run(cmd, cwd=ROOT, capture_output=quiet, encoding="utf-8", errors="replace") if quiet else subprocess.run(cmd, cwd=ROOT)
    if r.returncode != 0:
        if quiet:   # step 15: one short reason instead of the compiler's whole output
            errs = [l.strip() for l in r.stderr.splitlines() if "error:" in l]
            sys.exit("compile failed%s" % (("; first error: " + errs[0]) if errs else ""))
        sys.exit("compile failed" + hint)


def common(flavor, ref, gendir):
    sources = sorted(glob.glob(os.path.join(ROOT, "vmcu", "*.c"))) + sorted(glob.glob(os.path.join(ROOT, "vmcu", flavor, "*.c")))
    sources += sorted(glob.glob(os.path.join(ROOT, "det", "*.c"))) + driver_sources(flavor, ref) + sorted(glob.glob(os.path.join(gendir, "*.c")))
    includes = [os.path.join(ROOT, d) for d in ("vmcu", "det", os.path.join("mcal", "include"), "app")] + [gendir]
    return sources, includes


def write_test_stubs(gendir, path):
    """Empty functions for the notifications the fixture configuration names (the tests' Test_* functions): the application and
    the snapshot do not have them."""
    names = set()
    for h in glob.glob(os.path.join(gendir, "*.h")):
        with open(h, encoding="utf-8") as fh:
            names.update(re.findall(r"^void (Test_\w+)\(void\);", fh.read(), re.M))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("/* generated by tools/build.py: stands in for the tests' notification functions */\n")
        fh.write("".join("void %s(void) {}\n" % n for n in sorted(names)))
    return path


def app_arxml_path(vset, outdir):
    """The configuration the reference AURIX application runs on: the test fixture moved onto the board vset, with the end
    notifications of the Comms app (the shipped config/aurix/Mcal.arxml is the learner's and has no SPI pins to run on)."""
    path = os.path.join(outdir, "Mcal.arxml")
    os.makedirs(outdir, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(app_arxml(load_set(vset)))
    return path


def build_app(flavor, ref, variant, outdir=None, arxml=None, quiet=False):
    """build/<flavor>/app.exe (or outdir/app.exe). AURIX --ref runs on the fixture configuration moved onto the board (arxml: another
    configuration in the same role); your build runs on config/<flavor>/Mcal.arxml (arxml: another file)."""
    outdir = outdir or os.path.join(ROOT, "build", flavor)
    own = outdir != os.path.join(ROOT, "build", flavor)
    if variant is not None and not own:   # SPC58 has no SPI board and no datasheets
        write_sheets(flavor, variant)   # first: a learner whose drivers do not compile still gets the datasheets
    extra = []
    if ref and flavor == "aurix":
        # not build/<flavor>/gen itself: the reference test suites keep gen/test there and gen() wipes its folder
        gendir = gen(flavor, "test", variant, arxml or app_arxml_path(variant, outdir),
                     os.path.join(outdir, "gen") if own else os.path.join(ROOT, "build", flavor, "gen", "app_ref"))
        extra = [write_test_stubs(gendir, os.path.join(outdir, "app_stubs.c"))]
    else:
        gendir = gen(flavor, "app", variant, arxml, os.path.join(outdir, "gen") if own else None)
    sources, includes = common(flavor, ref, gendir)
    sources += sorted(glob.glob(os.path.join(ROOT, "app", "*.c"))) + extra
    out = os.path.join(outdir, "app" + EXE)
    compile_exe(flavor, ref, sources, includes, out, quiet=quiet)
    if not quiet:
        print("built %s (variant set %s)" % (rel(out), variant or "none: SPC58 has no SPI board"))
    return out


# ----------------------------------------------------------------------------- the application on the OS (integration lab, I1)
OS_STEP_DIR = os.path.join(ROOT, "build", "aurix", "os_steps")


def os_app_arxml_path(vset, outdir):
    """The configuration the reference application on the OS runs on (tools/refcfg.py os_app_arxml)."""
    path = os.path.join(outdir, "Mcal_os.arxml")
    os.makedirs(outdir, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(os_app_arxml(load_set(vset)))
    return path


OS_BOARD = os.path.join(ROOT, "tests", "config", "aurix", "board_os.json")
KL15_SWITCH = {"name": "Kl15Switch", "pin": "P00.8", "pullsTo": "VDD", "closed": True}   # I6: the ignition, closed = KL15 on


def learner_os_board(outdir):
    """Your board (config/aurix/board.json) with the ignition switch on P00.8 for the application on the OS (I6, step 24), written to
    outdir/board_os.json; your file stays as it is."""
    with open(os.path.join(ROOT, "config", "aurix", "board.json"), encoding="utf-8") as f:
        b = json.load(f)
    b["switches"] = [s for s in b.get("switches", []) if s.get("pin") != KL15_SWITCH["pin"]] + [dict(KL15_SWITCH)]
    path = os.path.join(outdir, "board_os.json")
    os.makedirs(outdir, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(b, f, indent=2)
    return path


def build_os_app(ref, variant, outdir=None, arxml=None, quiet=False, appdir=None, board=None):
    """build/aurix/os_app.exe (or outdir/os_app.exe): the drivers, the OS (os/), the generated Os_Cfg.c and app/os. --ref: the
    reference drivers and app/os/reference/Tasks.c on tools/refcfg.py os_app_arxml; yours: your drivers and app/os/Tasks.c on
    config/aurix/Mcal.arxml (arxml: another file in either role). appdir: a copy of app/ to build from (I5 scenarios)."""
    app = appdir or os.path.join(ROOT, "app")
    outdir = outdir or os.path.join(ROOT, "build", "aurix")
    if ref:   # I6: the OS application's board has the ignition switch, Kl15Switch (closed: KL15 on)
        gendir = gen("aurix", "test", variant, arxml or os_app_arxml_path(variant, outdir), os.path.join(outdir, "gen", "os_ref"),
                     board=board or OS_BOARD)
    else:
        gendir = gen("aurix", "app", variant, arxml, os.path.join(outdir, "gen", "os_app"), board=board or learner_os_board(outdir))
    oscfg = os.path.join(gendir, "os", "Os_Cfg.c")
    if not os.path.exists(oscfg):
        sys.exit("no Os module in %s: step 19 adds it (tasks, alarms and OsIsrs; see the README, Integration lab)" % (
            rel(arxml) if arxml else "config/aurix/Mcal.arxml"))
    sources, includes = common("aurix", ref, gendir)
    sources += os_sources() + [oscfg] + [os.path.join(app, f) for f in ("DoorLock.c", "Comms.c")]
    sources += [os.path.join(app, "os", f) for f in ("main_os.c", "Runnables.c", "Rte_Ea.c", "Modes.c")]
    sources += [os.path.join(ROOT, "ecum", "EcuM.c"), os.path.join(gendir, "os", "EcuM_Cfg.c")]   # I4
    sources += [os.path.join(ROOT, "bswm", "BswM.c"), os.path.join(gendir, "os", "BswM_Cfg.c")]   # I6
    sources.append(os.path.join(app, "os", "reference", "Tasks.c") if ref else os.path.join(app, "os", "Tasks.c"))
    if appdir:
        includes.insert(0, appdir)
    if ref:
        sources.append(write_test_stubs(gendir, os.path.join(outdir, "os_app_stubs.c")))
    includes += [os.path.join(ROOT, "os"), os.path.join(ROOT, "ecum"), os.path.join(ROOT, "bswm"), os.path.join(app, "os"),
                 os.path.join(gendir, "os")]
    out = os.path.join(outdir, "os_app" + EXE)
    compile_exe("aurix", ref, sources, includes, out, "" if ref else
                ": an undefined OsTask_<name> means app/os/Tasks.c has no TASK(<name>) for that OsTask", quiet)
    if not quiet:
        print("built %s (variant set %s)" % (rel(out), variant))
    return out


def run_os_app(exe, run_ms, extra=()):
    """Runs the OS application run_ms ms with events (extra: more arguments, such as modes.script_args()); returns (stdout lines,
    None) or (None, why it did not finish)."""
    try:
        r = subprocess.run([exe, "--events", "--max-ms", str(run_ms)] + list(extra), cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace",
                           timeout=TEST_TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return None, "the application on the OS did not finish %d ms within %d s: a wait loop that never ends?" % (run_ms, TEST_TIMEOUT_S)
    if r.returncode != 0:
        return None, "the application on the OS stopped (exit code %d)%s" % (r.returncode, (": " + r.stderr.strip().splitlines()[-1]) if r.stderr.strip() else "")
    return r.stdout.splitlines(), None


_os_steps_cache = {}


def os_steps(ref, variant, test_mcu):
    """Steps 19 to 23 share one build and one run of timing.RUN_MS ms: returns {19: problems, ..., 23: problems}."""
    key = (ref, variant, test_mcu)
    if key in _os_steps_cache:
        return _os_steps_cache[key]
    vset = test_mcu or variant
    try:
        exe = build_os_app(ref, vset, outdir=OS_STEP_DIR, quiet=True)
    except SystemExit as e:
        p = Problems(["cannot build the application on the OS: %s" % e])
        later = Problems(["step 19 first: the application on the OS does not build"])
        return _os_steps_cache.setdefault(key, {19: p, **{s: later for s in timing.OS_STEPS[1:]}})
    lines, why = run_os_app(exe, timing.RUN_MS)
    if lines is None:
        return _os_steps_cache.setdefault(key, {s: Problems([why]) for s in timing.OS_STEPS})
    res = timing.analyze(lines, timing.RUN_MS)
    hint = "full report: python tools/build.py timing%s" % (" --ref" if ref else "")
    out = {}
    for step in timing.OS_STEPS:
        p = timing.problems(res, step)
        note = ""
        if step == 20 and not p:   # the SPI items of §4 must still meet their deadlines with the OS's tasks and ISRs around them
            jobs, loads, warns = comms_events("\n".join(lines))
            if jobs:
                p = ["SPI traffic (§4): " + x for x in comms_problems(jobs, loads, warns)]
            else:
                note = " (Comms is not up, step 18: the SPI items of §4 were not checked)"
        out[step] = Problems(p + [hint]) if p else Problems()
        out[step].note = note
    return _os_steps_cache.setdefault(key, out)


def modes_step(ref, variant, test_mcu):
    """Step 24 (I6): the same build as steps 19 to 23, run modes.RUN_MS ms with modes.SCRIPT; the problems against §7 Modes."""
    if os_steps(ref, variant, test_mcu)[19]:
        return Problems(["step 19 first: the application on the OS does not run"])
    exe = os.path.join(OS_STEP_DIR, "os_app" + EXE)
    lines, why = run_os_app(exe, modes.RUN_MS, modes.script_args())
    if lines is None:
        return Problems([why])
    p = modes.problems(modes.analyze(lines, modes.RUN_MS))
    return Problems(p + ["full report: python tools/build.py modes%s" % (" --ref" if ref else "")]) if p else Problems()


def cmd_modes(args):
    exe = build_os_app(args.ref, args.variant)
    lines, why = run_os_app(exe, modes.RUN_MS, modes.script_args())
    if lines is None:
        print("FAIL  " + why)
        return 1
    res = modes.analyze(lines, modes.RUN_MS)
    print("ran %d ms of virtual time on the OS with step 24's script (%s)" % (modes.RUN_MS, "reference" if args.ref else "your Tasks.c and configuration"))
    for line in modes.report(res):
        print(line)
    print("watch it: node tools/dashboard.mjs --os%s --modes (Timeline tab)" % (" --ref" if args.ref else ""))
    return 1 if modes.problems(res) else 0


def cmd_timing(args):
    exe = build_os_app(args.ref, args.variant)
    lines, why = run_os_app(exe, args.ms)
    if lines is None:
        print("FAIL  " + why)
        return 1
    res = timing.analyze(lines, args.ms)
    for w in res["warns"]:
        print("warn  t=%.3f ms  %s" % (w["t"] / 1e6, w["text"]))
    print("ran %d ms of virtual time on the OS (%s)" % (args.ms, "reference" if args.ref else "your Tasks.c and configuration"))
    for line in timing.report(res):
        print(line)
    print("watch it: node tools/dashboard.mjs --os%s (Timeline tab)" % (" --ref" if args.ref else ""))
    bad = any(timing.problems(res, s) for s in timing.OS_STEPS)
    return 1 if bad else 0


def write_sheets(flavor, variant, out=None):
    """The datasheets of the variant set in out (default build/<flavor>/datasheet/); returns the path of index.html."""
    if variant is None:   # SPC58 has no SPI board
        print("no datasheets: SPC58 has no SPI board")
        return None
    out = out or os.path.join(ROOT, "build", flavor, "datasheet")
    datasheet.write_pages(load_set(variant), out)
    index = os.path.join(out, "index.html")
    print("datasheets of %s: %s" % (variant, rel(index)))
    return index


SUITE_ORDER = ["vmcu", "spi_wire", "can_bus", "dev_tcan2451", "dev_l9966", "qspi", "port", "dio", "mcu", "gpt", "app", "spi", "boardup", "wake", "spi_irq", "spi_dma", "comms", "os", "bswm"]   # exercise-step order; other files follow


def suite_rank(path):
    stem = os.path.basename(path)[len("test_"):-len(".c")]
    ranks = [i for i, s in enumerate(SUITE_ORDER) if stem == s or stem.startswith(s + "_")]
    return (max(ranks, key=lambda i: len(SUITE_ORDER[i])) if ranks else len(SUITE_ORDER), path)   # the longest name wins: spi_irq is not spi


def write_suites(flavor, test_files):
    names = []
    for f in sorted(test_files, key=suite_rank):
        with open(f, encoding="utf-8") as fh:
            names += re.findall(r"^const Tlib_Suite Suite_(\w+)", fh.read(), re.M)
    out = os.path.join(ROOT, "build", flavor, "suites.c")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("/* generated by tools/build.py */\n#include \"tlib.h\"\n")
        fh.write("".join("extern const Tlib_Suite Suite_%s;\n" % n for n in names))
        fh.write("const Tlib_Suite *const Tlib_Suites[] = { %s };\n" % ", ".join("&Suite_%s" % n for n in names))
        fh.write("const unsigned Tlib_SuiteCount = %du;\n" % len(names))
    return out


def os_sources():
    """The integration lab's OS (os/*.c): AURIX only."""
    return sorted(glob.glob(os.path.join(ROOT, "os", "*.c")))


def build_tests(flavor, ref, test_mcu=None):
    gendir = gen(flavor, "test", test_set(flavor, test_mcu), test_arxml(flavor, test_mcu))
    sources, includes = common(flavor, ref, gendir)
    other = "spc58" if flavor == "aurix" else "aurix"
    tests = [f for f in sorted(glob.glob(os.path.join(ROOT, "tests", "test_*.c")))
             if os.path.basename(f) != "test_main.c" and not os.path.basename(f).endswith("_%s.c" % other)]
    sources += [os.path.join(ROOT, "app", "App.c"), os.path.join(ROOT, "app", "DoorLock.c"), os.path.join(ROOT, "app", "Comms.c"),
                os.path.join(ROOT, "tests", "test_main.c")] + tests + [write_suites(flavor, tests)]
    includes.append(os.path.join(ROOT, "tests"))
    if flavor == "aurix":   # the integration lab's OS (I1), for its own suite: never the generated Os_Cfg.c (the tests build their configurations)
        sources += os_sources() + [os.path.join(ROOT, "bswm", "BswM.c")]   # and BswM (I6), whose suite stubs EcuM and the callouts
        includes += [os.path.join(ROOT, "os"), os.path.join(ROOT, "bswm"), os.path.join(ROOT, "ecum")]
    out = os.path.join(ROOT, "build", flavor, "tests" + EXE)
    compile_exe(flavor, ref, sources, includes, out)
    return out


def build_snapshot(flavor, ref, vset, quiet=False, outdir=None):
    """build/<flavor>/snapshot.exe: tools/snapshot/main.c linked with the drivers, the generated configuration and the board of
    vset. --ref: the reference drivers on the fixture configuration (moved onto the set's board); else the learner's drivers on
    config/<flavor>/Mcal.arxml."""
    if ref:
        gendir = gen(flavor, "test", vset, test_arxml(flavor, None if vset == default_set(flavor) else vset))
    else:
        gendir = gen(flavor, "app", vset)
    sources, includes = common(flavor, ref, gendir)
    outdir = outdir or os.path.join(ROOT, "build", flavor)
    os.makedirs(outdir, exist_ok=True)
    stubs = write_test_stubs(gendir, os.path.join(outdir, "snapshot_stubs.c"))   # the fixture's notifications are the tests' functions
    # the snapshot does not run the application, but the generated Gpt configuration names App_Gpt10msNotification: App.c and
    # DoorLock.c (and Comms.c, which App.c calls) are linked for it, the same files build_app links minus app/main.c (the snapshot has its own main)
    sources += [os.path.join(ROOT, "app", "App.c"), os.path.join(ROOT, "app", "DoorLock.c"), os.path.join(ROOT, "app", "Comms.c"),
                os.path.join(ROOT, "tools", "snapshot", "main.c"), stubs]
    includes.append(os.path.join(ROOT, "vmcu"))
    out = os.path.join(outdir, "snapshot" + EXE)
    compile_exe(flavor, ref, sources, includes, out,
                "" if ref else ": your drivers in mcal/src do not compile, fix the errors above first (--ref builds the reference drivers)",
                quiet)
    return out


def take_snapshot(flavor, ref, vset, out):
    """Builds and runs the snapshot program; writes the JSON to out. Returns None, or the reason it failed."""
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if os.path.exists(out):
        os.remove(out)
    exe = build_snapshot(flavor, ref, vset)
    return run_snapshot(exe, ref, vset, out)


def run_snapshot(exe, ref, vset, out):
    try:
        r = subprocess.run([exe, "--variant", vset, "--build", "ref" if ref else "learner", "--out", out], cwd=ROOT,
                           capture_output=True, encoding="utf-8", errors="replace", timeout=TEST_TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return "the snapshot program did not finish within %d s: a wait loop in a driver that never ends?" % TEST_TIMEOUT_S
    if r.stderr.strip():
        print(r.stderr.strip())
    if r.returncode != 0 or not os.path.exists(out):
        return "the snapshot program stopped (exit code %d), no snapshot written" % r.returncode
    return None


def cmd_snapshot(args):
    if args.flavor != "aurix":
        print("SPC58 has no SPI steps: there is no register snapshot to take")
        return 0
    vset = args.test_mcu or args.variant
    out = os.path.abspath(args.out) if args.out else os.path.join(ROOT, "build", args.flavor, "snapshot.json")
    why = take_snapshot(args.flavor, args.ref, vset, out)
    if why:
        print("FAIL  " + why)
        return 1
    print("snapshot of %s (%s drivers): %s" % (vset, "reference" if args.ref else "your", rel(out)))
    return 0


STEP15_DIR = os.path.join(ROOT, "build", "aurix", "step15")   # step 15's own snapshot: build/aurix/snapshot.json is the learner's
STEP15_IMAGE_DIR = os.path.join(STEP15_DIR, "image")   # and its own image: build/aurix/image/ is the one you built yourself


class Problems(list):
    """The problems of a source check; .note is appended to its PASS or FAIL line (step 15: 'image skipped')."""
    note = ""


def step15_hint(ref, vset, snap):
    """The command that prints the full checker report of the step 15 run (the same board, configuration and snapshot)."""
    if ref:   # the reference run checks the fixture configuration moved onto the board
        board = "--arxml tests/config/aurix/Mcal.arxml" if vset == default_set("aurix") else "--test-mcu " + vset
        board = ("--variant %s " % vset if vset == default_set("aurix") else "") + board
    else:     # your run checks config/aurix/Mcal.arxml on the board
        board = "--variant " + vset
    return "full report: python tools/check_config.py %s --snapshot %s --image %s" % (
        board, rel(snap), rel(os.path.join(STEP15_IMAGE_DIR, "config.elf")))


def check_config_step(ref, variant, test_mcu):
    """Step 15: the configuration passes the checker. The snapshot is built with the drivers and configuration of the test build,
    in build/aurix/step15/ (never over a snapshot you took yourself). Returns the list of problems (empty: pass). Never raises for
    a learner build that does not compile. The configuration image is built too (build/aurix/step15/image/) and is the checker's third
    source; without the LLVM toolchain the step still checks ARXML and snapshot and its line says 'image skipped'."""
    import check_config
    import image as imagemod
    vset = test_mcu or variant
    out = os.path.join(STEP15_DIR, "snapshot.json")
    img, note, image_problem = None, "", None
    try:
        if os.path.exists(out):
            os.remove(out)
        exe = build_snapshot("aurix", ref, vset, quiet=True, outdir=STEP15_DIR)
        why = run_snapshot(exe, ref, vset, out)
        if why:
            return Problems(["snapshot: " + why])
        with open(out, encoding="utf-8") as f:
            snap = json.load(f)
        arxml = test_arxml("aurix", None if vset == default_set("aurix") else vset) if ref else os.path.join(ROOT, "config", "aurix", "Mcal.arxml")
        try:
            shutil.rmtree(STEP15_IMAGE_DIR, ignore_errors=True)
            img = imagemod.Image.load(build_image(ref, vset, STEP15_IMAGE_DIR))
        except ImageToolchainMissing:
            note = " (image skipped: no clang, ld.lld or llvm-objcopy)"
        except SystemExit as e:   # the image does not compile or link: an error of its own, the snapshot findings still count
            image_problem = "image: cannot build the configuration image: %s" % str(e).replace("ERROR ", "", 1).splitlines()[0]
        findings = check_config.check({"vs": load_set(vset), "arxml": read_arxml(arxml), "snapshot": snap, "image": img})
    except SystemExit as e:   # compile_exe / gen: a learner build that does not compile
        return Problems(["cannot build the snapshot or the image: %s" % e])
    except Exception as e:   # noqa: BLE001 - a broken file or driver is a finding, not a crash
        return Problems(["checker could not run: %s %s" % (type(e).__name__, e)])
    problems = Problems([image_problem] if image_problem else [])
    problems.note = note
    for f in findings:
        if f.severity != "error":
            continue
        row = next((r for r in f.rows if r.status in ("bad", "nm")), None)
        problems.append("%s / %s / %s: %s [%s: %s]" % (f.device, f.area, f.title, row.text if row else "", row.source if row else "?", f.layer))
    if problems:
        shown = Problems(problems[:3] + (["... %d more findings" % (len(problems) - 3)] if len(problems) > 3 else []) + [step15_hint(ref, vset, out)])
        shown.note = problems.note
        problems = shown
    return problems


# ----------------------------------------------------------------------------- step 18: the Comms app meets the requirements
STEP18_DIR = os.path.join(ROOT, "build", "aurix", "step18")   # its own build of the application: build/aurix/app.exe is yours
STEP18_MS = 1000
STEP18_LIMIT = 3   # problems listed before "... n more"


def comms_events(out):
    """The JSON events of an application run: (job events, load events, warnings). A load event may come after later-timed events
    of its advance, so the events are used by their own fields, not by their order."""
    jobs, loads, warns = [], [], []
    for line in out.splitlines():
        try:
            ev = json.loads(line)
        except ValueError:
            continue
        {"job": jobs, "load": loads, "warn": warns}.get(ev.get("type"), []).append(ev)
    return jobs, loads, warns


def comms_problems(jobs, loads, warns):
    """Problems of an application run against traffic.py: every item has an ok sequence and none is late, failed or missed; every
    10 ms window is within the bus and the SPI interrupt budget."""
    problems = []
    comms_warns = [w for w in warns if str(w.get("text", "")).startswith("Comms:")]   # the app's own warning, not any pin or bus warning
    for name, seq, period, deadline_us, _ in traffic.TRAFFIC:
        mine = [j for j in jobs if j.get("item") == name]
        ok = [j for j in mine if j["result"] == "ok"]
        worst = max((j["latencyNs"] for j in ok), default=0)
        late = [j for j in ok if j["latencyNs"] > deadline_us * 1000]
        failed = [j for j in mine if j["result"] == "failed"]
        missed = [j for j in mine if j["result"] == "missed"]
        if not ok:
            problems.append("%s (%s): no sequence ended ok in %d ms%s" % (name, seq, STEP18_MS, "; " + comms_warns[0]["text"] if comms_warns else ""))
        if late:
            problems.append("%s (%s): %d of %d sequences late, the slowest took %.0f us against the %d us deadline" % (
                name, seq, len(late), len(ok), max(j["latencyNs"] for j in late) / 1000.0, deadline_us))
        if failed:
            problems.append("%s (%s): %d sequences failed (first at %.3f ms)" % (name, seq, len(failed), failed[0]["t"] / 1e6))
        if missed:
            problems.append("%s (%s): %d periods missed, the sequence was still pending (first at %.3f ms)" % (
                name, seq, len(missed), missed[0]["t"] / 1e6))
    for w in loads:
        if w["busPct"] > traffic.BUS_BUDGET_PCT:
            problems.append("bus load %.2f %% in the %d ms window ending at %.1f ms, budget %g %%" % (
                w["busPct"], traffic.WINDOW_MS, w["t"] / 1e6, traffic.BUS_BUDGET_PCT))
            break
    for w in loads:
        if w["spiIsrPct"] > traffic.SPI_ISR_BUDGET_PCT:
            problems.append("Spi and DMA interrupt time %.2f %% in the %d ms window ending at %.1f ms, budget %g %%" % (
                w["spiIsrPct"], traffic.WINDOW_MS, w["t"] / 1e6, traffic.SPI_ISR_BUDGET_PCT))
            break
    return problems


def comms_summary(jobs, loads):
    """The comms part of the 'run' summary line (AURIX: the application has SPI traffic; SPC58 has none and prints nothing)."""
    if not jobs:
        return ""
    late = sum(1 for j in jobs if j["result"] == "ok" and j["latencyNs"] > j["deadlineNs"])
    return "; comms: %d sequences ok (%d late), %d failed, %d missed, bus load at most %.2f %%, Spi and DMA interrupt time at most %.2f %% per %d ms window" % (
        sum(1 for j in jobs if j["result"] == "ok"), late, sum(1 for j in jobs if j["result"] == "failed"),
        sum(1 for j in jobs if j["result"] == "missed"), max((w["busPct"] for w in loads), default=0.0),
        max((w["spiIsrPct"] for w in loads), default=0.0), traffic.WINDOW_MS)


def comms_step(ref, variant, test_mcu, arxml=None):
    """Step 18: the application's SPI traffic (app/Comms.c) meets the deadlines and budgets of tools/traffic.py. Builds the application
    in build/aurix/step18/ (yours: your drivers on config/aurix/Mcal.arxml; ref: the reference drivers on the fixture moved onto the
    board; arxml replaces that configuration), runs STEP18_MS ms of virtual time with events and judges the job and load events. Returns
    the list of problems (empty: pass); never raises for an application that does not build."""
    vset = test_mcu or variant
    try:
        exe = build_app("aurix", ref, vset, outdir=STEP18_DIR, arxml=arxml, quiet=True)
    except SystemExit as e:   # compile_exe / gen: a learner build that does not compile
        return Problems(["cannot build the application: %s" % e])
    except Exception as e:   # noqa: BLE001 - a broken file is a finding, not a crash
        return Problems(["could not build the application: %s %s" % (type(e).__name__, e)])
    try:
        r = subprocess.run([exe, "--events", "--max-ms", str(STEP18_MS)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace",
                           timeout=TEST_TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return Problems(["the application did not finish %d ms within %d s: a wait loop that never ends?" % (STEP18_MS, TEST_TIMEOUT_S)])
    if r.returncode != 0:
        return Problems(["the application stopped (exit code %d)" % r.returncode])
    jobs, loads, warns = comms_events(r.stdout)
    problems = comms_problems(jobs, loads, warns)
    if not problems:
        return Problems()
    board = step15_hint(ref, vset, "").split(" --snapshot")[0].replace("full report: ", "")
    shown = Problems(problems[:STEP18_LIMIT] + (["... %d more findings" % (len(problems) - STEP18_LIMIT)] if len(problems) > STEP18_LIMIT else []) +
                     ["estimate from the configuration: %s (rule Bus load estimate); run the application: python tools/build.py run%s" % (
                         board, " --ref" if ref else "")])
    return shown


# ----------------------------------------------------------------------------- configuration image (R5-2)
IMAGE_DIR = os.path.join(ROOT, "build", "aurix", "image")   # not step15/: step 15 keeps its snapshot there
IMAGE_BASE = 0x80000000   # flash address of the configuration (the lab's stand-in for a TriCore PFLASH address)
IMAGE_TOOLS = ("clang", "ld.lld", "llvm-objcopy")
IMAGE_FILES = ("config.elf", "config.hex", "config.map", "config.ld", "config_layout.json", "config_layout_check.c",
               "config_stubs.c", "Spi_PBcfg.o", "config_layout_check.o", "config_stubs.o")   # all the image build writes
# ARM little-endian stands in for TriCore: 32-bit, natural alignment, 4-byte pointers, int-sized enums
IMAGE_CFLAGS = ["--target=arm-none-eabi", "-nostdlib", "-ffreestanding", "-fno-common", "-fno-short-enums", "-std=c99", "-O0",
                "-Wall", "-Wextra", "-Werror"]


class ImageToolchainMissing(Exception):
    pass


def image_tools():
    """{name: path} of the image toolchain; raises ImageToolchainMissing naming what is missing."""
    found = {}
    for t in IMAGE_TOOLS:
        path = shutil.which(t)
        if path is None:   # a Windows LLVM install that is not on PATH
            for d in (r"C:\Program Files\LLVM\bin", "/usr/lib/llvm/bin"):
                cand = os.path.join(d, t + (".exe" if os.name == "nt" else ""))
                if os.path.exists(cand):
                    path = cand
        found[t] = path
    missing = [t for t, v in found.items() if v is None]
    if missing:
        raise ImageToolchainMissing("the configuration image needs %s (LLVM: clang, ld.lld, llvm-objcopy), not found on PATH" % ", ".join(missing))
    return found


def image_run(cmd, what):
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")
    if r.returncode != 0:
        sys.exit("ERROR %s failed:\n%s" % (what, (r.stdout + r.stderr).strip()))
    return r.stdout


def build_image(ref, vset, outdir=None, test_mcu=None, gendir=None):
    """Compiles Spi_PBcfg.c of the generated configuration (and only that file: the other *_PBcfg.c need the learner's Mcu.h, Port.h
    and Gpt.h, which are exercise files; the Spi structs are all the checker reads) with config_layout_check.c, links them at
    IMAGE_BASE and writes config.elf, config.hex and config.map to outdir. gendir: an already generated configuration (scenarios).
    Returns the ELF path. Raises ImageToolchainMissing."""
    tools = image_tools()
    import gen_config
    outdir = outdir or IMAGE_DIR
    if gendir is None and ref:
        gendir = gen("aurix", "test", vset, test_arxml("aurix", None if vset == default_set("aurix") else vset))
    elif gendir is None:
        gendir = gen("aurix", "app", vset)
    os.makedirs(outdir, exist_ok=True)   # outdir may be the user's: only the files this build writes are replaced, nothing else is deleted
    for n in IMAGE_FILES:
        if os.path.exists(os.path.join(outdir, n)):
            os.remove(os.path.join(outdir, n))
    lay = gen_config.config_layout()
    with open(os.path.join(outdir, "config_layout.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(lay, f, indent=1)
        f.write("\n")
    check_c = os.path.join(outdir, "config_layout_check.c")
    with open(check_c, "w", encoding="utf-8", newline="\n") as f:
        f.write(gen_config.config_layout_check_c(lay))
    cc = [tools["clang"]] + IMAGE_CFLAGS + ["-I" + os.path.join(ROOT, "mcal", "include"), "-I" + gendir]
    objs = []
    for src in (os.path.join(gendir, "Spi_PBcfg.c"), check_c):
        obj = os.path.join(outdir, os.path.basename(src)[:-2] + ".o")
        image_run(cc + ["-c", src, "-o", obj], "compiling " + rel(src))
        objs.append(obj)
    # Weak stubs give the notification functions the configuration names (Spi_Cfg.h declares exactly those: Test_* of the fixture, or
    # the application's) an address. Nothing else is stubbed: any other undefined symbol makes the link fail (a misspelled or missing
    # function in a configuration is an error, not a silent stub).
    with open(os.path.join(gendir, "Spi_Cfg.h"), encoding="utf-8") as f:
        undef = re.findall(r"^void (\w+)\(void\);", f.read(), re.M)
    stubs = os.path.join(outdir, "config_stubs.c")
    with open(stubs, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* generated by tools/build.py: weak stand-ins for the notification functions the configuration names */\n")
        f.write("".join("__attribute__((weak)) void %s(void) {}\n" % n for n in sorted(undef)))
    obj = os.path.join(outdir, "config_stubs.o")
    image_run(cc + ["-c", stubs, "-o", obj], "compiling config_stubs.c")
    objs.append(obj)
    ld = os.path.join(outdir, "config.ld")
    with open(ld, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* generated by tools/build.py: the configuration sits at flash 0x%08X */\n" % IMAGE_BASE)
        f.write("MEMORY { FLASH (rx) : ORIGIN = 0x%08X, LENGTH = 64K }\n" % IMAGE_BASE)
        f.write("SECTIONS {\n  .rodata : { *(.rodata*) } > FLASH\n  .data : { *(.data*) } > FLASH\n  .text : { *(.text*) } > FLASH\n"
                "  /DISCARD/ : { *(.comment) *(.ARM.attributes) *(.ARM.exidx*) *(.note*) }\n}\n")
    elf = os.path.join(outdir, "config.elf")
    image_run([tools["ld.lld"], "-T", ld, "-Map", os.path.join(outdir, "config.map"), "-e", "0", "-o", elf] + objs, "linking")
    image_run([tools["llvm-objcopy"], "-O", "ihex", elf, os.path.join(outdir, "config.hex")], "llvm-objcopy")
    return elf


def cmd_image(args):
    if args.flavor != "aurix":
        print("SPC58 has no SPI steps: there is no configuration image to build")
        return 0
    vset = args.test_mcu or args.variant
    outdir = os.path.abspath(args.out) if args.out else IMAGE_DIR
    try:
        elf = build_image(args.ref, vset, outdir)
    except ImageToolchainMissing as e:
        print("SKIPPED " + str(e))
        return 2
    print("configuration image of %s (%s): %s, config.hex, config.map in %s" % (
        vset, "reference fixture" if args.ref else "your Mcal.arxml", rel(elf), rel(outdir)))
    return 0


# ----------------------------------------------------------------------------- source checks
def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def strip_vmcu_calls(text):
    """Removes VMCU_xxx( ... ) with balanced parentheses: register access inside them is allowed."""
    out, i = [], 0
    for m in re.finditer(r"\bVMCU_\w+\s*\(", text):
        if m.start() < i:
            continue
        out.append(text[i:m.start()])
        depth, j = 1, m.end()
        while j < len(text) and depth:
            depth += {"(": 1, ")": -1}.get(text[j], 0)
            j += 1
        i = j
    out.append(text[i:])
    return "".join(out)


def check_drivers(ref):
    """Drivers must reach registers only through VMCU_* macros (they log, time and model each access)."""
    problems = []
    base = os.path.join(ROOT, "mcal", "reference" if ref else "src")
    for f in sorted(glob.glob(os.path.join(base, "**", "*.c"), recursive=True)):
        with open(f, encoding="utf-8") as fh:
            text = strip_vmcu_calls(strip_comments(fh.read()))
        for m in re.finditer(r"->\s*(%s)\b" % REG_FIELDS, text):
            line = text.count("\n", 0, m.start()) + 1
            problems.append("%s:%d: register %s used outside VMCU_READ/WRITE/MODIFY" % (rel(f), line, m.group(1)))
    return problems


def check_app():
    problems = []
    for f in sorted(glob.glob(os.path.join(ROOT, "app", "*.[ch]"))):
        with open(f, encoding="utf-8") as fh:
            text = strip_comments(fh.read())
        for m in re.finditer(FLAVOR_SYMBOLS, text):
            line = text.count("\n", 0, m.start()) + 1
            problems.append("%s:%d: '%s' belongs to one chip; app/ must use only MCAL APIs" % (rel(f), line, m.group(1)))
    return problems


def check_spi_wiring(flavor, variant, ref, test_mcu=None):
    """Step 8: the configuration routes the SPI pins of the board and selects its MISO pin."""
    if ref:
        arxml, vs = test_arxml(flavor, test_mcu), load_set(test_set(flavor, test_mcu))
    else:
        arxml, vs = os.path.join(ROOT, "config", flavor, "Mcal.arxml"), load_set(variant)
    try:
        modules = read_arxml(arxml)
    except (OSError, ET.ParseError, AttributeError) as e:
        return ["%s: cannot read: %s" % (rel(arxml), e)]
    return ["%s (variant set %s): %s" % (rel(arxml), vs["name"], p) for p in spi_wiring_problems(modules, vs)]


def run_checks(step, ref, flavor, variant, test_mcu=None):
    """Prints PASS/FAIL lines in the test runner's format; returns (passed, total)."""
    checks = []
    if step >= 1:
        checks.append((1, "drivers_use_vmcu_macros_for_registers", check_drivers(ref)))
    if step >= 5:
        checks.append((5, "app_has_no_chip_specific_symbols", check_app()))
    if step >= 8 and flavor == "aurix":   # SPC58 has no SPI steps
        checks.append((8, "config_routes_the_spi_pins_of_the_variant", check_spi_wiring(flavor, variant, ref, test_mcu)))
    if step >= 15 and flavor == "aurix":   # SPC58 has no SPI steps
        checks.append((15, "config_passes_the_checker", check_config_step(ref, variant, test_mcu)))
    if step >= 18 and flavor == "aurix":
        checks.append((18, "comms_meet_requirements", comms_step(ref, variant, test_mcu)))
    if step >= 19 and flavor == "aurix":   # the integration lab (I1)
        checks.append((19, "os_app_runs", os_steps(ref, variant, test_mcu)[19]))
    if step >= 20 and flavor == "aurix":
        checks.append((20, "os_timing_meets_requirements", os_steps(ref, variant, test_mcu)[20]))
    if step >= 21 and flavor == "aurix":   # I2
        checks.append((21, "os_shared_data_protected", os_steps(ref, variant, test_mcu)[21]))
    if step >= 22 and flavor == "aurix":   # I3
        checks.append((22, "os_isrs_and_stacks", os_steps(ref, variant, test_mcu)[22]))
    if step >= 23 and flavor == "aurix":   # I4
        checks.append((23, "os_startup_order", os_steps(ref, variant, test_mcu)[23]))
    if step >= 24 and flavor == "aurix":   # I6
        checks.append((24, "os_modes_sleep_and_wake", modes_step(ref, variant, test_mcu)))
    passed = 0
    for s, name, problems in checks:
        kind = "App" if s == 18 else ("Os " if s >= 19 else "Src")
        if problems:
            print("FAIL  [%d] %s   %s%s: %s" % (s, kind, name, getattr(problems, "note", ""), problems[0]))
            for p in problems[1:]:
                print("                  %s" % p)
        else:
            passed += 1
            print("PASS  [%d] %s   %s%s" % (s, kind, name, getattr(problems, "note", "")))
    return passed, len(checks)


# Python test files: (exercise step, suite name, file)
PY_TESTS = [(0, "Variants", "test_variants.py"), (0, "Pintable", "test_pintable.py"), (0, "Datasheet", "test_datasheet.py"),
            (0, "Chipspec", "test_chipspec.py"), (0, "Checker", "test_checker.py"), (0, "Traffic", "test_traffic.py"), (0, "Image", "test_image.py"),
            (0, "Scenarios", "test_scenarios.py"), (0, "OsGen", "test_os_gen.py"), (0, "Timing", "test_timing.py"),
            (0, "Modes", "test_modes.py"), (0, "DetLogTool", "test_detlog.py"), (7, "Gen", "test_gen.py")]


def run_py_tests(step, name, script):
    """Runs one unittest file; prints its summary line in the test runner's format; returns (passed, total)."""
    g = subprocess.run([sys.executable, os.path.join(ROOT, "tests", script)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")
    m = re.search(r"Ran (\d+) test", g.stderr)
    n = int(m.group(1)) if m else 0
    failed = len(re.findall(r"^(FAIL|ERROR):", g.stderr, re.M))
    if g.returncode != 0 and failed == 0:
        failed = max(1, n)
    m = re.search(r"skipped=(\d+)", g.stderr)
    skipped = " (%s skipped: see python tests/%s)" % (m.group(1), script) if m else ""
    print("Step %d · %s: %d/%d passed%s" % (step, name, n - failed, n, skipped))
    if g.returncode != 0:
        print(g.stderr)
    return n - failed, n


# ----------------------------------------------------------------------------- commands
def cmd_test(args):
    exe = build_tests(args.flavor, args.ref, args.test_mcu)
    passed = total = 0
    why = None   # why the test program did not finish
    try:
        r = subprocess.run([exe, "--step", str(args.step)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace", timeout=TEST_TIMEOUT_S)
        out, err = r.stdout, r.stderr
        if r.returncode not in (0, 1):
            why = "crashed (exit code %d)" % r.returncode
    except subprocess.TimeoutExpired as e:
        out = e.stdout.decode("utf-8", "replace") if isinstance(e.stdout, bytes) else (e.stdout or "")
        err = e.stderr.decode("utf-8", "replace") if isinstance(e.stderr, bytes) else (e.stderr or "")
        why = "did not finish within %d s (a wait loop that never ends?)" % TEST_TIMEOUT_S
    finished = False
    for line in out.splitlines():
        m = re.match(r"RESULT: (\d+)/(\d+) passed", line)
        if m:
            passed, total = int(m.group(1)), int(m.group(2))
            finished = True
        else:
            print(line)
    runs = [l for l in err.splitlines() if l.startswith("RUN ")]
    for line in err.splitlines():
        if line.strip() and not line.startswith("RUN "):
            print(line)
    if not finished:
        stuck = runs[-1][4:] if runs else "(before the first test)"
        print("FAIL  incomplete: the test program stopped in %s - it %s; the tests after it did not run." % (stuck, why or "ended without a RESULT line"))
        print("RESULT (%s%s): incomplete, the test program stopped in %s" % (args.flavor, ", reference" if args.ref else "", stuck))
        return 1
    p, t = run_checks(args.step, args.ref, args.flavor, args.variant, args.test_mcu)
    passed, total = passed + p, total + t
    for step, name, script in PY_TESTS:
        if args.step >= step:
            p, t = run_py_tests(step, name, script)
            passed, total = passed + p, total + t
    print("RESULT (%s%s): %d/%d passed" % (args.flavor, ", reference" if args.ref else "", passed, total))
    return 0 if passed == total else 1


def cmd_seeds(args):
    """The reference configuration and the reference suite of each AURIX seed board; one line per seed."""
    passed = 0
    for seed in range(args.start, args.start + args.count):
        spec = "seed:%d:aurix" % seed
        try:
            vs = load_set(spec)
            what = "%s %s" % (vs["mcu"]["chip"], vs["mcu"]["spiUnit"])
            problems = solve(vs)   # the generator accepts the reference configuration and step 8 finds nothing
        except VariantError as e:
            what, problems = "no board", str(e).splitlines()
        if problems:
            print("seed %d (%s): reference configuration not solvable: %s" % (seed, what, problems[0]))
            continue
        r = subprocess.run([sys.executable, os.path.abspath(__file__), "test", "--ref", "--test-mcu", spec], cwd=ROOT,
                           capture_output=True, encoding="utf-8", errors="replace")
        m = re.search(r"^RESULT \(aurix, reference\): (\d+)/(\d+) passed", r.stdout, re.M)
        if m and m.group(1) == m.group(2) and r.returncode == 0:
            passed += 1
            print("seed %d (%s): %s/%s" % (seed, what, m.group(1), m.group(2)))
        else:
            fails = [l for l in (r.stdout + r.stderr).splitlines() if l.startswith(("FAIL", "ERROR", "RESULT")) or "failed" in l]
            print("seed %d (%s): %s" % (seed, what, "%s/%s" % (m.group(1), m.group(2)) if m else "did not finish"))
            for line in fails[:10]:
                print("    " + line)
    print("RESULT seeds: %d/%d passed" % (passed, args.count))
    return 0 if passed == args.count else 1


def cmd_run(args):
    exe = build_app(args.flavor, args.ref, args.variant)
    try:
        r = subprocess.run([exe, "--events", "--max-ms", str(args.ms)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace", timeout=TEST_TIMEOUT_S)
        out, err, code = r.stdout, r.stderr, r.returncode
    except subprocess.TimeoutExpired as e:
        out = e.stdout.decode("utf-8", "replace") if isinstance(e.stdout, bytes) else (e.stdout or "")
        err = ""
        code = None
    counts = {}
    jobs, loads = [], []
    for line in out.splitlines():
        try:
            ev = json.loads(line)
        except ValueError:
            print(line)
            continue
        if ev["type"] == "job":
            jobs.append(ev)
        elif ev["type"] == "load":
            loads.append(ev)
        counts[ev["type"]] = counts.get(ev["type"], 0) + 1
        if ev["type"] in ("det", "warn"):
            print("%-4s t=%.3f ms  %s" % (ev["type"], ev["t"] / 1e6, ev.get("text") or "%s %s" % (ev["api"], ev["error"])))
    if err.strip():
        print(err.strip())
    if code is None:
        print("FAIL  the application did not finish within %d s: look for a wait loop that never ends (a register that never changes, or a flag that is never set)" % TEST_TIMEOUT_S)
        return 1
    if code != 0:
        print("FAIL  the application stopped early (exit code %d); the output above shows how far it got" % code)
    print("ran %d ms of virtual time: %d Gpt notifications, %d pin changes, %d DET reports, %d warnings" % (
        args.ms, counts.get("gpt", 0), counts.get("pin", 0), counts.get("det", 0), counts.get("warn", 0)) + comms_summary(jobs, loads))
    print("open the dashboard to see it live: node tools/dashboard.mjs --flavor %s" % args.flavor)
    return code


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")   # the step summary uses a middle dot
    ap = argparse.ArgumentParser(description="MCAL lab build driver")
    ap.add_argument("command", choices=["test", "run", "gen", "app", "sheets", "seeds", "snapshot", "image", "timing", "modes"])
    ap.add_argument("--flavor", choices=["aurix", "spc58"])
    ap.add_argument("--variant", help="variant set (one MCU variant name) for the app build, e.g. aurix-2 or seed:7:aurix")
    ap.add_argument("--seed", type=int, help="random variant set seed:N:<flavor> instead of --variant")
    ap.add_argument("--out", help="'sheets': folder for the datasheets (default build/<flavor>/datasheet); 'snapshot': the JSON file (default build/<flavor>/snapshot.json); 'image': the folder (default build/aurix/image)")
    ap.add_argument("--ref", action="store_true", help="link mcal/reference instead of mcal/src")
    ap.add_argument("--os", action="store_true", help="'app' and 'run': the application on the OS (integration lab, AURIX), build/aurix/os_app.exe")
    ap.add_argument("--step", type=int, default=99, help="run tests of exercise steps 0..N only")
    ap.add_argument("--ms", type=int, default=2000, help="virtual milliseconds for 'run'")
    ap.add_argument("--test-mcu", help="'test' only: run the tests on this MCU variant, e.g. aurix-fx-q2 or seed:6:aurix")
    ap.add_argument("--count", type=int, default=20, help="'seeds' only: how many seeds")
    ap.add_argument("--start", type=int, default=0, help="'seeds' only: the first seed")
    args = ap.parse_args()
    if args.command == "seeds":
        if args.count < 0 or args.start < 0:
            sys.exit("ERROR --count and --start must be 0 or more")
        return cmd_seeds(args)
    if args.test_mcu is not None:
        if args.command not in ("test", "snapshot", "image"):
            sys.exit("ERROR --test-mcu belongs to the 'test', 'snapshot' and 'image' commands")
        try:
            vs = load_set(test_set(args.flavor or "aurix", args.test_mcu))
        except VariantError as e:
            sys.exit("ERROR " + str(e).replace("\n", "\nERROR "))
        if args.flavor is not None and args.flavor != vs["flavor"]:
            sys.exit("ERROR --flavor %s disagrees with the MCU variant %s (%s)" % (args.flavor, args.test_mcu, vs["flavor"]))
        args.flavor = vs["flavor"]
    if args.seed is not None:
        if args.variant is not None:
            sys.exit("ERROR give --variant or --seed, not both")
        if args.seed < 0:
            sys.exit("ERROR --seed must be 0 or more")
        args.variant = "seed:%d:%s" % (args.seed, args.flavor or "aurix")
    if args.variant is None:
        args.flavor = args.flavor or "aurix"
        args.variant = default_set(args.flavor)
    else:
        try:
            vs = load_set(args.variant)
        except VariantError as e:
            sys.exit("ERROR " + str(e).replace("\n", "\nERROR "))
        if args.flavor is not None and args.flavor != vs["flavor"]:
            sys.exit("ERROR --flavor %s disagrees with the MCU variant %s (%s): leave --flavor out" % (
                args.flavor, vs["mcu"]["name"], vs["flavor"]))
        args.flavor = vs["flavor"]
    if (args.os or args.command in ("timing", "modes")) and args.flavor != "aurix":
        sys.exit("ERROR the application on the OS (integration lab) is AURIX only")
    if args.os and args.command not in ("app", "run"):
        sys.exit("ERROR --os belongs to the 'app' and 'run' commands ('timing' always runs the application on the OS)")
    if args.command == "timing":
        return cmd_timing(args)
    if args.command == "modes":
        return cmd_modes(args)
    if args.command == "app" and args.os:
        build_os_app(args.ref, args.variant)
        return 0
    if args.command == "run" and args.os:
        return cmd_timing(args)
    if args.command == "gen":
        gen(args.flavor, "app", args.variant)
        gen(args.flavor, "test", default_set(args.flavor))
        return 0
    if args.command == "app":
        build_app(args.flavor, args.ref, args.variant)
        return 0
    if args.command == "snapshot":
        return cmd_snapshot(args)
    if args.command == "image":
        return cmd_image(args)
    if args.command == "sheets":
        write_sheets(args.flavor, args.variant, args.out)
        return 0
    if args.command == "run":
        return cmd_run(args)
    return cmd_test(args)


if __name__ == "__main__":
    sys.exit(main())
