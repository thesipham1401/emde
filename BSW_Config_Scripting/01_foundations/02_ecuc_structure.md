# Foundations 02 — The Structure of an ECU Configuration (EcuC)

To script a configuration you must know its skeleton. Everything below is visible in `07_exercises/code/data/sample_ecu.arxml` — keep it open while reading.

## 1. The containment hierarchy
An ECU configuration is a tree with a very regular shape:

```
AUTOSAR
└─ AR-PACKAGES
   └─ AR-PACKAGE (SHORT-NAME = ActiveEcuC)          the config's namespace root
      └─ ELEMENTS
         └─ ECUC-MODULE-CONFIGURATION-VALUES         one PER BSW MODULE (Com, CanIf, Os…)
            ├─ SHORT-NAME            = Com
            ├─ DEFINITION-REF        -> /AUTOSAR/EcucDefs/Com   (which module def)
            ├─ IMPLEMENTATION-CONFIG-VARIANT = VARIANT-PRE-COMPILE
            └─ CONTAINERS
               └─ ECUC-CONTAINER-VALUE               a configuration container
                  ├─ SHORT-NAME      = ComConfig
                  ├─ DEFINITION-REF  -> .../Com/ComConfig
                  ├─ PARAMETER-VALUES                 the actual settings
                  │  ├─ ECUC-NUMERICAL-PARAM-VALUE   (integers, floats, booleans)
                  │  └─ ECUC-TEXTUAL-PARAM-VALUE     (enums, strings)
                  ├─ REFERENCE-VALUES                 links to other containers
                  │  └─ ECUC-REFERENCE-VALUE
                  └─ SUB-CONTAINERS                   containers nest arbitrarily deep
                     └─ ECUC-CONTAINER-VALUE (ComIPdu, ComSignal, …)
```

Read that top to bottom and you have the whole game: **module → container(s) → parameters + references → sub-containers**. Every script in this workspace is some walk over this tree.

## 2. The four kinds of element you touch
- **`ECUC-MODULE-CONFIGURATION-VALUES`** — the configuration of one BSW module. Its `SHORT-NAME` is the module (`Com`), its `DEFINITION-REF` says which module definition it instantiates.
- **`ECUC-CONTAINER-VALUE`** — a configurable "thing": a signal, a PDU, a task. It has a `SHORT-NAME` (its identity), a `DEFINITION-REF` (its *type* — this is what you filter on), and holds parameters, references, and further sub-containers.
- **Parameter values** — the leaves that carry data:
  - `ECUC-NUMERICAL-PARAM-VALUE` for integers, floats, booleans.
  - `ECUC-TEXTUAL-PARAM-VALUE` for enumerations and strings.
  - Each has a `DEFINITION-REF` (which parameter) and a `VALUE`.
- **`ECUC-REFERENCE-VALUE`** — a typed link from one container to another, via a `VALUE-REF` short-name path.

## 3. DEFINITION-REF: the type, not the identity
This trips up beginners. A container has two important paths:
- **`SHORT-NAME`** → its *identity*: `ComSignal_VehicleSpeed`. Unique within its parent.
- **`DEFINITION-REF`** → its *type*: `/AUTOSAR/EcucDefs/Com/ComConfig/ComSignal`. Shared by every signal.

So "give me all signals" means "give me every container whose `DEFINITION-REF` ends in `ComSignal`" — regardless of individual names. That single operation (`of_definition` in the helper library) is the backbone of querying. The definitions themselves live in the module's parameter-definition ARXML (the `EcucDefs`), which the config tool ships; your config only *references* them.

## 4. References are short-name paths, not pointers
An `ECUC-REFERENCE-VALUE` points at another element by its full short-name path:
```xml
<ECUC-REFERENCE-VALUE>
  <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">.../ComSignal/ComSignalIPduRef</DEFINITION-REF>
  <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/ActiveEcuC/Com/ComConfig/ComIPdu_EngineData</VALUE-REF>
</ECUC-REFERENCE-VALUE>
```
`/ActiveEcuC/Com/ComConfig/ComIPdu_EngineData` is the identity path of the target container, built by joining `SHORT-NAME`s down the tree. Consequences you will script around constantly:
- **Resolving** a reference means looking that path up (build an index once — see the library's `build_path_index`).
- A **dangling reference** is a path that resolves to nothing — the single most common config defect, and the first thing a validator checks.
- **Renaming** a container silently breaks every reference that pointed at it, unless you update them too. This is why blind find-and-replace on ARXML is dangerous.

## 5. Config variants (why a parameter might be missing)
`IMPLEMENTATION-CONFIG-VARIANT` says *when* parameters are bound:
- **VARIANT-PRE-COMPILE** — bound at compile time; the values become `#define`s / `const` tables. Smallest and fastest; the common case.
- **VARIANT-LINK-TIME** — bound when the ECU image is linked.
- **VARIANT-POST-BUILD** — bound after build, so one binary can be reconfigured (e.g. per vehicle line) without recompiling.

Practical effect for scripting: a parameter that is *absent* may be absent on purpose (using its default, or bound in a different variant). This is why the helper's `set_param` refuses to create missing parameters — silently inventing one can change binding semantics.

## 6. Files split, short-names bind
Real configurations spread these elements across many ARXML files; the tool merges "splitable" elements at load. The `SHORT-NAME` path is the stable identity that lets a reference in one file resolve to a container defined in another. When you script across a multi-file config you load them all into one model first, then navigate as if it were one tree.

## Self-check
1. Trace the containment path from the document root down to the value `16` of a signal's `ComBitSize`.
2. What is the difference between a container's `SHORT-NAME` and its `DEFINITION-REF`, and which do you filter on to find "all signals"?
3. How is a reference target expressed, and what makes a reference "dangling"?
4. Why can renaming a container break the configuration even though the XML stays well-formed?
5. Why might a parameter legitimately be absent from a container?
