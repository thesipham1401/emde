# Cheat Sheet — Python + ARXML

## Namespace (the #1 gotcha)
```python
import xml.etree.ElementTree as ET
NS_URI = "http://autosar.org/schema/r4.0"
NS = {"ar": NS_URI}
def q(t): return "{" + NS_URI + "}" + t          # 'VALUE' -> '{uri}VALUE'
ET.register_namespace("", NS_URI)                # avoid ns0: in OUTPUT
```
`root.find("SHORT-NAME")` -> None (wrong). `root.find(q("SHORT-NAME"))` -> works.

## Load / save
```python
tree = ET.parse("cfg.arxml"); root = tree.getroot()
ET.indent(tree, space="  ")                      # pretty-print (3.9+)
tree.write("out.arxml", encoding="UTF-8", xml_declaration=True)
```

## ElementTree core
```python
elem.find(q("SHORT-NAME"))               # first child (None if absent) - NOT recursive
elem.findall(q("ECUC-CONTAINER-VALUE"))  # direct children
elem.iter(q("ECUC-CONTAINER-VALUE"))     # recursive over subtree
elem.get("DEST")                         # attribute
elem.text                                # text content
ET.SubElement(parent, q("VALUE")).text = "16"    # create child
```
find = local field · iter = collect all. Swapping them is a real bug.

## The helper library (arxml.py)
```python
import arxml
tree, root = arxml.load("cfg.arxml")

arxml.modules(root)                      # all ECUC-MODULE-CONFIGURATION-VALUES
arxml.module(root, "Com")                # one by SHORT-NAME
arxml.of_definition(com, "ComSignal")    # containers whose DEFINITION-REF ends here
arxml.containers(elem)                   # all ECUC-CONTAINER-VALUE (recursive)

arxml.short_name(elem)                   # identity, e.g. ComSignal_VehicleSpeed
arxml.definition_name(elem)              # type tail, e.g. ComSignal

arxml.get_param(c, "ComSignalType")      # value as text ("UINT16")
arxml.get_int(c, "ComBitSize", 0)        # value as int, hex-aware, default-safe
arxml.set_param(c, "ComBitSize", 24)     # update existing; False if absent (won't invent)
arxml.add_param(c, def_path, val, numerical=True)  # append a new param

arxml.get_ref(c, "ComSignalIPduRef")     # reference target path
arxml.set_ref(c, "ComSignalIPduRef", path)
arxml.refs(c)                            # (name, target, elem) per reference

idx = arxml.build_path_index(root)       # {short_name_path: element}
arxml.resolve(idx, path)                 # follow a ref; None = dangling
arxml.short_name_path(root, elem)        # reverse: element -> its /Pkg/.../Name path
arxml.flatten(root)                      # {path: {param: value}} for diffing
```

## Identity vs type
```python
SHORT-NAME      -> identity  -> ComSignal_VehicleSpeed   (unique)   -> what a ref points to
DEFINITION-REF  -> type      -> .../ComSignal            (shared)   -> what you filter on
```

## Find all X of type Y (the workhorse)
```python
for s in arxml.of_definition(arxml.module(root,"Com"), "ComSignal"):
    print(arxml.short_name(s), arxml.get_int(s,"ComBitSize"))
```

## Resolve a reference
```python
idx = arxml.build_path_index(root)
pdu = arxml.resolve(idx, arxml.get_ref(sig, "ComSignalIPduRef"))
if pdu is None:  # dangling reference - the most common defect
    ...
```

## Semantic diff (order/format independent)
```python
old, new = arxml.flatten(r1), arxml.flatten(r2)
added   = set(new) - set(old)
removed = set(old) - set(new)
changed = {p:{k:(old[p].get(k),new[p].get(k))
              for k in set(old[p])|set(new[p]) if old[p].get(k)!=new[p].get(k)}
           for p in set(old)&set(new)} 
```

## Create an element sub-tree
```python
c = ET.SubElement(holder, q("ECUC-CONTAINER-VALUE"))
ET.SubElement(c, q("SHORT-NAME")).text = "ComSignal_New"
d = ET.SubElement(c, q("DEFINITION-REF")); d.set("DEST","ECUC-PARAM-CONF-CONTAINER-DEF")
d.text = ".../ComSignal"
# always set DEST on DEFINITION-REF and VALUE-REF, or validation fails
```

## Read a spec / write a report
```python
import csv
rows = list(csv.DictReader(open("signals.csv", newline="")))
w = csv.DictWriter(open("out.csv","w",newline=""), fieldnames=rows[0].keys())
w.writeheader(); w.writerows(rows)
```

## Exit codes (for CI)
```python
import sys
def main(): ...; return 1 if errors else 0
if __name__ == "__main__": sys.exit(main())
```

## Golden rules
1. Never edit in place — read, modify, write NEW file, diff.
2. Only change what you matched (set_param won't invent params).
3. Validate references you create (no dangling refs).
4. Log every change.
5. Test the scripts (test_all.py).
