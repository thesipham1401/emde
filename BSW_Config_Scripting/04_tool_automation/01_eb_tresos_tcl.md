# Tool Automation 01 — EB tresos Studio (Tcl & CLI)

> These tools are commercial and not installed in this workspace, so this file is read-and-understand rather than run. The concepts, not the exact syntax, are what transfer — and the raw-ARXML skills from the earlier phases underpin all of it.

## 1. What EB tresos Studio is
Elektrobit's EB tresos Studio is an Eclipse-based tool for configuring, validating, and generating AUTOSAR Basic Software. It's one of the two dominant Classic-platform config tools (Vector DaVinci is the other). Under the hood it stores configuration as ARXML — the same EcuC model you've been scripting — but adds a consistency model, module plugins, and code generators on top.

## 2. Two automation surfaces
**(a) The command-line interface** — drive the tool headlessly for CI and batch work. A batch file's commands all run inside a single tool instance that's started once, so you can chain load → validate → generate. A representative invocation (from vendor/silicon docs):
```
tresos_cmd.bat -Decuid=my_config -Dtarget=R5F -Dderivate=AM62AX legacy generate
```
This is what you put in a build pipeline: no GUI, exit code tells you pass/fail, generation happens automatically. Wildcards let one command process many input files.

**(b) Tcl scripting** — EB tresos is scriptable in **Tcl**. Tcl scripts run inside the tool with access to its configuration API, so they operate on the *tool's* model (respecting its validation and consistency rules), not on raw XML. This is the right surface when an edit must round-trip through the tool cleanly, or must trigger the tool's own validation and generation.

## 3. The mental model for Tcl in tresos
Even without the exact API in front of you, the shape is predictable and mirrors the raw-ARXML model you already know:
- Open/get the current project and its module configurations.
- Navigate to a container by its definition path (the same `DEFINITION-REF` idea).
- Read or set parameter values through API calls rather than XML edits.
- Trigger validation and generation.

Pseudo-Tcl to convey the flavour (names are illustrative, not exact):
```tcl
# iterate the Com module's I-PDU containers and scale a timeout
set module [cfg_getModule "Com"]
foreach pdu [cfg_getContainers $module "ComIPdu"] {
    set t [cfg_getParam $pdu "ComRxIPduTimeout"]
    if {$t ne ""} {
        cfg_setParam $pdu "ComRxIPduTimeout" [expr {$t * 1.5}]
    }
}
cfg_validate
cfg_generate
```
Notice it's the *same operations* as `04_modify.py` — find module, find containers by definition, read/set parameter, validate, generate — expressed through the tool's API instead of ElementTree. Your raw-ARXML fluency is exactly what makes tool scripting legible.

## 4. Code generators
EB tresos ships several generator languages (a proprietary one, a Jet-based one, Java) for turning configuration into `<Module>_Cfg.c/.h`. This is the same "config in, source out" pattern as `06_codegen.py`, but the vendor generators are qualified and complete — so for producing *production* module code you use them, not a hand-rolled generator. You script *around* them (drive them from CI, post-process, check outputs), not replace them.

## 5. When to use tresos automation vs raw ARXML
- **Use tresos Tcl/CLI** when the change must respect the tool's consistency model, trigger its validation, or produce production code via its generators. Anything that must "look like the tool did it" belongs here.
- **Use raw ARXML (Python)** for read-only analysis, custom checks the tool doesn't offer, cross-tool data movement, and CI steps where launching the full tool is too slow or no license is free.

A common, effective split: Python for fast analysis and project-specific validation in CI; tresos CLI for the authoritative validate-and-generate step in the build.

## Self-check
1. What are EB tresos Studio's two automation surfaces, and what is each best for?
2. Why does a batch file run all its commands in one tool instance?
3. How does a Tcl edit in tresos differ from an ElementTree edit of the ARXML, and why does that difference matter?
4. Why use the vendor generator rather than your own for production module code?
5. Give a task you'd do in Python and one you'd do in tresos CLI, with reasons.
