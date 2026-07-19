# Foundations 01 — Where Scripting Fits in BSW Configuration

## 1. The configuration problem
A Classic AUTOSAR ECU is mostly *configuration*, not hand-written code. The BSW modules (Com, PduR, CanIf, Os, NvM, Dcm, EcuM…) ship as generic, highly parameterised C. To make them do anything you set thousands of parameters — which signals exist, how they pack into PDUs, which CAN IDs carry them, which tasks run at what priority, how long a receive timeout is. A real ECU configuration is tens of megabytes of ARXML across many files.

That configuration is authored in a **config tool** (EB tresos Studio, Vector DaVinci Configurator, ETAS ISOLAR), which is essentially a giant structured editor over ARXML. A **generator** then turns the configuration into the `*_Cfg.c/.h` files that get compiled into the ECU.

Most of this authoring is mechanical, and mechanical work is exactly what scripting is for.

## 2. What scripting is actually used for
Recurring tasks that reward automation:

- **Transcription.** The OEM sends a communication matrix (a spreadsheet, a DBC file, a FIBEX/ARXML export). Someone has to turn 300 signals into 300 configured containers. Doing it by hand is slow and drifts out of sync the moment the matrix is revised. **Generate it from the source instead.**
- **Bulk edits.** "Raise every receive timeout by 50%." "Renumber all handle IDs after we deleted three PDUs." "Rename every signal to the new convention." One script; hundreds of consistent edits.
- **Consistency checks.** "Does every signal fit in its frame?" "Are all references resolvable?" "Do the CAN IDs collide?" The tool checks its own rules; your *project's* rules it does not know about.
- **Reporting.** Give reviewers and testers a readable view of the configuration without opening the tool.
- **Comparison.** "What changed between the config we shipped and this one?" — a real question at every release and every merge.
- **Migration.** Moving a configuration to a new AUTOSAR release, a new MCAL vendor, or a new naming scheme.

## 3. Three levels of scripting, and when to use each
There is a ladder, and picking the right rung is half the skill (covered fully in `04_tool_automation/03_choosing_an_approach.md`):

1. **Raw ARXML scripting (Python).** Read/modify/generate the XML directly. *Tool-independent* — works no matter which tool your employer uses, and is the only option in CI where no tool license is available. This workspace focuses here because it is the transferable, foundational skill.
2. **The tool's automation API.** EB tresos exposes Tcl; DaVinci exposes a command line and scripting interface. These operate *through* the tool, so they respect its consistency model and can trigger generation. Best when you need the tool's validation or its generator.
3. **The tool's own code generators / templates.** For producing the final C from configuration you normally use the vendor generator, not a hand-rolled one — it is qualified and complete.

The rule of thumb: **read and analyse** with raw ARXML (fast, portable); **author changes that must round-trip through the tool** with the tool's API; **generate production C** with the vendor generator.

## 4. Why raw ARXML first
ARXML is the one artifact every tool agrees on. If you can parse and manipulate it, you can:
- work in CI with no license,
- write checks the tool doesn't provide,
- move data between tools,
- and understand what the tools are doing under the hood.

Learn this, and the tool-specific APIs become a thin layer on top of a model you already understand. Skip it, and you are stuck inside whichever GUI you were trained on.

## 5. The golden rules (they recur in every file here)
1. **Never edit the live configuration in place.** Read, modify, write to a *new* file, then diff. A script that corrupts the master config on its first buggy run is a bad afternoon.
2. **Validate before you generate; generate before you trust.** Catch errors in the spec, not in the generated output, and never in the lab.
3. **Only change what you matched.** A script that silently invents a parameter or a reference produces a configuration the generator will reject — or worse, accept.
4. **Make every change reviewable.** Emit a log of exactly what changed, and keep configuration in version control so a diff is possible.
5. **Test the scripts themselves.** They are software that edits safety-relevant configuration. `test_all.py` exists for exactly this reason.

## Self-check
1. Why is a Classic ECU described as "mostly configuration, not code"?
2. Give three tasks where scripting beats manual editing, and say why.
3. Name the three levels of scripting and when each is appropriate.
4. Why learn raw ARXML manipulation before the vendor tool APIs?
5. State the golden rule about editing in place, and why it matters.
