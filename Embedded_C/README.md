# Embedded C Learning Workspace

Learn and practice the C that actually gets written for microcontrollers and safety-critical systems: correct, portable, deterministic, and reviewable. Companion to the `../AUTOSAR` workspace.

> **Why this isn't just "C":** on a desktop you have an MMU, gigabytes of RAM, an OS, and a crash is a bad day. On an MCU you have kilobytes, no memory protection, hardware registers that change under your feet, interrupts that preempt you mid-statement, and a crash may be a safety event. Every topic here follows from that.

> **See the big picture first:** open `../Concept_Maps/concept_maps.html` in a browser. It maps all 39 Embedded C concepts, how they depend on each other, and how they connect to AUTOSAR.

## How to use this
1. Open `00_roadmap/ROADMAP.md` — six phases with checkpoints.
2. Read the notes for a phase, then do the matching exercise set **and run the code**.
3. Track yourself in `progress/progress.md`.
4. Break the example programs on purpose. Watching `-O2` delete your loop teaches more than any paragraph.

## Folder map
```
Embedded_C/
├── README.md                        ← you are here
├── 00_roadmap/ROADMAP.md            6-phase plan with checkpoints
├── 01_core_language/
│   ├── 01_types_and_memory_layout.md   fixed-width types, promotion, .text/.data/.bss, alignment
│   ├── 02_pointers.md                  declarations, decay, function pointers, opaque handles
│   ├── 03_storage_classes_qualifiers.md static/extern/const/volatile/restrict/inline
│   ├── 04_structs_unions_bitfields.md  padding, packing, tagged unions, why bitfields aren't portable
│   ├── 05_bit_manipulation.md          set/clear/toggle, field RMW, W1C hazards
│   └── 06_undefined_behavior.md        the UB list, signed vs unsigned, sanitizers
├── 02_bare_metal/
│   ├── 01_memory_mapped_io.md          register overlays, bring-up order
│   ├── 02_volatile_and_atomicity.md    ★ races, tearing, barriers, critical sections
│   ├── 03_interrupts.md                ISR rules, priorities, vector table, deferred work
│   ├── 04_startup_and_linker.md        reset → main(), linker scripts, VMA/LMA, stack overflow
│   └── 05_no_malloc_patterns.md        static pools, ring buffers, caller-provides-storage
├── 03_misra_safety/
│   ├── 01_misra_overview.md            editions, categories, Essential Type Model
│   ├── 02_key_rules.md                 the rules you'll hit, with before/after
│   └── 03_defensive_coding.md          bounded loops, safe states, watchdog discipline
├── 04_debug_optimize/
│   ├── 01_debugging.md                 hard-fault triage, CFSR decoding, Heisenbugs
│   └── 02_optimization_and_size.md     measure first, flash/RAM/power reduction
├── 05_cheatsheets/
│   ├── quickref.md                     syntax, sections, flags, commands
│   └── gotchas.md                      the top 25 traps, ranked by cost
├── 06_exercises/
│   ├── exercises.md                    Sets A–G + mini-projects
│   ├── answers.md                      worked answers with explanations
│   └── code/                           10 runnable programs + Makefile
└── progress/progress.md                your checklist and log
```

★ = if you read only one file, read that one. Most hard-to-reproduce embedded bugs live there.

## The code actually runs
```bash
cd 06_exercises/code
make run      # build and run all ten programs
make ub       # sanitizer builds — watch UBSan/ASan catch planted defects
```
Verified: zero warnings under `gcc -std=c99 -Wall -Wextra -O2`; all ten programs exit 0; the self-testing programs report **15/15** and **16/16** checks passing; the sanitizer builds correctly report signed overflow, a bad shift, an out-of-bounds read, and a stack-buffer-overflow.

Hardware topics are simulated in RAM, so no board is required — but if you get an STM32 or ESP32, the roadmap's final section gives an on-target progression.

## The four habits that prevent most embedded bugs
1. **Maximum warnings, treated as errors** — `-Wall -Wextra -Wconversion -Werror`, kept clean.
2. **Fixed-width types and explicit casts** — never let the compiler narrow silently.
3. **`volatile` *plus* real concurrency discipline** — `volatile` is a compiler directive, not a lock.
4. **Test your logic on the host under sanitizers** — bugs found on a PC cost minutes; on target, hours.

## Relationship to the AUTOSAR workspace
These pair directly. AUTOSAR defines the *architecture*; this defines the *language discipline* used to implement it. Specific bridges:
- MISRA C ↔ AUTOSAR/ISO 26262 coding requirements
- Defensive redundancy (`03_misra_safety/03`) ↔ AUTOSAR E2E protection
- Watchdog check-in scheme ↔ AUTOSAR WdgM alive supervision
- Static allocation & bounded timing ↔ Classic Platform's static configuration
- Register/MCAL-level code ↔ the AUTOSAR MCAL layer

## Suggested next additions (ask me to build any of these)
- **Fixed-point math library** with full host unit tests (Q16.16, saturating).
- **RTOS concepts** — tasks, scheduling, priority inversion, FreeRTOS patterns.
- **Communication protocols** — CAN, SPI, I²C, UART at the register level.
- **Unit testing setup** — Unity/Ceedling with mocks for hardware.
- **Interview question bank** for embedded C roles, with model answers.
- **Linker script deep-dive** with a worked STM32 example.
