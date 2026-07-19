#!/usr/bin/env python3
"""
04_modify.py - safely EDIT an existing configuration.

The bulk-edit is where scripting earns its keep: "raise every Rx timeout by
50%", "renumber all handle IDs", "add a signal to every PDU". Doing that by
hand in a GUI across 400 containers is where mistakes come from.

Three rules this script demonstrates:
  1. NEVER edit in place. Read, modify, write to a NEW file, then diff.
  2. Only touch what you matched. set_param() refuses to invent parameters.
  3. Report every change you make, so the edit is reviewable.

Run:  python3 04_modify.py [in.arxml] [out.arxml]
"""
import sys
import arxml

COM_SIGNAL_DEF = "/AUTOSAR/EcucDefs/Com/ComConfig/ComSignal"


def bulk_scale_rx_timeouts(root, factor, log):
    """Multiply every ComRxIPduTimeout by `factor`."""
    com = arxml.module(root, "Com")
    if com is None:
        return
    for pdu in arxml.of_definition(com, "ComIPdu"):
        current = arxml.get_param(pdu, "ComRxIPduTimeout")
        if current is None:
            continue                      # SEND pdus have no Rx timeout
        new = round(float(current) * factor, 4)
        arxml.set_param(pdu, "ComRxIPduTimeout", f"{new:.3f}")
        log.append(f"{arxml.short_name(pdu)}: ComRxIPduTimeout "
                   f"{current} -> {new:.3f}")


def renumber_handle_ids(root, log):
    """Assign contiguous ComIPduHandleId values in document order.

    Handle IDs must be dense and unique - generated code indexes arrays with
    them. After adding or deleting PDUs by hand they usually are not.
    """
    com = arxml.module(root, "Com")
    if com is None:
        return
    for new_id, pdu in enumerate(arxml.of_definition(com, "ComIPdu")):
        old = arxml.get_param(pdu, "ComIPduHandleId")
        if old != str(new_id):
            arxml.set_param(pdu, "ComIPduHandleId", new_id)
            log.append(f"{arxml.short_name(pdu)}: ComIPduHandleId "
                       f"{old} -> {new_id}")


def add_signal(root, name, bit_size, bit_position, sig_type, ipdu_name, log):
    """Append a new ComSignal container, wired to an existing I-PDU.

    Note the deliberate guard: we refuse to create a signal pointing at a PDU
    that does not exist. Creating dangling references is the single easiest way
    for a generation script to produce a config the generator will reject.
    """
    com = arxml.module(root, "Com")
    index = arxml.build_path_index(root)
    ipdu_path = f"/ActiveEcuC/Com/ComConfig/{ipdu_name}"

    if arxml.resolve(index, ipdu_path) is None:
        log.append(f"REFUSED to add {name}: I-PDU {ipdu_name} does not exist")
        return False

    if any(arxml.short_name(s) == f"ComSignal_{name}"
           for s in arxml.of_definition(com, "ComSignal")):
        log.append(f"REFUSED to add {name}: SHORT-NAME already exists")
        return False

    # find the SUB-CONTAINERS element that holds the signals
    holder = None
    for c in arxml.containers(com):
        if arxml.short_name(c) == "ComConfig":
            holder = c.find(arxml.q("SUB-CONTAINERS"))
    if holder is None:
        return False

    import xml.etree.ElementTree as ET
    cont = ET.SubElement(holder, arxml.q("ECUC-CONTAINER-VALUE"))
    ET.SubElement(cont, arxml.q("SHORT-NAME")).text = f"ComSignal_{name}"
    d = ET.SubElement(cont, arxml.q("DEFINITION-REF"))
    d.set("DEST", "ECUC-PARAM-CONF-CONTAINER-DEF")
    d.text = COM_SIGNAL_DEF

    arxml.add_param(cont, f"{COM_SIGNAL_DEF}/ComBitSize", bit_size)
    arxml.add_param(cont, f"{COM_SIGNAL_DEF}/ComBitPosition", bit_position)
    arxml.add_param(cont, f"{COM_SIGNAL_DEF}/ComSignalEndianness",
                    "BIG_ENDIAN", numerical=False)
    arxml.add_param(cont, f"{COM_SIGNAL_DEF}/ComSignalType",
                    sig_type, numerical=False)

    rv = ET.SubElement(cont, arxml.q("REFERENCE-VALUES"))
    rev = ET.SubElement(rv, arxml.q("ECUC-REFERENCE-VALUE"))
    rd = ET.SubElement(rev, arxml.q("DEFINITION-REF"))
    rd.set("DEST", "ECUC-REFERENCE-DEF")
    rd.text = f"{COM_SIGNAL_DEF}/ComSignalIPduRef"
    vr = ET.SubElement(rev, arxml.q("VALUE-REF"))
    vr.set("DEST", "ECUC-CONTAINER-VALUE")
    vr.text = ipdu_path

    log.append(f"ADDED ComSignal_{name} ({bit_size} bits @ {bit_position}) "
               f"-> {ipdu_name}")
    return True


def main(in_path="data/sample_ecu.arxml", out_path="out/modified_ecu.arxml"):
    import os
    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)

    tree, root = arxml.load(in_path)
    log = []

    print(f"Reading {in_path}\n")

    # ---- edit 1: bulk parameter change ---------------------------------
    bulk_scale_rx_timeouts(root, factor=1.5, log=log)

    # ---- edit 2: structural fix ----------------------------------------
    renumber_handle_ids(root, log=log)

    # ---- edit 3: add new elements --------------------------------------
    add_signal(root, "SteeringAngle", 16, 32, "SINT16",
               "ComIPdu_ChassisData", log)

    # ---- edit 4: two edits that SHOULD be refused ----------------------
    add_signal(root, "Nonsense", 8, 0, "UINT8", "ComIPdu_Imaginary", log)
    add_signal(root, "VehicleSpeed", 16, 0, "UINT16",
               "ComIPdu_ChassisData", log)   # duplicate name

    # ---- report ---------------------------------------------------------
    print("Changes")
    print("-" * 66)
    for entry in log:
        marker = "  !!" if entry.startswith("REFUSED") else "  ->"
        print(f"{marker} {entry}")
    print("-" * 66)
    applied = sum(1 for e in log if not e.startswith("REFUSED"))
    refused = sum(1 for e in log if e.startswith("REFUSED"))
    print(f"{applied} change(s) applied, {refused} refused\n")

    arxml.save(tree, out_path)
    print(f"Wrote {out_path}")
    print(f"\nNow compare them:\n    python3 03_diff.py {in_path} {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
