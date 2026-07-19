#!/usr/bin/env python3
"""
07_validate.py - a configuration linter, the thing you put in CI.

A config tool checks its own rules, but many project-specific constraints live
outside it: naming conventions, ID ranges, cross-module consistency, payload
budgets. Encoding those as automated checks turns "we noticed this in review
three weeks later" into "the pipeline blocked the merge".

Each check is a small function returning a list of Finding objects. Adding a
project rule = adding one function to CHECKS.

Run:  python3 07_validate.py [config.arxml]
Exit: 0 = clean, 1 = errors found  (fail the build)
"""
import sys
import arxml

ERROR, WARN = "ERROR", "WARN"


class Finding:
    __slots__ = ("level", "rule", "where", "msg")

    def __init__(self, level, rule, where, msg):
        self.level, self.rule, self.where, self.msg = level, rule, where, msg

    def __str__(self):
        return f"  [{self.level:<5}] {self.rule:<22} {self.where}: {self.msg}"


# --------------------------------------------------------------------------
# individual checks - each takes (root, index) and yields Findings
# --------------------------------------------------------------------------

def check_dangling_refs(root, index):
    for c in arxml.containers(root):
        for ref_name, target, _ in arxml.refs(c):
            if arxml.resolve(index, target) is None:
                yield Finding(ERROR, "DANGLING-REF", arxml.short_name(c),
                              f"{ref_name} -> {target} (target does not exist)")


def check_duplicate_shortnames(root, index):
    seen = {}
    for c in root.iter(arxml.q("ECUC-CONTAINER-VALUE")):
        name = arxml.short_name(c)
        seen.setdefault(name, 0)
        seen[name] += 1
    for name, count in seen.items():
        if count > 1:
            yield Finding(ERROR, "DUPLICATE-NAME", name,
                          f"SHORT-NAME appears {count} times (must be unique)")


def check_signal_bit_size(root, index):
    com = arxml.module(root, "Com")
    if com is None:
        return
    for s in arxml.of_definition(com, "ComSignal"):
        size = arxml.get_int(s, "ComBitSize")
        if size is None:
            yield Finding(ERROR, "MISSING-PARAM", arxml.short_name(s),
                          "ComBitSize is not set")
        elif not 1 <= size <= 64:
            yield Finding(ERROR, "SIZE-RANGE", arxml.short_name(s),
                          f"ComBitSize {size} outside legal range 1..64")


def check_handle_ids_dense(root, index):
    """Com I-PDU handle IDs must be unique and contiguous from 0 - generated
    code uses them as array indices, so a gap or clash is a real runtime bug."""
    com = arxml.module(root, "Com")
    if com is None:
        return
    ids = sorted(arxml.get_int(p, "ComIPduHandleId", -1)
                 for p in arxml.of_definition(com, "ComIPdu"))
    if ids and ids != list(range(len(ids))):
        yield Finding(ERROR, "HANDLE-IDS", "Com",
                      f"ComIPduHandleId values {ids} are not dense 0..{len(ids)-1}")


def check_payload_overflow(root, index):
    """No signal may extend past a classic CAN frame (64 bits)."""
    com = arxml.module(root, "Com")
    if com is None:
        return
    for s in arxml.of_definition(com, "ComSignal"):
        pos = arxml.get_int(s, "ComBitPosition", 0)
        size = arxml.get_int(s, "ComBitSize", 0)
        if pos + size > 64:
            yield Finding(WARN, "PAYLOAD-OVERFLOW", arxml.short_name(s),
                          f"occupies bits {pos}..{pos+size-1}, past bit 63")


def check_naming_convention(root, index):
    """Project rule: Com signal containers are named ComSignal_<Name>."""
    com = arxml.module(root, "Com")
    if com is None:
        return
    for s in arxml.of_definition(com, "ComSignal"):
        name = arxml.short_name(s)
        if not name.startswith("ComSignal_"):
            yield Finding(WARN, "NAMING", name,
                          "does not follow ComSignal_<Name> convention")


def check_orphan_signals(root, index):
    """Every ComSignal should reference an I-PDU (else it is never transmitted)."""
    com = arxml.module(root, "Com")
    if com is None:
        return
    for s in arxml.of_definition(com, "ComSignal"):
        if arxml.get_ref(s, "ComSignalIPduRef") is None:
            yield Finding(WARN, "ORPHAN-SIGNAL", arxml.short_name(s),
                          "has no ComSignalIPduRef - it maps to no PDU")


CHECKS = [
    check_dangling_refs,
    check_duplicate_shortnames,
    check_signal_bit_size,
    check_handle_ids_dense,
    check_payload_overflow,
    check_naming_convention,
    check_orphan_signals,
]


def validate(root):
    index = arxml.build_path_index(root)
    findings = []
    for check in CHECKS:
        findings.extend(check(root, index))
    return findings


def main(path="data/sample_ecu_variant.arxml"):
    tree, root = arxml.load(path)
    findings = validate(root)

    print(f"Validating {path}")
    print(f"Ran {len(CHECKS)} checks")
    print("=" * 70)

    errors = [f for f in findings if f.level == ERROR]
    warnings = [f for f in findings if f.level == WARN]

    if not findings:
        print("  clean - no findings")
    else:
        for f in findings:
            print(f)

    print("=" * 70)
    print(f"{len(errors)} error(s), {len(warnings)} warning(s)")

    if errors:
        print("\nCI gate: FAIL (errors present). This is the exit code a")
        print("pre-merge pipeline checks - a bad config never reaches the build.")
    else:
        print("\nCI gate: PASS (no errors).")

    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
