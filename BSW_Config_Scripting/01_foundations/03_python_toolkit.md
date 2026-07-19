# Foundations 03 — The Python Toolkit

You do not need heavy libraries to script ARXML. This workspace uses the standard library so the code runs anywhere; this file explains the tools and when to reach for more.

## 1. `xml.etree.ElementTree` (standard library) — the default
Ships with Python. Fast enough for large configs, and always available (crucial in a locked-down CI runner). Everything in `arxml.py` is built on it.

```python
import xml.etree.ElementTree as ET
tree = ET.parse("sample_ecu.arxml")
root = tree.getroot()
```

### The one gotcha: the default namespace
Every AUTOSAR tag lives in the namespace `http://autosar.org/schema/r4.0`. So the tag isn't `SHORT-NAME`, it's `{http://autosar.org/schema/r4.0}SHORT-NAME`. A search for the bare name silently finds **nothing** — the classic first-hour confusion.

Two ways to handle it:
```python
NS = {"ar": "http://autosar.org/schema/r4.0"}
root.findall(".//ar:ECUC-CONTAINER-VALUE", NS)      # prefix + namespace map

# or qualify by hand (what arxml.py's q() helper does)
def q(tag): return "{http://autosar.org/schema/r4.0}" + tag
root.iter(q("ECUC-CONTAINER-VALUE"))
```
And to make *output* readable — `<SHORT-NAME>` rather than `<ns0:SHORT-NAME>` — register the namespace as the default before writing:
```python
ET.register_namespace("", "http://autosar.org/schema/r4.0")
```
Forgetting this is why edited ARXML sometimes comes out full of `ns0:` prefixes.

### Core ElementTree operations
```python
elem.find(q("SHORT-NAME"))          # first matching direct-ish child (None if absent)
elem.findall(q("ECUC-CONTAINER-VALUE"))   # all matching children
elem.iter(q("ECUC-CONTAINER-VALUE"))      # recursive over the whole subtree
elem.get("DEST")                    # an attribute
elem.text                           # element text content
ET.SubElement(parent, q("VALUE")).text = "16"   # create a child
ET.indent(tree, space="  ")         # pretty-print (Python 3.9+)
tree.write("out.arxml", encoding="UTF-8", xml_declaration=True)
```

## 2. `lxml` — when you want XPath and schema validation
Not in the standard library (`pip install lxml`), but worth it on a real project for two things ElementTree can't do well:

- **Full XPath**, including predicates and axes:
  ```python
  from lxml import etree
  tree = etree.parse("config.arxml")
  # every ComSignal's bit size, in one expression:
  tree.xpath("//ar:ECUC-CONTAINER-VALUE[ar:DEFINITION-REF[contains(text(),'ComSignal')]]"
             "//ar:ECUC-NUMERICAL-PARAM-VALUE[ar:DEFINITION-REF[contains(text(),'ComBitSize')]]/ar:VALUE",
             namespaces={"ar": "http://autosar.org/schema/r4.0"})
  ```
- **Schema validation** against the AUTOSAR `.xsd`, so you can prove a file is well-formed *and* schema-valid before handing it to a tool:
  ```python
  schema = etree.XMLSchema(etree.parse("AUTOSAR_4-3-0.xsd"))
  schema.assertValid(tree)     # raises with a precise line/reason if invalid
  ```

This workspace stays on ElementTree so everything runs with zero installs, but `06_cheatsheets/lxml_xpath.md` shows the lxml equivalents side by side. On a production project, lxml + the official XSD is the standard combination.

## 3. Third-party AUTOSAR libraries
Some open libraries model AUTOSAR at a higher level than raw XML — the best known is the Python package `autosar` (creates/reads ARXML through a component/port object model). They can save boilerplate for SWC-level work. Trade-offs: they lag the newest AUTOSAR releases, cover some templates better than others, and hide the XML you often need to see. For BSW *EcuC* scripting, working close to the ARXML (as here) is usually clearer and more robust. Know they exist; reach for one only when it clearly fits.

## 4. Supporting standard-library modules you'll use constantly
- **`csv`** — read/write the spreadsheet specs that drive generation (`05_generate.py`).
- **`argparse`** — proper command-line interfaces for scripts you'll rerun.
- **`pathlib`** / **`glob`** — walk multi-file configurations.
- **`difflib`** — textual diffs where they *are* appropriate (e.g. comparing two generated `.c` files).
- **`dataclasses`** — model a signal or PDU as a typed record.
- **`json`** / **`yaml`** — alternative spec formats (yaml needs `pip install pyyaml`).
- **`unittest`** or plain assertions — test your scripts (`test_all.py` uses no framework at all).

## 5. `jinja2` for code/config generation
For emitting C or ARXML from templates, a real template engine beats string concatenation once the output grows. `03_modify_generate/03_codegen.md` shows the same generator written both ways. `06_codegen.py` uses stdlib `str.format` so it runs with no install; the note explains the Jinja2 version you'd use in production.

## 6. A minimal, sane project setup
```
config_scripts/
├── arxml.py            # your reusable helper library
├── 01_query.py ...     # task scripts, each with a main(argv)
├── test_all.py         # regression tests - run in CI
├── data/               # sample / fixture configs
└── requirements.txt    # lxml, jinja2, pyyaml IF you use them
```
Keep the reusable navigation in one importable module (here, `arxml.py`); keep each task a thin script on top. That is what makes the scripts short and the tests possible.

## Self-check
1. Why does `root.find("SHORT-NAME")` return `None` on an AUTOSAR file, and what are two fixes?
2. What must you call before `tree.write()` to avoid `ns0:` prefixes in the output?
3. Name two things `lxml` gives you that `ElementTree` does not.
4. When would you prefer a high-level AUTOSAR library, and what do you give up?
5. Why keep navigation logic in a separate importable module from the task scripts?
