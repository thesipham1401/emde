#!/usr/bin/env python3
"""
05_generate.py - GENERATE an ECU configuration from a specification.

This is the highest-leverage pattern in BSW configuration work. The
communication matrix arrives as a spreadsheet, a DBC export, or an OEM
database. Hand-entering 300 signals into a config tool is slow, and worse,
it desynchronises the moment the matrix is revised.

Instead: keep the spec as the single source of truth, generate the config,
and regenerate whenever the spec changes.

Input:  data/signals.csv
Output: out/generated_ecu.arxml

Run:  python3 05_generate.py [signals.csv] [out.arxml]
"""
import csv
import os
import sys
import xml.etree.ElementTree as ET
import arxml

NS = arxml.NS_URI
COM_DEF = "/AUTOSAR/EcucDefs/Com"
SIG_DEF = f"{COM_DEF}/ComConfig/ComSignal"
PDU_DEF = f"{COM_DEF}/ComConfig/ComIPdu"


def sub(parent, tag, text=None, **attrs):
    """Create a namespaced child element - the whole builder rests on this."""
    e = ET.SubElement(parent, arxml.q(tag))
    if text is not None:
        e.text = str(text)
    for k, v in attrs.items():
        e.set(k, v)
    return e


def num_param(container, def_path, value):
    p = sub(container, "ECUC-NUMERICAL-PARAM-VALUE")
    sub(p, "DEFINITION-REF", def_path, DEST="ECUC-INTEGER-PARAM-DEF")
    sub(p, "VALUE", value)


def txt_param(container, def_path, value):
    p = sub(container, "ECUC-TEXTUAL-PARAM-VALUE")
    sub(p, "DEFINITION-REF", def_path, DEST="ECUC-ENUMERATION-PARAM-DEF")
    sub(p, "VALUE", value)


def read_spec(csv_path):
    with open(csv_path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def validate_spec(rows):
    """Check the SPEC before generating. Catching an error here is far cheaper
    than generating a config that the BSW generator later rejects."""
    problems = []
    seen = set()

    for i, r in enumerate(rows, start=2):        # line 1 is the header
        name = r["signal_name"]
        if name in seen:
            problems.append(f"line {i}: duplicate signal '{name}'")
        seen.add(name)

        size = int(r["bit_size"])
        if not 1 <= size <= 64:
            problems.append(f"line {i}: {name} bit_size {size} outside 1..64")

        if r["endianness"] not in ("BIG_ENDIAN", "LITTLE_ENDIAN"):
            problems.append(f"line {i}: {name} bad endianness '{r['endianness']}'")

    # overlap detection per PDU - the defect this kind of script exists to prevent
    by_pdu = {}
    for r in rows:
        by_pdu.setdefault(r["ipdu"], []).append(r)

    for pdu, members in by_pdu.items():
        occupied = {}
        for r in sorted(members, key=lambda x: int(x["bit_position"])):
            start = int(r["bit_position"])
            for bit in range(start, start + int(r["bit_size"])):
                if bit in occupied:
                    problems.append(
                        f"{pdu}: '{r['signal_name']}' overlaps "
                        f"'{occupied[bit]}' at bit {bit}")
                    break
                occupied[bit] = r["signal_name"]
        if occupied and max(occupied) > 63:
            problems.append(f"{pdu}: uses bit {max(occupied)}, "
                            f"beyond a classic CAN frame (0..63)")

    return problems


def build(rows):
    """Construct the ARXML document from the spec rows."""
    root = ET.Element(arxml.q("AUTOSAR"))
    pkgs = sub(root, "AR-PACKAGES")
    pkg = sub(pkgs, "AR-PACKAGE")
    sub(pkg, "SHORT-NAME", "ActiveEcuC")
    elements = sub(pkg, "ELEMENTS")

    mod = sub(elements, "ECUC-MODULE-CONFIGURATION-VALUES")
    sub(mod, "SHORT-NAME", "Com")
    sub(mod, "DEFINITION-REF", COM_DEF, DEST="ECUC-MODULE-DEF")
    sub(mod, "IMPLEMENTATION-CONFIG-VARIANT", "VARIANT-PRE-COMPILE")
    containers = sub(mod, "CONTAINERS")

    cfg = sub(containers, "ECUC-CONTAINER-VALUE")
    sub(cfg, "SHORT-NAME", "ComConfig")
    sub(cfg, "DEFINITION-REF", f"{COM_DEF}/ComConfig",
        DEST="ECUC-PARAM-CONF-CONTAINER-DEF")
    subs = sub(cfg, "SUB-CONTAINERS")

    # --- one container per distinct I-PDU, in first-appearance order ----
    pdu_order, pdu_dir = [], {}
    for r in rows:
        if r["ipdu"] not in pdu_dir:
            pdu_order.append(r["ipdu"])
            pdu_dir[r["ipdu"]] = r["direction"]

    for handle_id, pdu_name in enumerate(pdu_order):
        c = sub(subs, "ECUC-CONTAINER-VALUE")
        sub(c, "SHORT-NAME", pdu_name)
        sub(c, "DEFINITION-REF", PDU_DEF, DEST="ECUC-PARAM-CONF-CONTAINER-DEF")
        pv = sub(c, "PARAMETER-VALUES")
        txt_param(pv, f"{PDU_DEF}/ComIPduDirection", pdu_dir[pdu_name])
        num_param(pv, f"{PDU_DEF}/ComIPduHandleId", handle_id)
        if pdu_dir[pdu_name] == "SEND":
            num_param(pv, f"{PDU_DEF}/ComTxIPduCycleTime", "0.010")
        else:
            num_param(pv, f"{PDU_DEF}/ComRxIPduTimeout", "0.100")

    # --- one container per signal ---------------------------------------
    for r in rows:
        c = sub(subs, "ECUC-CONTAINER-VALUE")
        sub(c, "SHORT-NAME", f"ComSignal_{r['signal_name']}")
        sub(c, "DEFINITION-REF", SIG_DEF, DEST="ECUC-PARAM-CONF-CONTAINER-DEF")

        pv = sub(c, "PARAMETER-VALUES")
        num_param(pv, f"{SIG_DEF}/ComBitSize", r["bit_size"])
        num_param(pv, f"{SIG_DEF}/ComBitPosition", r["bit_position"])
        txt_param(pv, f"{SIG_DEF}/ComSignalEndianness", r["endianness"])
        txt_param(pv, f"{SIG_DEF}/ComSignalType", r["signal_type"])

        rv = sub(c, "REFERENCE-VALUES")
        rev = sub(rv, "ECUC-REFERENCE-VALUE")
        sub(rev, "DEFINITION-REF", f"{SIG_DEF}/ComSignalIPduRef",
            DEST="ECUC-REFERENCE-DEF")
        sub(rev, "VALUE-REF", f"/ActiveEcuC/Com/ComConfig/{r['ipdu']}",
            DEST="ECUC-CONTAINER-VALUE")

    return ET.ElementTree(root)


def main(csv_path="data/signals.csv", out_path="out/generated_ecu.arxml"):
    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)

    rows = read_spec(csv_path)
    print(f"Spec: {csv_path}  ({len(rows)} signals)\n")

    problems = validate_spec(rows)
    if problems:
        print("SPEC REJECTED - fix the source data, not the generated config:")
        for p in problems:
            print(f"  * {p}")
        return 1
    print("Spec validated: no duplicates, sizes in range, no bit overlaps.\n")

    tree = build(rows)
    arxml.save(tree, out_path)
    print(f"Generated {out_path}")

    # prove the result is loadable and correct by reading it back
    _, root = arxml.load(out_path)
    com = arxml.module(root, "Com")
    n_sig = len(list(arxml.of_definition(com, "ComSignal")))
    n_pdu = len(list(arxml.of_definition(com, "ComIPdu")))
    print(f"Read back: {n_pdu} I-PDU(s), {n_sig} signal(s)")

    index = arxml.build_path_index(root)
    dangling = [t for c in arxml.containers(root)
                for _, t, _ in arxml.refs(c)
                if arxml.resolve(index, t) is None]
    print(f"Dangling references: {len(dangling)}")

    print("\nThe point: the CSV is the source of truth. Change the matrix,")
    print("re-run this, and the configuration follows automatically.")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
