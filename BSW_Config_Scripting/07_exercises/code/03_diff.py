#!/usr/bin/env python3
"""
03_diff.py - SEMANTIC diff between two ECU configurations.

Why not just use `diff` or git? Because ARXML text diffs are close to useless:
config tools reorder elements, rewrite whitespace, and renumber things on every
save. A three-parameter change can show up as 2,000 changed lines.

The fix: flatten both configurations to {short_name_path: {param: value}} and
compare the MEANING. That is what makes "what actually changed in this release?"
an answerable question.

Run:  python3 03_diff.py [old.arxml] [new.arxml]
Exit: 0 = identical, 1 = differences found  (useful as a CI gate)
"""
import sys
import arxml


def diff_configs(old_root, new_root):
    """Return (added, removed, changed) describing old -> new."""
    old = arxml.flatten(old_root)
    new = arxml.flatten(new_root)

    added = sorted(set(new) - set(old))
    removed = sorted(set(old) - set(new))

    changed = {}
    for path in sorted(set(old) & set(new)):
        o, n = old[path], new[path]
        deltas = {}
        for key in sorted(set(o) | set(n)):
            ov, nv = o.get(key), n.get(key)
            if ov != nv:
                deltas[key] = (ov, nv)
        if deltas:
            changed[path] = deltas

    return added, removed, changed


def main(old_path="data/sample_ecu.arxml",
         new_path="data/sample_ecu_variant.arxml"):
    _, old_root = arxml.load(old_path)
    _, new_root = arxml.load(new_path)

    added, removed, changed = diff_configs(old_root, new_root)

    print(f"OLD  {old_path}")
    print(f"NEW  {new_path}")
    print("=" * 70)

    if added:
        print(f"\nADDED ({len(added)})")
        for p in added:
            print(f"  + {p}")

    if removed:
        print(f"\nREMOVED ({len(removed)})")
        for p in removed:
            print(f"  - {p}")

    if changed:
        print(f"\nCHANGED ({len(changed)})")
        for path, deltas in changed.items():
            print(f"  ~ {path}")
            for key, (ov, nv) in deltas.items():
                ov = "<absent>" if ov is None else ov
                nv = "<absent>" if nv is None else nv
                print(f"      {key}: {ov}  ->  {nv}")

    total = len(added) + len(removed) + len(changed)
    print("\n" + "=" * 70)
    if total == 0:
        print("Configurations are semantically identical.")
    else:
        print(f"{len(added)} added, {len(removed)} removed, {len(changed)} changed.")

    print()
    print("Note: a duplicate SHORT-NAME collapses to ONE entry here, because a")
    print("short-name path is supposed to be unique. Detecting that duplicate is")
    print("07_validate.py's job - diff answers 'what changed', not 'what is legal'.")

    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
