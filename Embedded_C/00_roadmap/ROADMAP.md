# Embedded C Learning Roadmap

**Goal:** Write C that is correct, portable, deterministic, and safe on resource-constrained hardware — the kind of C that passes review in an automotive/safety-critical project.

**Why this differs from "normal" C:** on a desktop you have an MMU, gigabytes of RAM, an OS, and a crash is a bad day. On an MCU you have kilobytes, no MMU, hardware registers that change under your feet, interrupts that preempt you mid-statement, and a crash may be a safety event. That reality drives every topic below.

Track completion in `../progress/progress.md`. Runnable code lives in `../06_exercises/code/`.

---

## Phase 1 — Types, memory & the machine model (1 week)
**Goal:** Know exactly what your data costs and where it lives.

- Read: `01_core_language/01_types_and_memory_layout.md`
- Read: `01_core_language/03_storage_classes_qualifiers.md`
- Practice: Set A; run `code/01_sizes_and_layout.c`, `code/02_endianness.c`
- **Checkpoint:** Explain the `.text/.rodata/.data/.bss/heap/stack` layout, why `uint8_t` beats `unsigned char` in a portable driver, what integer promotion does to `uint8_t` arithmetic, and what `static` means in its two distinct contexts.

## Phase 2 — Pointers & aggregates (1 week)
**Goal:** Total fluency with pointers, structs, unions, and bitfields.

- Read: `01_core_language/02_pointers.md`
- Read: `01_core_language/04_structs_unions_bitfields.md`
- Practice: Set B; run `code/03_pointers.c`, `code/04_struct_packing.c`
- **Checkpoint:** Read `const char * const p` aloud correctly, declare a function pointer and a table of them, explain struct padding/alignment, and state why bitfields are non-portable.

## Phase 3 — Bit manipulation & undefined behavior (4–5 days)
**Goal:** Manipulate bits idiomatically and recognize UB on sight.

- Read: `01_core_language/05_bit_manipulation.md`
- Read: `01_core_language/06_undefined_behavior.md`
- Practice: Set C; run `code/05_bit_ops.c`, `code/06_ub_demos.c`
- **Checkpoint:** Write set/clear/toggle/test macros safely, and identify five distinct UB categories in a code snippet.

## Phase 4 — Bare-metal programming (1.5 weeks)
**Goal:** Talk to hardware correctly.

- Read: `02_bare_metal/01_memory_mapped_io.md`
- Read: `02_bare_metal/02_volatile_and_atomicity.md`
- Read: `02_bare_metal/03_interrupts.md`
- Read: `02_bare_metal/04_startup_and_linker.md`
- Read: `02_bare_metal/05_no_malloc_patterns.md`
- Practice: Set D; run `code/07_register_sim.c`, `code/08_ring_buffer.c`
- **Checkpoint:** Explain what `volatile` does and does *not* guarantee, describe a read-modify-write race with an ISR and two ways to fix it, and walk from reset vector to `main()`.

## Phase 5 — MISRA C & safety-critical style (1 week)
**Goal:** Write code that passes static analysis and review in a safety project.

- Read: `03_misra_safety/01_misra_overview.md`
- Read: `03_misra_safety/02_key_rules.md`
- Read: `03_misra_safety/03_defensive_coding.md`
- Practice: Set E (fix MISRA violations); run `code/09_misra_fixme.c`
- **Checkpoint:** Explain mandatory/required/advisory, describe the Essential Type Model, and rewrite a snippet to remove five common violations.

## Phase 6 — Debugging & optimization (ongoing)
**Goal:** Find bugs fast; make code small and fast without breaking it.

- Read: `04_debug_optimize/01_debugging.md`
- Read: `04_debug_optimize/02_optimization_and_size.md`
- Practice: Set F; run `code/10_hardfault_patterns.c`
- **Checkpoint:** List your first five steps when an MCU hard-faults; explain why you measure before optimizing and three ways to cut flash usage.

---

## Weekly rhythm
2–3 reading sessions (30–45 min) + one hands-on session where you actually compile, break, and fix code. **The compiling matters** — reading about UB teaches far less than watching `-O2` delete your loop.

## Build the exercise code
```bash
cd 06_exercises/code
make            # build all
make run        # build and run all
make clean
```
Any C99 compiler works (`gcc`, `clang`). Everything is host-runnable — hardware topics are simulated so you can experiment without a board.

## If you have hardware
An STM32 "Blue Pill"/Nucleo or an ESP32 costs very little and makes Phases 4–6 real. Recommended progression on-target: blink an LED by writing registers directly (no HAL) → UART printf → timer interrupt → ring-buffered UART RX via ISR. That sequence exercises nearly everything in this workspace.
