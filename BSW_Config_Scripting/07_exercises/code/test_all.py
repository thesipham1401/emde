#!/usr/bin/env python3
"""
test_all.py - regression tests for the library and every script.

No pytest required; runs on a bare Python install. This is itself an example
of the pattern the workspace teaches: automated checks you can drop into CI so
a change that breaks config handling is caught before it merges.

Run:  python3 test_all.py
Exit: 0 = all passed, 1 = a test failed
"""
import io
import os
import sys
import contextlib
import importlib

import arxml

SAMPLE = "data/sample_ecu.arxml"
VARIANT = "data/sample_ecu_variant.arxml"

_passed = 0
_failed = 0


def check(name, cond):
    global _passed, _failed
    if cond:
        _passed += 1
        print(f"  [ok]   {name}")
    else:
        _failed += 1
        print(f"  [FAIL] {name}")


def run_script(module_name, *args):
    """Import a numbered script and call its main(), capturing stdout+exit."""
    mod = importlib.import_module(module_name)
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        rc = mod.main(*args)
    return rc, buf.getvalue()


# ---------------------------------------------------------------- library
def test_library():
    print("\nlibrary (arxml.py)")
    tree, root = arxml.load(SAMPLE)

    mods = [arxml.short_name(m) for m in arxml.modules(root)]
    check("finds all three modules", mods == ["Com", "CanIf", "Os"])

    com = arxml.module(root, "Com")
    sigs = list(arxml.of_definition(com, "ComSignal"))
    check("finds 3 Com signals", len(sigs) == 3)

    s = next(x for x in sigs if arxml.short_name(x) == "ComSignal_VehicleSpeed")
    check("reads ComBitSize as int", arxml.get_int(s, "ComBitSize") == 16)
    check("get_int handles missing param", arxml.get_int(s, "Nope", -1) == -1)

    check("reads a reference target",
          arxml.get_ref(s, "ComSignalIPduRef").endswith("ComIPdu_ChassisData"))

    index = arxml.build_path_index(root)
    check("resolves a valid reference",
          arxml.resolve(index, arxml.get_ref(s, "ComSignalIPduRef")) is not None)
    check("dangling reference resolves to None",
          arxml.resolve(index, "/ActiveEcuC/Com/Nope") is None)

    # set_param must not invent parameters
    ok = arxml.set_param(s, "ComBitSize", 24)
    check("set_param updates an existing param", ok and arxml.get_int(s, "ComBitSize") == 24)
    check("set_param refuses a missing param", arxml.set_param(s, "Ghost", 1) is False)

    flat = arxml.flatten(root)
    check("flatten yields container records", len(flat) == 11)


# ---------------------------------------------------------------- roundtrip
def test_roundtrip(tmp="out/_roundtrip.arxml"):
    print("\nround-trip (load -> save -> load is stable)")
    tree, root = arxml.load(SAMPLE)
    before = arxml.flatten(root)
    os.makedirs("out", exist_ok=True)
    arxml.save(tree, tmp)
    _, root2 = arxml.load(tmp)
    after = arxml.flatten(root2)
    check("semantic content preserved through save/load", before == after)


# ---------------------------------------------------------------- scripts
def test_query():
    print("\n01_query.py")
    rc, out = run_script("01_query", SAMPLE)
    check("exits 0", rc == 0)
    check("lists VehicleSpeed", "ComSignal_VehicleSpeed" in out)
    check("reports 0 dangling on the valid config", "0 dangling reference(s)" in out)


def test_report():
    print("\n02_report.py")
    rc, out = run_script("02_report", SAMPLE)
    check("exits 0", rc == 0)
    check("wrote the CSV", os.path.exists("out/com_signals.csv"))
    check("wrote the markdown", os.path.exists("out/config_report.md"))
    with open("out/com_signals.csv") as f:
        lines = f.read().splitlines()
    check("CSV has header + 3 signal rows", len(lines) == 4)


def test_diff():
    print("\n03_diff.py")
    rc, out = run_script("03_diff", SAMPLE, VARIANT)
    check("returns non-zero when configs differ", rc == 1)
    check("detects the added BrakePressure", "ComSignal_BrakePressure" in out and "ADDED" in out)
    check("detects the removed CoolantTemp", "ComSignal_CoolantTemp" in out and "REMOVED" in out)
    check("detects the timeout change", "0.100" in out and "0.200" in out)

    rc2, _ = run_script("03_diff", SAMPLE, SAMPLE)
    check("identical configs return 0", rc2 == 0)


def test_modify():
    print("\n04_modify.py")
    rc, out = run_script("04_modify", SAMPLE, "out/_modified.arxml")
    check("exits 0", rc == 0)
    check("refuses the dangling-PDU add", "REFUSED" in out and "Imaginary" in out)
    check("refuses the duplicate-name add", "already exists" in out)
    # the written file must be valid and gain exactly one signal
    _, root = arxml.load("out/_modified.arxml")
    com = arxml.module(root, "Com")
    names = [arxml.short_name(s) for s in arxml.of_definition(com, "ComSignal")]
    check("added SteeringAngle", "ComSignal_SteeringAngle" in names)
    check("did not add the refused signals", "ComSignal_Nonsense" not in names)


def test_generate():
    print("\n05_generate.py")
    rc, out = run_script("05_generate", "data/signals.csv", "out/_generated.arxml")
    check("exits 0 on a valid spec", rc == 0)
    _, root = arxml.load("out/_generated.arxml")
    com = arxml.module(root, "Com")
    check("generated 7 signals", len(list(arxml.of_definition(com, "ComSignal"))) == 7)
    check("generated 2 PDUs", len(list(arxml.of_definition(com, "ComIPdu"))) == 2)
    # generated config must itself be free of dangling refs
    index = arxml.build_path_index(root)
    dangling = [t for c in arxml.containers(root)
                for _, t, _ in arxml.refs(c) if arxml.resolve(index, t) is None]
    check("generated config has no dangling references", len(dangling) == 0)


def test_codegen():
    print("\n06_codegen.py")
    rc, out = run_script("06_codegen", SAMPLE)
    check("exits 0", rc == 0)
    check("wrote Com_Cfg.h", os.path.exists("out/Com_Cfg.h"))
    check("wrote Com_Cfg.c", os.path.exists("out/Com_Cfg.c"))
    with open("out/Com_Cfg.h") as f:
        h = f.read()
    check("header defines the signal count", "COM_NUM_SIGNALS  (3U)" in h)
    check("header exposes the config table", "Com_SignalConfig[COM_NUM_SIGNALS]" in h)


def test_validate():
    print("\n07_validate.py")
    rc_ok, out_ok = run_script("07_validate", SAMPLE)
    check("valid config passes (exit 0)", rc_ok == 0)
    check("valid config reports clean", "clean - no findings" in out_ok)

    rc_bad, out_bad = run_script("07_validate", VARIANT)
    check("defective config fails (exit 1)", rc_bad == 1)
    check("catches the dangling reference", "DANGLING-REF" in out_bad)
    check("catches the duplicate name", "DUPLICATE-NAME" in out_bad)
    check("catches the out-of-range bit size", "SIZE-RANGE" in out_bad)


def main():
    # run from the script's own directory so relative data paths resolve
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    print("=" * 60)
    print("BSW config scripting - regression tests")
    print("=" * 60)

    test_library()
    test_roundtrip()
    test_query()
    test_report()
    test_diff()
    test_modify()
    test_generate()
    test_codegen()
    test_validate()

    print("\n" + "=" * 60)
    print(f"{_passed} passed, {_failed} failed")
    print("=" * 60)
    return 1 if _failed else 0


if __name__ == "__main__":
    sys.exit(main())
