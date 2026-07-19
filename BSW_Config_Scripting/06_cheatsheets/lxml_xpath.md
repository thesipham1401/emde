# Cheat Sheet — lxml & XPath

`lxml` isn't required for this workspace (everything runs on stdlib ElementTree), but on a real project it's the standard choice for two things: **XPath queries** and **schema validation**. Install: `pip install lxml`.

## Setup
```python
from lxml import etree
NS = {"ar": "http://autosar.org/schema/r4.0"}
tree = etree.parse("config.arxml")
root = tree.getroot()
```

## XPath basics (the big win over ElementTree)
```python
# all container elements, anywhere in the tree
tree.xpath("//ar:ECUC-CONTAINER-VALUE", namespaces=NS)

# every SHORT-NAME's text
tree.xpath("//ar:SHORT-NAME/text()", namespaces=NS)

# containers of a given type (DEFINITION-REF ends in ComSignal)
tree.xpath("//ar:ECUC-CONTAINER-VALUE"
           "[ar:DEFINITION-REF[contains(text(),'ComSignal')]]", namespaces=NS)

# a specific parameter's value inside each signal
tree.xpath("//ar:ECUC-CONTAINER-VALUE"
           "[ar:DEFINITION-REF[contains(text(),'ComSignal')]]"
           "//ar:ECUC-NUMERICAL-PARAM-VALUE"
           "[ar:DEFINITION-REF[contains(text(),'ComBitSize')]]"
           "/ar:VALUE/text()", namespaces=NS)
```
One XPath expression replaces a nested Python loop. The trade-off: long XPath is hard to read and debug, so many teams keep the helper-function style (like `arxml.py`) even with lxml, and use XPath for one-off queries.

## XPath building blocks
```
//X            X anywhere in the document
/X             X as a direct child of the context
X[pred]        X filtered by predicate
[contains(text(),'s')]     text contains substring
[@DEST='...']              attribute equals
[1]  [last()]              positional
count(//X)                 number of matches
X/parent::Y                the Y parent of X (axes)
```

## Schema validation (the other big win)
```python
schema = etree.XMLSchema(etree.parse("AUTOSAR_00048.xsd"))   # the release's XSD
ok = schema.validate(tree)
if not ok:
    for err in schema.error_log:
        print(f"{err.line}: {err.message}")
```
This proves a file is not just well-formed but *schema-valid* for a given AUTOSAR release — a stronger, earlier check than any custom rule, and a natural first stage in CI. ElementTree cannot do this at all.

## Writing back (preserve formatting)
```python
tree.write("out.arxml", encoding="UTF-8", xml_declaration=True, pretty_print=True)
```
`pretty_print=True` is lxml's built-in indenter (no separate `ET.indent` step).

## Namespace note
lxml also stumbles on the default namespace — you still pass the `namespaces=` map to every `xpath()` call. There is no way around declaring the `ar:` prefix; XPath 1.0 has no concept of a default namespace.

## ElementTree vs lxml — when to switch
| Need | ElementTree | lxml |
|------|-------------|------|
| Zero install / CI with no deps | yes | no (needs install) |
| Basic navigation | yes | yes |
| Full XPath | limited | yes |
| XSD schema validation | no | yes |
| pretty_print built in | 3.9+ `indent()` | yes |
| Speed on huge files | good | faster |

Rule of thumb: prototype and ship portable checks on ElementTree; reach for lxml when you need XPath or schema validation on a real project.
