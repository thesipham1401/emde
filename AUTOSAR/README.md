# AUTOSAR Learning Workspace

A self-paced workspace to learn and practice AUTOSAR, covering the **Classic Platform**, **Adaptive Platform**, and **Methodology & Tools**. Built for someone with some prior exposure who wants to solidify fundamentals and go broad.

> Latest standard as of this workspace: **R25-11 (Nov 2025)**. Most production ECUs still run Classic 4.x. Official free specs: https://www.autosar.org/standards

> **See the big picture first:** open `../Concept_Maps/concept_maps.html` in a browser. It maps all 41 AUTOSAR concepts and how they connect, and links each one back to the notes here.

## How to use this
1. Open `00_roadmap/ROADMAP.md` — it sequences everything into 6 phases with checkpoints.
2. Read the notes for each phase, then do the matching exercise set.
3. Track yourself in `progress/progress.md`.
4. Teach each hard concept back in your own words — that's the fastest way to retain it.

## Folder map
```
AUTOSAR/
├── README.md                     ← you are here
├── 00_roadmap/
│   └── ROADMAP.md                6-phase learning plan with checkpoints
├── 01_classic_platform/
│   ├── 01_intro_and_layers.md    why AUTOSAR + the 5-layer stack
│   ├── 02_bsw_layers.md          BSW stacks: COM, MEM, DIAG, system, MCAL
│   ├── 03_rte_and_swc.md         VFB, SWCs, ports, runnables, RTE API
│   ├── 04_com_stack.md           signal→PDU→frame, CAN TX/RX, Ethernet, Nm
│   ├── 05_os_and_timing.md       OSEK-based OS, tasks, alarms, protection
│   └── 06_safety_security.md     ISO 26262/ASIL, E2E, SecOC, crypto stack
├── 02_adaptive_platform/
│   ├── 01_intro.md               why Adaptive, Classic vs Adaptive table
│   ├── 02_functional_clusters.md ara:: clusters + Classic↔Adaptive mapping
│   └── 03_communication_ara_com.md  ara::com, SOME/IP, DDS, manifests
├── 03_methodology_tools/
│   ├── 01_methodology.md         the dev workflow, ECU extract, RTE gen
│   ├── 02_arxml.md               the ARXML exchange format + example
│   └── 03_toolchains.md          Vector/EB/ETAS/vendor tools + free options
├── 04_cheatsheets/
│   ├── acronyms.md               every abbreviation you'll meet
│   └── layers_quickref.md        stacks & flows for rapid recall
├── 05_exercises/
│   ├── exercises.md              Sets A–G + mini-projects
│   ├── answers.md                worked answers with explanations
│   └── sample.arxml              tiny model to practice reading ARXML
├── 06_mcal_lab/                  hands-on MCAL: write Mcu/Port/Dio/Gpt drivers for a virtual AURIX / SPC58 (see its README)
└── progress/
    └── progress.md               your checklist and log
```

## Learning tips specific to AUTOSAR
- **Anchor on the layered stack.** Almost every Classic topic is "where does this sit and what's above/below it?" Draw the stack until it's automatic.
- **Trace one signal end-to-end.** If you can walk a CAN signal from SWC to wire and back, you understand 60% of Classic.
- **Map new Adaptive concepts to Classic ones** (see the tables) — the responsibilities repeat; only the implementation changes.
- **Read real ARXML.** Being able to follow a `SHORT-NAME` path and resolve a `*-REF` is a practical, hireable skill.

## Suggested next additions (ask me to build any of these)
- A hands-on **vsomeip SOME/IP** mini-project with runnable code.
- A **Python ARXML parser** project that extracts interfaces and signal paths.
- Deep-dive notes on **UDS/diagnostics (Dcm/Dem)** or **the bootloader / OTA flow**.
- **Interview question bank** with model answers.
- Expansion into other embedded topics (RTOS internals, CAN/LIN/Ethernet protocols, ISO 26262 process).
