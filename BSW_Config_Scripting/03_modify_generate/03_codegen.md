# Modify & Generate 03 — Template-Driven Code Generation

Companion script: `07_exercises/code/06_codegen.py`.

## 1. What a BSW generator actually does
The final step of the AUTOSAR methodology turns configuration into compilable C: the module generator reads the ECU configuration and emits `<Module>_Cfg.c` / `.h` — the tables and `#define`s the module's generic code indexes at runtime. `06_codegen.py` is a miniature, transparent version of that step for Com, so you can see the whole read-config → fill-template → emit-source loop end to end.

The output is exactly the shape a real generator produces:
```c
#define COM_NUM_SIGNALS  (3U)
#define COM_SIGNAL_VEHICLESPEED (0U)          /* symbolic handle */

const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] = {
    /* [0] ComSignal_VehicleSpeed (uint16, BIG_ENDIAN) */
    {   0U,  16U, 1U },                        /* bitPos, bitSize, ipduRef */
    ...
};
```
`Com_SendSignal(COM_SIGNAL_VEHICLESPEED, &v)` indexes that array by the generated handle. The configuration *is* the table.

## 2. The generation loop
1. **Read** the config into plain Python records (dicts/dataclasses). `collect()` returns lists of PDU and signal dicts — no XML leaks past this point.
2. **Fill a template** with those records.
3. **Write** the `.c` and `.h`.

Keeping step 1 separate from step 2 is the same discipline as reporting: the data extraction is testable on its own, and the template can change without touching the navigation code.

## 3. String templates vs a template engine
`06_codegen.py` uses stdlib `str.format` so it runs with zero installs:
```python
HEADER_TMPL = """\
#define COM_NUM_SIGNALS  ({n_signals}U)
{signal_defines}
"""
header = HEADER_TMPL.format(n_signals=len(signals), signal_defines=defines)
```
This is fine for small, flat output. Once the output grows loops and conditionals, a real template engine (**Jinja2**) is clearer and less error-prone:
```jinja
#define COM_NUM_SIGNALS ({{ signals|length }}U)

const Com_SignalConfigType Com_SignalConfig[COM_NUM_SIGNALS] = {
{% for s in signals %}
    /* [{{ loop.index0 }}] {{ s.name }} */
    { {{ s.pos }}U, {{ s.size }}U, {{ s.ipdu_ref }}U },
{% endfor %}
};
```
```python
from jinja2 import Template
Template(TMPL).render(signals=signals)
```
The logic is identical; Jinja2 just moves the loop into the template where it reads naturally, and handles escaping and whitespace. On a real project, use Jinja2 (or the vendor's own template system). The stdlib version here exists only so the workspace runs without dependencies — the *pattern* is what transfers.

Note: real BSW generators often use vendor-specific template languages (EB tresos uses a templating system; some toolchains use `.m` or Tcl templates). They differ in syntax, not in concept — all are "config data in, source text out."

## 4. What makes generated C correct
- **Mark it generated.** A prominent `GENERATED - DO NOT EDIT` banner with the source file. Someone *will* try to edit it otherwise, and lose the change on the next run.
- **Symbolic handles, not magic numbers.** Emit `#define COM_SIGNAL_VEHICLESPEED (0U)` so application and BSW code refer to signals by name; the numbering stays an implementation detail of the generator.
- **Deterministic ordering.** Sort signals by a stable key (here, `(ipdu, bit_position)`) so regenerating an unchanged config produces byte-identical output. Non-deterministic output makes every regeneration look like a change in review and defeats "diff the regenerated file" CI checks.
- **Correct C types and suffixes.** `uint16`, `U` suffixes on unsigned literals — the generated code must satisfy the same MISRA rules as hand code (see the `../Embedded_C` workspace).
- **It must compile.** The generated `Com_Cfg.c/.h` in this workspace was verified to compile clean with `gcc -std=c99 -Wall -Wextra` against a stub `Std_Types.h`. Generated code that doesn't build is worse than no generator.

## 5. The full pipeline, assembled
The three generation scripts chain into the workflow from the roadmap:
```
signals.csv --05_generate.py--> config.arxml --07_validate.py--> (gate)
                                     |
                                     +--06_codegen.py--> Com_Cfg.c/.h --> compile
```
Each stage reads the previous stage's output and checks it. That layering — spec, config, validation, code, compilation — with an automated check between each pair, is the whole discipline of configuration scripting in one line.

## Self-check
1. What does a real BSW module generator produce, and what runtime purpose does it serve?
2. What are the three steps of the generation loop, and why separate the first from the second?
3. When is a string template enough, and when should you switch to Jinja2?
4. Give four properties that make generated C correct and reviewable.
5. Why must generated output be deterministically ordered?
6. Sketch the full spec → config → code pipeline and the check between each stage.
