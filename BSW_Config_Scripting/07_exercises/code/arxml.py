"""
arxml.py - a small, dependency-free helper library for AUTOSAR ECU configuration.

Standard library only (xml.etree.ElementTree), so it runs anywhere Python runs.
Everything the other scripts do is built on these few primitives:

    load()                 parse a file, keep the namespace out of your way
    modules()              iterate ECUC-MODULE-CONFIGURATION-VALUES
    containers()           walk ECUC-CONTAINER-VALUE trees (recursively)
    of_definition()        filter containers by their DEFINITION-REF tail
    get_param()/set_param  read and write parameter values by definition name
    get_ref()              read a reference value
    short_name_path()      the '/Pkg/Module/Container' identity of an element
    resolve()              follow a reference to the element it points at
    save()                 write back, preserving the default namespace

Why a library at all? Because every real config script repeats the same four
moves - find module, find containers, read/write params, resolve refs - and
writing them once keeps the scripts readable.
"""

import xml.etree.ElementTree as ET

# The AUTOSAR default namespace. Every tag in the document lives in it, which
# is why raw ElementTree searches for 'SHORT-NAME' silently find nothing.
NS_URI = "http://autosar.org/schema/r4.0"
NS = {"ar": NS_URI}

# Register as the DEFAULT namespace so writing back produces <SHORT-NAME>
# rather than <ns0:SHORT-NAME>. Without this, output diffs are unreadable.
ET.register_namespace("", NS_URI)


def q(tag):
    """Qualify a tag name with the AUTOSAR namespace: 'VALUE' -> '{uri}VALUE'."""
    return f"{{{NS_URI}}}{tag}"


# --------------------------------------------------------------------------
# loading / saving
# --------------------------------------------------------------------------

def load(path):
    """Parse an ARXML file and return (tree, root)."""
    tree = ET.parse(path)
    return tree, tree.getroot()


def save(tree, path, indent=True):
    """Write an ARXML file back out, re-indented so the result is reviewable."""
    if indent:
        # ET.indent needs Python 3.9+; degrade gracefully on older versions.
        try:
            ET.indent(tree, space="  ")
        except AttributeError:
            pass
    tree.write(path, encoding="UTF-8", xml_declaration=True)


# --------------------------------------------------------------------------
# basic accessors
# --------------------------------------------------------------------------

def short_name(elem):
    """The SHORT-NAME text of an element, or None."""
    n = elem.find(q("SHORT-NAME"))
    return n.text if n is not None else None


def definition_ref(elem):
    """Full DEFINITION-REF path, e.g. '/AUTOSAR/EcucDefs/Com/ComConfig/ComSignal'."""
    d = elem.find(q("DEFINITION-REF"))
    return d.text if d is not None else None


def definition_name(elem):
    """Just the tail of the DEFINITION-REF, e.g. 'ComSignal'. This is what you
    normally filter on - the full path is verbose and vendor-dependent."""
    d = definition_ref(elem)
    return d.rsplit("/", 1)[-1] if d else None


# --------------------------------------------------------------------------
# navigation
# --------------------------------------------------------------------------

def modules(root, name=None):
    """Yield ECUC-MODULE-CONFIGURATION-VALUES elements, optionally by SHORT-NAME."""
    for m in root.iter(q("ECUC-MODULE-CONFIGURATION-VALUES")):
        if name is None or short_name(m) == name:
            yield m


def module(root, name):
    """Return one module by SHORT-NAME, or None."""
    return next(modules(root, name), None)


def containers(elem, recursive=True):
    """Yield ECUC-CONTAINER-VALUE elements beneath elem.

    recursive=True walks the whole subtree (containers nest arbitrarily deep);
    recursive=False yields only the immediate CONTAINERS/SUB-CONTAINERS children.
    """
    if recursive:
        for c in elem.iter(q("ECUC-CONTAINER-VALUE")):
            if c is not elem:
                yield c
    else:
        for holder in (elem.find(q("CONTAINERS")), elem.find(q("SUB-CONTAINERS"))):
            if holder is not None:
                for c in holder.findall(q("ECUC-CONTAINER-VALUE")):
                    yield c


def of_definition(elem, def_name):
    """Yield containers below elem whose DEFINITION-REF ends with def_name.

    This is THE workhorse: 'give me every ComSignal', 'every OsTask'.
    """
    for c in containers(elem):
        if definition_name(c) == def_name:
            yield c


# --------------------------------------------------------------------------
# parameters
# --------------------------------------------------------------------------

_PARAM_TAGS = ("ECUC-NUMERICAL-PARAM-VALUE",
               "ECUC-TEXTUAL-PARAM-VALUE",
               "ECUC-ADD-INFO-PARAM-VALUE")


def params(container):
    """Yield (param_name, value_text, element) for every parameter in a container."""
    pv = container.find(q("PARAMETER-VALUES"))
    if pv is None:
        return
    for tag in _PARAM_TAGS:
        for p in pv.findall(q(tag)):
            d = p.find(q("DEFINITION-REF"))
            v = p.find(q("VALUE"))
            if d is not None:
                name = d.text.rsplit("/", 1)[-1]
                yield name, (v.text if v is not None else None), p


def get_param(container, name, default=None):
    """Value of one parameter by its definition name, e.g. get_param(c,'ComBitSize')."""
    for n, v, _ in params(container):
        if n == name:
            return v
    return default


def get_int(container, name, default=None):
    """get_param + int conversion, tolerant of '0x10' and trailing whitespace."""
    v = get_param(container, name)
    if v is None:
        return default
    v = v.strip()
    try:
        return int(v, 0) if v.lower().startswith("0x") else int(float(v))
    except ValueError:
        return default


def set_param(container, name, value):
    """Set an existing parameter's value. Returns True if it was found.

    Deliberately does NOT create missing parameters: in a real config a
    parameter that is absent may be absent by design (using its default), and
    silently inventing one is how scripts corrupt a configuration.
    Use add_param() when you genuinely mean to add.
    """
    for n, _, elem in params(container):
        if n == name:
            elem.find(q("VALUE")).text = str(value)
            return True
    return False


def add_param(container, def_path, value, numerical=True):
    """Append a new parameter value to a container.

    def_path is the full DEFINITION-REF path; numerical selects
    ECUC-NUMERICAL-PARAM-VALUE vs ECUC-TEXTUAL-PARAM-VALUE.
    """
    pv = container.find(q("PARAMETER-VALUES"))
    if pv is None:
        pv = ET.SubElement(container, q("PARAMETER-VALUES"))
    tag = "ECUC-NUMERICAL-PARAM-VALUE" if numerical else "ECUC-TEXTUAL-PARAM-VALUE"
    p = ET.SubElement(pv, q(tag))
    d = ET.SubElement(p, q("DEFINITION-REF"))
    d.set("DEST", "ECUC-INTEGER-PARAM-DEF" if numerical else "ECUC-ENUMERATION-PARAM-DEF")
    d.text = def_path
    ET.SubElement(p, q("VALUE")).text = str(value)
    return p


# --------------------------------------------------------------------------
# references
# --------------------------------------------------------------------------

def refs(container):
    """Yield (ref_name, target_path, element) for each ECUC-REFERENCE-VALUE."""
    rv = container.find(q("REFERENCE-VALUES"))
    if rv is None:
        return
    for r in rv.findall(q("ECUC-REFERENCE-VALUE")):
        d = r.find(q("DEFINITION-REF"))
        v = r.find(q("VALUE-REF"))
        if d is not None and v is not None:
            yield d.text.rsplit("/", 1)[-1], v.text, r


def get_ref(container, name, default=None):
    """Target path of one reference by its definition name."""
    for n, target, _ in refs(container):
        if n == name:
            return target
    return default


def set_ref(container, name, target_path):
    """Repoint an existing reference. Returns True if found."""
    for n, _, elem in refs(container):
        if n == name:
            elem.find(q("VALUE-REF")).text = target_path
            return True
    return False


# --------------------------------------------------------------------------
# short-name paths: the identity of an element
# --------------------------------------------------------------------------

def build_path_index(root):
    """Map every '/Pkg/Sub/Element' short-name path to its element.

    ARXML references are short-name paths, so resolving a reference means
    looking it up in an index like this one. Built once, used many times.
    """
    index = {}

    def walk(elem, prefix):
        name = short_name(elem)
        path = f"{prefix}/{name}" if name else prefix
        if name:
            index[path] = elem
        for child in elem:
            # Only these carry a namespace-forming SHORT-NAME in this subset.
            if child.tag in (q("AR-PACKAGE"), q("ECUC-MODULE-CONFIGURATION-VALUES"),
                             q("ECUC-CONTAINER-VALUE")) or child.tag.endswith("}ELEMENTS") \
               or child.tag.endswith("}AR-PACKAGES") or child.tag.endswith("}CONTAINERS") \
               or child.tag.endswith("}SUB-CONTAINERS"):
                walk(child, path if name else prefix)
        return index

    for pkgs in root.findall(q("AR-PACKAGES")):
        for pkg in pkgs.findall(q("AR-PACKAGE")):
            walk(pkg, "")
    return index


def short_name_path(root, target):
    """The '/Pkg/Module/Container' path of a given element (reverse lookup)."""
    for path, elem in build_path_index(root).items():
        if elem is target:
            return path
    return None


def resolve(index, path):
    """Look up a reference target. Returns None when the reference dangles."""
    return index.get(path)


# --------------------------------------------------------------------------
# convenience: flatten a whole config into comparable records
# --------------------------------------------------------------------------

def flatten(root):
    """Return {short_name_path: {param: value}} for every container.

    This turns a deeply nested XML tree into a flat dict, which is what makes
    a *semantic* diff possible (see 03_diff.py). Comparing ARXML as text is
    almost useless - element order and formatting change constantly.
    """
    out = {}
    for path, elem in build_path_index(root).items():
        if elem.tag != q("ECUC-CONTAINER-VALUE"):
            continue
        rec = {name: val for name, val, _ in params(elem)}
        for name, target, _ in refs(elem):
            rec[f"{name}->"] = target
        out[path] = rec
    return out
