# ASPICE 01 — What Automotive SPICE Is

## 1. The one-sentence definition
**Automotive SPICE (ASPICE)** is a framework for *assessing and improving the capability of the processes* used to develop automotive embedded systems. It tells you how mature and disciplined a development process is — on a defined scale — and gives OEMs a standard way to judge suppliers.

"SPICE" = **S**oftware **P**rocess **I**mprovement and **C**apability d**E**termination, the nickname for the ISO/IEC 15504 (now ISO/IEC 330xx) family of process-assessment standards. Automotive SPICE is the automotive industry's specialization of it, published and maintained by the **VDA** (the German automotive association) through its Quality Management Center (VDA QMC).

## 2. What it is *not*
Getting these boundaries right prevents most confusion:
- **Not a lifecycle model.** ASPICE doesn't tell you to use Waterfall, V, or Agile. It assesses whatever process you use. (In practice its structure mirrors the V-model, but it doesn't mandate a schedule.)
- **Not a safety standard.** That's ISO 26262. ASPICE assesses process *capability*; it does not by itself establish that a product is safe. A project can be ASPICE Level 3 and still have safety gaps — the two are assessed separately (and usually together).
- **Not a certification you "pass".** There's no pass/fail ASPICE badge for a company. An *assessment* produces a *capability profile* — a rating per process — at a point in time, for a specific project. People loosely say "we're ASPICE Level 2," but strictly that means "these processes were rated Capability Level 2 in this assessment."
- **Not a guarantee of good software.** It measures process discipline, not product quality directly. The theory (well-supported) is that capable processes produce better products more reliably — but ASPICE assesses the process, and you can follow a capable process and still ship a bad design.

## 3. Why it exists — the commercial reality
An OEM building a car integrates software from dozens of Tier-1 suppliers and can't inspect every supplier's code. So it does the next best thing: **assess each supplier's process capability** and only award business to those who meet a target (commonly Capability Level 2 or 3 on the key processes). ASPICE is therefore a *procurement gate* as much as an engineering framework. A supplier's ASPICE profile can decide whether it wins a program worth hundreds of millions.

This is why ASPICE matters to a working engineer even though it's "process": your daily habits (writing traced requirements, recording reviews, managing changes) are the raw evidence an assessor examines. Sloppy habits show up as a low capability rating, which costs the company contracts.

## 4. The two dimensions
ASPICE is built on two independent axes — this structure is the heart of the model:
- **The process dimension** — *what* processes exist (SYS.2, SWE.1, MAN.3, …), grouped into process groups. Defined by the **Process Reference Model (PRM)** and **Process Assessment Model (PAM)**. Covered in `02_process_groups.md`.
- **The capability dimension** — *how well* each process is performed, on a 0–5 scale of **Capability Levels** built from **Process Attributes**. Covered in `04_capability_levels.md`.

An assessment result is a grid: for each process in scope, a capability level. "SWE.1 at CL3, MAN.3 at CL2" is a typical statement. Keeping the two dimensions separate in your head is the single most important thing for understanding ASPICE.

## 5. Versions — know which one
- **ASPICE 3.1** (2017) — the version most deployed projects were built against; you will still meet it everywhere for years.
- **ASPICE 4.0** (December 2023) — the current version. Major update: added a **Hardware Engineering (HWE)** process group and a **Machine Learning Engineering (MLE)** process group, a new **Validation (VAL.1)** process, a revised assessment scope, terminology aligned to other standards, the measurement framework aligned to **ISO/IEC 33020:2015**, and planning/strategy requirements consolidated at Capability Level 2.

These notes use 4.0 as the reference and flag where 3.1 differs, because a real project may be on either. When you join a team, the first question is "which ASPICE version and which capability target?"

## 6. The surrounding standards family
- **ISO/IEC 330xx** (formerly 15504) — the generic process-assessment framework ASPICE specializes. ISO/IEC 33020 defines the measurement scale (the N/P/L/F ratings and capability levels).
- **VDA QMC** — publishes the ASPICE PAM and the assessor guidelines.
- **intacs** — the international body that certifies assessors and training.
- Related domain models: ASPICE **for Cybersecurity** (aligns with ISO/SAE 21434) and discussions of ASPICE **for Agile** (Phase 5).

## Self-check
1. Define Automotive SPICE in one sentence, and say what "SPICE" stands for.
2. Give three things ASPICE is *not*, and the correct framework for each.
3. Why do OEMs assess supplier *processes*, and how does that make ASPICE a commercial gate?
4. Name the two dimensions of ASPICE and what a single assessment result looks like.
5. What are the headline changes in ASPICE 4.0 versus 3.1?
