# Tool Automation 03 — Choosing the Right Approach

The most valuable judgement in configuration scripting isn't writing the script — it's picking *which kind* of script to write. Pick wrong and you fight the tool, or you produce output the tool won't accept.

## 1. The decision, in one table
| You want to… | Use | Why |
|--------------|-----|-----|
| Read/analyse a config, generate a report | **Python + raw ARXML** | Fast, portable, no license, no tool launch |
| Compare two configs semantically | **Python + raw ARXML** | Order/format-independent; runs in CI |
| Run project-specific validation rules | **Python + raw ARXML** | The tool doesn't know your rules |
| Generate a config from a spec/matrix | **Python + raw ARXML** (or the tool's importer) | Spec is the source of truth |
| Edit config that must round-trip through the tool | **Tool automation** (Tcl / Groovy) | Respects the tool's consistency model |
| Trigger the tool's own validation | **Tool automation / CLI** | Only the tool has its full rule set |
| Produce **production** `<Module>_Cfg.c/.h` | **Vendor generator** (via CLI) | Qualified, complete, supported |
| Build/generate in CI headlessly | **Tool CLI** (+ Python around it) | No GUI; scriptable exit codes |

## 2. Three questions that decide it
1. **Does the change have to be accepted by the tool as if a human made it?**
   Yes → tool automation (Tcl/Groovy), so the tool's consistency model stays intact.
   No (analysis, reporting, checking) → raw ARXML.
2. **Do I need the tool's own validation or its qualified generator?**
   Yes → tool CLI.
   No → raw ARXML is faster and portable.
3. **Will this run in CI, possibly without a license or GUI?**
   Yes → raw ARXML for the checks; tool CLI only for the authoritative build step, if a license is available on the runner.

## 3. The hybrid pattern most teams land on
```
   Python (raw ARXML)                         Vendor tool (CLI + Tcl/Groovy)
   ─────────────────────                      ───────────────────────────────
   * lint / custom validation   ──┐      ┌──  * authoritative validation
   * semantic diff in PRs         │      │    * production code generation
   * reports for review           ├─ CI ─┤    * consistency-preserving edits
   * generate config from spec  ──┘      └──  * import/round-trip
```
Python does the fast, portable, project-specific work on every commit; the vendor tool does the authoritative validate-and-generate step in the build. They meet in the CI pipeline (next phase).

## 4. Anti-patterns to avoid
- **Hand-editing generated code.** It's overwritten on the next generation. Fix the config or the generator.
- **Blind find-and-replace on ARXML.** Renaming a container by text edit silently breaks every reference to it. Use a reference-aware edit.
- **Reinventing the vendor generator.** Your hand-rolled `_Cfg.c` won't be qualified or complete. Generate production code with the tool; script *around* it.
- **Editing the master config in place from a script.** Always write to a new file and diff. (Golden rule from Foundations 01.)
- **Putting business rules only in the GUI.** Rules a human enforces by habit aren't enforced. Encode them as Python checks in CI.
- **Deep-learning one tool's syntax before you know which tool you'll use.** Learn the shared model; pick up Tcl or Groovy when the job demands it.

## 5. A worked decision
*"The OEM sent a revised communication matrix (a spreadsheet). Update the ECU."*
- Generating the Com config from the spreadsheet → **Python** (spec is the source of truth; `05_generate.py`).
- Checking the result against project rules (naming, ID ranges, payload budgets) → **Python** (`07_validate.py`).
- Importing/merging it into the master project and producing MICROSAR/AutoCore code → **vendor tool CLI** (authoritative, qualified).
- Gating the merge on all of the above → **CI** running the Python checks on every push and the tool build on the branch.

Three different tools, each for the part it's best at. Recognising that split *is* the skill.

## Self-check
1. Which tasks belong to raw-ARXML Python, and which to the vendor tool?
2. What three questions decide the approach for a given task?
3. Describe the hybrid Python + vendor-tool pattern and where the two meet.
4. List four anti-patterns and the correct alternative for each.
5. Walk the "revised matrix" scenario and justify the tool chosen at each step.
