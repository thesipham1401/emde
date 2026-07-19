#!/usr/bin/env python3
"""
01_query.py - READ an ECU configuration and answer questions about it.

The most common scripting task by far. Before you can automate anything you
need to reliably navigate: module -> containers -> parameters -> references.

Run:  python3 01_query.py [config.arxml]
"""
import sys
import arxml


def banner(title):
    print(f"\n{'=' * 66}\n{title}\n{'=' * 66}")


def main(path="data/sample_ecu.arxml"):
    tree, root = arxml.load(path)
    print(f"Configuration: {path}")

    # ---------------------------------------------------------------- 1
    banner("1. Module inventory")
    for m in arxml.modules(root):
        name = arxml.short_name(m)
        n_containers = len(list(arxml.containers(m)))
        variant = m.find(arxml.q("IMPLEMENTATION-CONFIG-VARIANT"))
        print(f"  {name:<8} {n_containers:>3} containers   "
              f"variant={variant.text if variant is not None else 'n/a'}")

    # ---------------------------------------------------------------- 2
    banner("2. Com signals (the classic 'what is configured?' query)")
    com = arxml.module(root, "Com")
    if com is None:
        print("  no Com module in this configuration")
        return 0

    signals = list(arxml.of_definition(com, "ComSignal"))
    print(f"  {'Signal':<26} {'Size':>4} {'Pos':>4}  {'Type':<7} {'Endianness':<12} I-PDU")
    print(f"  {'-'*26} {'-'*4} {'-'*4}  {'-'*7} {'-'*12} {'-'*20}")
    for s in signals:
        ipdu = arxml.get_ref(s, "ComSignalIPduRef") or ""
        print(f"  {arxml.short_name(s):<26} "
              f"{arxml.get_int(s,'ComBitSize',0):>4} "
              f"{arxml.get_int(s,'ComBitPosition',0):>4}  "
              f"{arxml.get_param(s,'ComSignalType',''):<7} "
              f"{arxml.get_param(s,'ComSignalEndianness',''):<12} "
              f"{ipdu.rsplit('/',1)[-1]}")

    # ---------------------------------------------------------------- 3
    banner("3. I-PDUs, with their signals resolved (following references)")
    index = arxml.build_path_index(root)
    ipdus = list(arxml.of_definition(com, "ComIPdu"))

    for pdu in ipdus:
        pdu_path = arxml.short_name_path(root, pdu)
        direction = arxml.get_param(pdu, "ComIPduDirection", "?")
        timing = (arxml.get_param(pdu, "ComTxIPduCycleTime")
                  or arxml.get_param(pdu, "ComRxIPduTimeout") or "-")
        print(f"\n  {arxml.short_name(pdu)}  [{direction}]  timing={timing}s")

        members = [s for s in signals
                   if arxml.get_ref(s, "ComSignalIPduRef") == pdu_path]
        used_bits = 0
        for s in members:
            size = arxml.get_int(s, "ComBitSize", 0)
            used_bits += size
            print(f"      {arxml.short_name(s):<26} bits "
                  f"{arxml.get_int(s,'ComBitPosition',0):>3}.."
                  f"{arxml.get_int(s,'ComBitPosition',0)+size-1:<3}")
        if not members:
            print("      (no signals mapped)")
        else:
            print(f"      -> {len(members)} signal(s), {used_bits} bits of payload used")

    # ---------------------------------------------------------------- 4
    banner("4. Cross-module query: CanIf PDUs and their CAN IDs")
    canif = arxml.module(root, "CanIf")
    if canif is not None:
        # Tx and Rx containers use direction-specific parameter names, so pair
        # each container definition with the parameter names it actually uses.
        for def_name, kind, id_param, dlc_param in (
                ("CanIfTxPduCfg", "TX", "CanIfTxPduCanId", "CanIfTxPduDlc"),
                ("CanIfRxPduCfg", "RX", "CanIfRxPduCanId", "CanIfRxPduDlc")):
            for c in arxml.of_definition(canif, def_name):
                can_id = arxml.get_int(c, id_param, 0)
                dlc = arxml.get_int(c, dlc_param, 0)
                print(f"  {kind}  {arxml.short_name(c):<28} "
                      f"CAN ID 0x{can_id:03X} ({can_id})   DLC={dlc}")

    # ---------------------------------------------------------------- 5
    banner("5. Os tasks by priority (sorting a config query)")
    os_mod = arxml.module(root, "Os")
    if os_mod is not None:
        tasks = list(arxml.of_definition(os_mod, "OsTask"))
        for t in sorted(tasks, key=lambda x: -arxml.get_int(x, "OsTaskPriority", 0)):
            print(f"  priority {arxml.get_int(t,'OsTaskPriority',0):>3}  "
                  f"{arxml.short_name(t):<16} "
                  f"schedule={arxml.get_param(t,'OsTaskSchedule','?')}")

    # ---------------------------------------------------------------- 6
    banner("6. Reference integrity (a preview of 07_validate.py)")
    dangling = 0
    for c in arxml.containers(root):
        for ref_name, target, _ in arxml.refs(c):
            if arxml.resolve(index, target) is None:
                print(f"  DANGLING  {arxml.short_name(c)}.{ref_name} -> {target}")
                dangling += 1
    print(f"  {dangling} dangling reference(s)")

    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
