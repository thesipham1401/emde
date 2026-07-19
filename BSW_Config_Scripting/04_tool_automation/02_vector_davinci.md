# Tool Automation 02 — Vector DaVinci Configurator (Automation Interface & CLI)

> Commercial tool, not installed here — read-and-understand. As with tresos, the concepts transfer; the raw-ARXML skills underneath do the heavy lifting.

## 1. What DaVinci Configurator is
Vector's DaVinci Configurator (Classic; the current generation is version 6.x, sometimes branded "Pro") is the other dominant Classic-platform BSW configuration and generation tool, paired with Vector's MICROSAR BSW stack. Like tresos it stores configuration as ARXML and layers a consistency model, validation, and generators on top.

## 2. The Automation Interface — Groovy, not Tcl
Where EB tresos scripts in Tcl, DaVinci's **Automation Interface** scripts in **Groovy** (a JVM language). This is a common exam/interview trip-up: the two market leaders chose different scripting languages, so "AUTOSAR config scripting" has no single tool syntax — another reason the tool-independent ARXML layer is the durable skill.

The Automation Interface model:
- A script contains one or more **script tasks**, each an implementation of `IScriptTask`.
- Tasks accept user-defined **arguments from the CLI**, so the same script parameterises across projects.
- Tasks run "out of the box" — the tool can execute scripts without extra setup.
- A **CLI client** drives everything from the command line, which is what makes it CI-friendly.

Vector also publishes example scripts (their `davinci-groovy-scripts` repository) as a starting point.

Illustrative Groovy shape (names indicative):
```groovy
class ScaleTimeouts implements IScriptTask {
    void run(IScriptContext ctx) {
        def com = ctx.model.find("Com")
        com.containers("ComIPdu").each { pdu ->
            def t = pdu.param("ComRxIPduTimeout")
            if (t != null) pdu.setParam("ComRxIPduTimeout", t * 1.5)
        }
        ctx.validate()
        ctx.generate()
    }
}
```
Again: the *operations* are identical to `04_modify.py` — find module, iterate containers by definition, read/set parameter, validate, generate — only the host language and API surface differ.

## 3. Workflow scripting and CI
DaVinci supports:
- **Workflow scripting** for automatic data correction and controlled, repeatable configuration steps.
- **CLI-driven automation** for continuous integration — building ECU software and synchronising configuration across projects from the command line.
- **Batch validation and generation**, so a pipeline can load a project, run checks, generate MICROSAR code, and report an exit status without a human in the GUI.

## 4. Choosing between the two tools
You rarely choose — your employer or OEM has standardised on one. What matters:
- **Concepts are identical** across both (and across ISOLAR and others): modules, containers, parameters, references, validation, generation. Learn the model once.
- **Syntax differs**: tresos → Tcl, DaVinci → Groovy. Don't memorise either deeply until you know which you'll use; do understand the shared model deeply.
- **The raw-ARXML skill is the constant.** Both tools read and write the same EcuC ARXML, so your Python tooling for analysis, custom validation, and CI works regardless of which authoring tool the project uses.

## 5. The pragmatic division of labour (both tools)
```
        author + validate + generate PRODUCTION code   ->  vendor tool (Tcl / Groovy / CLI)
        analyse, custom-check, report, diff, move data  ->  Python + raw ARXML (this workspace)
```
The vendor tool owns the authoritative model and the qualified generators. Your Python scripts own the fast, portable, project-specific automation that surrounds them — and run in CI where spinning up the full tool is slow or unlicensed.

## Self-check
1. What language does DaVinci's Automation Interface use, and how does that contrast with EB tresos?
2. What is an `IScriptTask`, and how are scripts parameterised across projects?
3. Which parts of the configuration model are the *same* across DaVinci, tresos, and ISOLAR?
4. Why is the raw-ARXML skill valuable no matter which tool a project uses?
5. Sketch the division of labour between the vendor tool and your own Python scripts.
