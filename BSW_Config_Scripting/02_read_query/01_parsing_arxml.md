# Read & Query 01 — Parsing and Navigating ARXML

Companion script: `07_exercises/code/01_query.py`. Library: `arxml.py`.

## 1. The four navigation moves
Nearly every read task is a composition of four operations. Learn these and querying becomes mechanical.

**(a) Find a module**
```python
com = arxml.module(root, "Com")            # one ECUC-MODULE-CONFIGURATION-VALUES
for m in arxml.modules(root): ...          # iterate all modules
```

**(b) Find containers by type** — the workhorse
```python
signals = arxml.of_definition(com, "ComSignal")   # every container whose
ipdus   = arxml.of_definition(com, "ComIPdu")     # DEFINITION-REF ends in this
```
You filter on the `DEFINITION-REF` tail (the *type*), never on the `SHORT-NAME` (the *identity*). "All signals" is a type query.

**(c) Read parameters**
```python
size = arxml.get_int(sig, "ComBitSize")            # -> 16
typ  = arxml.get_param(sig, "ComSignalType")       # -> "UINT16"
for name, value, elem in arxml.params(sig): ...    # everything in the container
```

**(d) Read and resolve references**
```python
target = arxml.get_ref(sig, "ComSignalIPduRef")    # a short-name path string
index  = arxml.build_path_index(root)              # build once
pdu    = arxml.resolve(index, target)              # -> the PDU element, or None
```

That's the whole vocabulary. `01_query.py` uses only these to answer six different questions.

## 2. Why build a path index
References are short-name paths. To follow one you must map every path to its element. Doing that per-lookup is O(n) each time; doing it once is O(n) total:
```python
index = arxml.build_path_index(root)     # {'/ActiveEcuC/Com/ComConfig/ComIPdu_EngineData': <elem>, ...}
```
Then resolution is a dict lookup, and *detecting a dangling reference is just `index.get(path) is None`*. Almost every validation and cross-reference task starts by building this index.

## 3. `find` vs `iter` — a correctness issue, not a style one
- `elem.find(q("SHORT-NAME"))` looks only at direct children.
- `elem.iter(q("ECUC-CONTAINER-VALUE"))` recurses the entire subtree.

Containers nest arbitrarily (a `ComConfig` holds `ComIPdu`s and `ComSignal`s in `SUB-CONTAINERS`), so to collect all signals you must recurse. But when reading *this* container's own `SHORT-NAME` you must **not** recurse, or you'll grab a child's name. `arxml.py` uses `iter` for collection and `find` for local fields deliberately — mixing them up is a real bug source.

## 4. Reading values robustly
Config values are text, and real configs are inconsistent about format:
```python
"16"        # plain integer
"0x100"     # hex CAN id
"0.010"     # float seconds
" 8 "       # stray whitespace from some tools
```
`arxml.get_int` handles hex, floats-as-ints, and whitespace, and returns a default instead of throwing when the parameter is absent:
```python
can_id = arxml.get_int(pdu, "CanIfTxPduCanId", default=0)
```
Never assume a parameter is present. A missing parameter is often legal (it's using its default, or is bound in another config variant), so a query must degrade gracefully, not crash.

## 5. Cross-module queries
The interesting questions span modules: a Com signal maps to a Com I-PDU, which corresponds to a CanIf PDU, which carries a CAN ID. Scripting is what makes these joins cheap. `01_query.py` section 4 walks CanIf independently; a fuller join would follow the reference chain `ComSignal → ComIPdu → (PduR routing) → CanIfTxPduCfg → CAN ID`. The technique is always the same: collect containers, index by a key, join on references.

## 6. A complete worked query
"List every signal in each PDU with its bit range" — the Phase 2 checkpoint:
```python
import arxml
tree, root = arxml.load("data/sample_ecu.arxml")
com   = arxml.module(root, "Com")
index = arxml.build_path_index(root)

for pdu in arxml.of_definition(com, "ComIPdu"):
    pdu_path = arxml.short_name_path(root, pdu)
    print(arxml.short_name(pdu))
    members = [s for s in arxml.of_definition(com, "ComSignal")
               if arxml.get_ref(s, "ComSignalIPduRef") == pdu_path]
    for s in sorted(members, key=lambda x: arxml.get_int(x, "ComBitPosition", 0)):
        pos  = arxml.get_int(s, "ComBitPosition", 0)
        size = arxml.get_int(s, "ComBitSize", 0)
        print(f"  {arxml.short_name(s):<26} bits {pos}..{pos+size-1}")
```
Run `01_query.py` to see this in action across the sample config.

## Self-check
1. What are the four fundamental navigation moves, and which one is "find all signals"?
2. Why filter on `DEFINITION-REF` rather than `SHORT-NAME`?
3. When must you use `iter` and when `find`, and what breaks if you swap them?
4. Why build a path index once instead of resolving references on demand?
5. Why must a query tolerate a missing parameter rather than assume it's present?
