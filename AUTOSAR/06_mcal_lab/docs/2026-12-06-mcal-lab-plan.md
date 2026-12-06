# MCAL Lab, Sub-project 1: Virtual MCU + Mcu/Port/Dio/Gpt — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build `AUTOSAR/06_mcal_lab/`: a virtual microcontroller with switchable AURIX TC3xx-style and SPC58-style register models, the AUTOSAR R4.4 Mcu/Port/Dio/Gpt APIs (learner skeletons plus a reference implementation), an ARXML → C configuration generator, a step-by-step test suite, a door-lock application and a live browser dashboard.

**Architecture:** One native C99 program per run: `vmcu/` (core + one flavour) + `det/` + drivers (`mcal/src` or `mcal/reference`, each split into a generic part and a per-chip `*_Hw.c` part) + generated configuration + `app/` or `tests/`. Drivers touch registers only through `VMCU_*` macros, which run the peripheral model, advance virtual time by 10 ns and log the access. `tools/build.py` generates, compiles and runs; `tools/dashboard.mjs` runs the app paced in real time and relays its JSON-lines event stream to `tools/dashboard.html`.

**Tech Stack:** C99 compiled by clang; Python 3 standard library (generator, build, generator tests); Node 22 built-ins only (dashboard bridge and its smoke test); plain HTML/JS page.

**Spec:** `AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-design.md`.

**How this plan was made:** every file below was built and run before the plan was written. With the files exactly as given, the reference drivers pass 86/86 tests on AURIX and 85/85 on SPC58, the skeletons build and fail cleanly (40/86 and 39/85), and the dashboard smoke test passes 7/7 on both chips. If your result differs from an "Expected" line, the transcription differs from the plan: compare before changing code.

## Global Constraints

- All files live under `D:/Embedded/AUTOSAR/06_mcal_lab/`; all commands below run from that folder unless a path says otherwise. Branch: `feat/mcal-lab`.
- Toolchain: `clang -std=c99 -Wall -Wextra`, plus `-Werror` for reference builds; `-D_CRT_SECURE_NO_WARNINGS` (Windows CRT). Python 3 **standard library only**. Node 22, **no npm packages**.
- Drivers access registers **only** through `VMCU_READ32`, `VMCU_WRITE32`, `VMCU_MODIFY32`, `VMCU_READ8`, `VMCU_WRITE8`. A source check enforces it.
- `app/` must not use any chip-specific symbol (`P00`, `STM0`, `SIUL2`, `PIT`, `SCU`, `MC_ME`, `VMCU_AURIX`, ...). A source check enforces it.
- AUTOSAR R4.4 IDs: Mcu 101, Port 124, Dio 120, Gpt 100. DET error and service IDs exactly as in `mcal/include/*.h` (Task 3); they match spec §5, plus `GPT_E_INIT_FAILED` 0x0E for `Gpt_Init(NULL)`.
- The dashboard listens on `127.0.0.1` only.
- Text files use LF line endings (the block tool writes LF).
- Generated files and binaries go to `build/` (git-ignored). Nothing is generated into `config/`.
- Commit messages follow the repository style (Vietnamese without diacritics, `feat(mcal-lab): ...`) and end with the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Deviations from the spec (decided while pre-building; the README lists them for the learner)

- The program loop is `Vmcu_Start` / `Vmcu_Running` / `Vmcu_WaitForInterrupt` / `Vmcu_Finish` (see `app/main.c`) instead of `Vmcu_Run(mainLoop)`.
- Generated output goes to `build/<flavour>/gen/app` (from `config/<flavour>`) and `build/<flavour>/gen/test` (from the fixture `tests/config/<flavour>`). Extra generated files: `Dio_Lcfg.c` (configured channel/port/group lists for DET checks) and `Board_Cfg.c|h` (from `board.json`, set at run time with `Vmcu_SetBoard`).
- `GptHwChannel` is a lab parameter of `GptChannelConfiguration`. Gpt tick frequency is checked against the timer clock of clock setting 0. Lab symbol `GptConf_TickFrequency_<Name>`.
- Extra events: `meta`, `clock`, `switch`, `end` (and the bridge adds `exit`, `restart`, `history`).
- The floating-input warning is given only for pins wired to a board switch (a port read samples all 16 pins).
- Each driver has `<Module>_Lab_Reset()` for the tests, and is split into a generic part and a chip part joined by `mcal/include/Mcal_Hw.h`.
- `tlib.h` uses case tables (`TLIB_CASE(step, fn)`) instead of a `TEST(step, name)` macro; `build.py` generates the suite list.

## Applying code blocks

Every file is given as a fenced block whose info string is `id=<block-id> create=<path>`. Create each file with exactly that content, either by hand or with the block tool, which writes LF endings and creates folders:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py <this-plan.md> D:/Embedded/AUTOSAR/06_mcal_lab <block-id> [<block-id> ...]
```

## File map

| Path | Responsibility | Task |
|---|---|---|
| `.gitignore` | ignore `build/`, `__pycache__/` | 1 |
| `mcal/include/Std_Types.h` | AUTOSAR standard types | 1 |
| `det/Det.h`, `det/Det.c` | `Det_ReportError` → `det` event + test spy | 1 |
| `tests/tlib.h`, `tests/test_main.c` | test framework and runner (`--step`, `--suite`) | 1 |
| `vmcu/vmcu.h`, `vmcu/vmcu.c` | virtual time, register access hooks, interrupts, pins/board, register log, event stream, stdin commands | 1 |
| `vmcu/aurix/regs.h`, `aurix.c`, `meta.c` | AURIX register sheet, behaviour, dashboard metadata | 1 |
| `tests/test_vmcu_aurix.c` | step-0 tests of the AURIX model | 1 |
| `vmcu/spc58/regs.h`, `spc58.c`, `meta.c`, `tests/test_vmcu_spc58.c` | SPC58 model and its tests | 2 |
| `mcal/include/Port.h`, `Dio.h`, `Mcu.h`, `Gpt.h`, `Mcal_Hw.h` | provided R4.4 API headers and the generic/chip interface | 3 |
| `tools/gen_config.py` | ARXML + board.json → C, with validation | 3 |
| `tests/config/<flavour>/Mcal.arxml`, `board.json` | fixture configuration the tests rely on | 3 |
| `config/<flavour>/Mcal.arxml`, `board.json` | the learner's door-lock configuration | 3 |
| `tests/test_gen.py` | generator tests (step 7) | 3 |
| `tools/build.py` | gen → compile → run tests, source checks, `run` summary | 4 |
| `tests/lab_test.h`, `tests/test_port.c`, `test_dio.c`, `test_mcu.c`, `test_gpt.c`, `test_app.c` | driver and app test suites | 4 |
| `mcal/src/**` | learner skeletons (TODO per step) | 4 |
| `app/App.h`, `App.c`, `DoorLock.h`, `DoorLock.c`, `main.c` | door-lock application | 4 |
| `mcal/reference/**` | reference drivers | 5 |
| `tools/dashboard.mjs`, `tools/dashboard.html`, `tests/test_dashboard.mjs` | live dashboard and its smoke test | 6 |
| `README.md`, edit of `../README.md` | learner guide; link from the AUTOSAR workspace | 7 |

---

### Task 1: Virtual MCU core and the AURIX register model

**Files:**
- Create: `.gitignore`, `mcal/include/Std_Types.h`, `det/Det.h`, `det/Det.c`, `tests/tlib.h`, `tests/test_main.c`, `tests/test_vmcu_aurix.c`, `vmcu/vmcu.h`, `vmcu/vmcu.c`, `vmcu/aurix/regs.h`, `vmcu/aurix/aurix.c`, `vmcu/aurix/meta.c`
- Temporary (git-ignored): `build/suites_vmcu.c`

**Interfaces:**
- Consumes: nothing.
- Produces (used by every later task):
  - `vmcu.h`: `VMCU_READ32/WRITE32/MODIFY32/READ8/WRITE8`, `VMCU_ACCESS_NS` (10), `Vmcu_Now`, `Vmcu_RunFor(ns)`, `Vmcu_WaitForInterrupt`, `Irq_Install(Irq_SourceType, Vmcu_IsrType)`, `Vmcu_BoardItem {pin, kind, arg, closedAtReset, name}`, `VMCU_BOARD_LED`/`VMCU_BOARD_SWITCH`, `Vmcu_SetBoard(items, count)`, `Vmcu_BoardItems()`, `Vmcu_BoardCount()`, `Vmcu_SetSwitch(pin, closed)`, `Vmcu_PinLevel`, `Vmcu_PinState` (−1 = floating), `Vmcu_LedOn`, `Vmcu_Reset`, `Vmcu_Start(argc, argv)` (`--events`, `--pace x`, `--max-ms n`), `Vmcu_Running`, `Vmcu_Finish`, `Vmcu_SysClockHz`, `Vmcu_TimerClockHz`, `Vmcu_Warn`, `Vmcu_WarnCount`, `Vmcu_LastWarn`, `Vmcu_EventsOn`, `Vmcu_Emitf`, `RegLog_Clear/WritesTo/ReadsOf/FirstWrite/LastValue`; flavour interface `VmcuF_*` incl. `VmcuF_PllLocked`.
  - `aurix/regs.h`: `Vmcu_PortRegs` (`OUT, OMR, IOCR[4], IN`), `P00`..`P33`, `Vmcu_AurixPort(portNumber)`, `VMCU_PIN_ID/PORT/INDEX`, `PORT_OMR_PS/PCL`, `PORT_IOCR_INDEX/PC_SHIFT/PC_MASK`, `PORT_PC_*`, `STM0/STM1` (`TIM0, CMP[2], CMCON, ICR, ISCR`) and `STM_*` macros, `SRC->STMSR[stm][cmp]`, `SRC_SRE`, `SCU` and `SCU_*` macros, `VMCU_PLL_LOCK_NS`, `Irq_SourceType` (`IRQ_STM0_SR0`..`IRQ_STM1_SR1`, `IRQ_COUNT`).
  - `Det.h`: `Det_ReportError`, `DetSpy_Reset/Count/Last`, `DetSpy_EntryType {ModuleId, InstanceId, ApiId, ErrorId}`.
  - `tlib.h`: `Tlib_Case`, `Tlib_Suite`, `TLIB_CASE(step, fn)`, `TLIB_COUNT`, `EXPECT_TRUE/EQ/NEAR/DET/NO_DET`. The runner expects `Tlib_Suites[]` and `Tlib_SuiteCount` (generated by `build.py` from Task 4 on).

- [ ] **Step 1: Write the test infrastructure and the failing AURIX model tests**

`.gitignore`:

```text id=t1-gitignore create=.gitignore
build/
__pycache__/
```

`mcal/include/Std_Types.h`:

```c id=t1-mcal-include-std-types-h create=mcal/include/Std_Types.h
/* Std_Types.h - AUTOSAR standard types (subset used by the lab) */
#ifndef STD_TYPES_H
#define STD_TYPES_H

#include <stdint.h>
#include <stddef.h>

typedef uint8_t  uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;
typedef int8_t   sint8;
typedef int16_t  sint16;
typedef int32_t  sint32;
typedef uint8_t  boolean;

#ifndef TRUE
#define TRUE  1u
#endif
#ifndef FALSE
#define FALSE 0u
#endif

typedef uint8 Std_ReturnType;
#define E_OK      ((Std_ReturnType)0u)
#define E_NOT_OK  ((Std_ReturnType)1u)

#define STD_HIGH  1u
#define STD_LOW   0u
#define STD_ON    1u
#define STD_OFF   0u

#define NULL_PTR  ((void *)0)

#endif /* STD_TYPES_H */
```

`det/Det.h`:

```c id=t1-det-det-h create=det/Det.h
/* Det.h - Default Error Tracer (lab version): reports go to the dashboard and to a test spy */
#ifndef DET_H
#define DET_H

#include "Std_Types.h"

#define DET_MODULE_ID 15u

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId);

/* ---- test spy ---- */
typedef struct {
    uint16 ModuleId;
    uint8  InstanceId;
    uint8  ApiId;
    uint8  ErrorId;
} DetSpy_EntryType;

void             DetSpy_Reset(void);
uint32           DetSpy_Count(void);
DetSpy_EntryType DetSpy_Last(void);

#endif /* DET_H */
```

`det/Det.c`:

```c id=t1-det-det-c create=det/Det.c
/* Det.c - Default Error Tracer (lab version) */
#include "Det.h"
#include "vmcu.h"
#include <stdio.h>

typedef struct { uint16 module; uint8 id; const char *name; } NameEntry;

/* module, service and error names from the R4.4 SWS documents (Mcu 101, Gpt 100, Dio 120, Port 124) */
static const NameEntry s_apis[] = {
    { 101u, 0x00u, "Mcu_Init" }, { 101u, 0x02u, "Mcu_InitClock" }, { 101u, 0x03u, "Mcu_DistributePllClock" },
    { 101u, 0x04u, "Mcu_GetPllStatus" },
    { 124u, 0x00u, "Port_Init" }, { 124u, 0x01u, "Port_SetPinDirection" }, { 124u, 0x02u, "Port_RefreshPortDirection" },
    { 124u, 0x04u, "Port_SetPinMode" },
    { 120u, 0x00u, "Dio_ReadChannel" }, { 120u, 0x01u, "Dio_WriteChannel" }, { 120u, 0x02u, "Dio_ReadPort" },
    { 120u, 0x03u, "Dio_WritePort" }, { 120u, 0x04u, "Dio_ReadChannelGroup" }, { 120u, 0x05u, "Dio_WriteChannelGroup" },
    { 120u, 0x11u, "Dio_FlipChannel" },
    { 100u, 0x01u, "Gpt_Init" }, { 100u, 0x03u, "Gpt_GetTimeElapsed" }, { 100u, 0x04u, "Gpt_GetTimeRemaining" },
    { 100u, 0x05u, "Gpt_StartTimer" }, { 100u, 0x06u, "Gpt_StopTimer" }, { 100u, 0x07u, "Gpt_EnableNotification" },
    { 100u, 0x08u, "Gpt_DisableNotification" },
};

static const NameEntry s_errors[] = {
    { 101u, 0x0Au, "MCU_E_PARAM_CONFIG" }, { 101u, 0x0Bu, "MCU_E_PARAM_CLOCK" }, { 101u, 0x0Eu, "MCU_E_PLL_NOT_LOCKED" },
    { 101u, 0x0Fu, "MCU_E_UNINIT" }, { 101u, 0x10u, "MCU_E_PARAM_POINTER" },
    { 124u, 0x0Au, "PORT_E_PARAM_PIN" }, { 124u, 0x0Bu, "PORT_E_DIRECTION_UNCHANGEABLE" }, { 124u, 0x0Cu, "PORT_E_INIT_FAILED" },
    { 124u, 0x0Du, "PORT_E_PARAM_INVALID_MODE" }, { 124u, 0x0Eu, "PORT_E_MODE_UNCHANGEABLE" }, { 124u, 0x0Fu, "PORT_E_UNINIT" },
    { 124u, 0x10u, "PORT_E_PARAM_POINTER" },
    { 120u, 0x0Au, "DIO_E_PARAM_INVALID_CHANNEL_ID" }, { 120u, 0x14u, "DIO_E_PARAM_INVALID_PORT_ID" },
    { 120u, 0x1Fu, "DIO_E_PARAM_INVALID_GROUP" }, { 120u, 0x20u, "DIO_E_PARAM_POINTER" },
    { 100u, 0x0Au, "GPT_E_UNINIT" }, { 100u, 0x0Bu, "GPT_E_BUSY" }, { 100u, 0x0Du, "GPT_E_ALREADY_INITIALIZED" },
    { 100u, 0x0Eu, "GPT_E_INIT_FAILED" }, { 100u, 0x14u, "GPT_E_PARAM_CHANNEL" }, { 100u, 0x15u, "GPT_E_PARAM_VALUE" },
    { 100u, 0x16u, "GPT_E_PARAM_POINTER" },
};

static DetSpy_EntryType s_last;
static uint32 s_count;

static const char *lookup(const NameEntry *t, size_t n, uint16 module, uint8 id, char *fallback)
{
    size_t i;
    for (i = 0u; i < n; i++) if (t[i].module == module && t[i].id == id) return t[i].name;
    sprintf(fallback, "0x%02X", (unsigned)id);
    return fallback;
}

static const char *module_name(uint16 module)
{
    switch (module) {
    case 100u: return "Gpt";
    case 101u: return "Mcu";
    case 120u: return "Dio";
    case 124u: return "Port";
    default:   return "?";
    }
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    char a[8], e[8];
    s_last.ModuleId = ModuleId;
    s_last.InstanceId = InstanceId;
    s_last.ApiId = ApiId;
    s_last.ErrorId = ErrorId;
    s_count++;
    Vmcu_Emitf("{\"type\":\"det\",\"t\":%llu,\"module\":\"%s\",\"moduleId\":%u,\"instance\":%u,\"api\":\"%s\",\"error\":\"%s\"}",
               (unsigned long long)Vmcu_Now(), module_name(ModuleId), (unsigned)ModuleId, (unsigned)InstanceId,
               lookup(s_apis, sizeof s_apis / sizeof s_apis[0], ModuleId, ApiId, a),
               lookup(s_errors, sizeof s_errors / sizeof s_errors[0], ModuleId, ErrorId, e));
    return E_OK;
}

void DetSpy_Reset(void)
{
    s_count = 0u;
    s_last.ModuleId = 0u;
    s_last.InstanceId = 0u;
    s_last.ApiId = 0u;
    s_last.ErrorId = 0u;
}

uint32 DetSpy_Count(void) { return s_count; }
DetSpy_EntryType DetSpy_Last(void) { return s_last; }
```

`tests/tlib.h`:

```c id=t1-tests-tlib-h create=tests/tlib.h
/* tlib.h - tiny test framework for the MCAL lab (no dependencies).
 * Each tests/test_<name>.c defines:  const Tlib_Suite Suite_<Name> = { "<Name>", setup, cases, count };
 * build.py generates the suite list; tests/test_main.c runs them. */
#ifndef TLIB_H
#define TLIB_H

#include <stdio.h>
#include "Det.h"
#include "vmcu.h"

typedef struct {
    int         step;    /* exercise step that unlocks this test (0 = provided code) */
    const char *name;
    void      (*fn)(void);
} Tlib_Case;

typedef struct {
    const char      *name;
    void           (*setup)(void);   /* called before each test, after Vmcu_Reset; may be NULL */
    const Tlib_Case *cases;
    unsigned         count;
} Tlib_Suite;

#define TLIB_CASE(step, fn) { (step), #fn, fn }
#define TLIB_COUNT(arr)     (sizeof(arr) / sizeof((arr)[0]))

void Tlib_Fail(const char *file, int line, const char *fmt, ...);

#define EXPECT_TRUE(c) \
    do { if (!(c)) Tlib_Fail(__FILE__, __LINE__, "expected %s", #c); } while (0)

#define EXPECT_EQ(a, b) \
    do { unsigned long long tlib_a_ = (unsigned long long)(a), tlib_b_ = (unsigned long long)(b); \
         if (tlib_a_ != tlib_b_) Tlib_Fail(__FILE__, __LINE__, "%s == %s: got %llu (0x%llX), expected %llu (0x%llX)", \
                                           #a, #b, tlib_a_, tlib_a_, tlib_b_, tlib_b_); } while (0)

#define EXPECT_NEAR(a, b, tol) \
    do { long long tlib_a_ = (long long)(a), tlib_b_ = (long long)(b), tlib_d_ = tlib_a_ - tlib_b_; \
         if (tlib_d_ < 0) tlib_d_ = -tlib_d_; \
         if (tlib_d_ > (long long)(tol)) Tlib_Fail(__FILE__, __LINE__, "%s ~= %s: got %lld, expected %lld (+/- %lld)", \
                                                  #a, #b, tlib_a_, tlib_b_, (long long)(tol)); } while (0)

/* the last DET report must be exactly (module, api, error) */
#define EXPECT_DET(module, api, error) \
    do { DetSpy_EntryType tlib_e_ = DetSpy_Last(); \
         if (DetSpy_Count() == 0u) Tlib_Fail(__FILE__, __LINE__, "expected a DET report (api 0x%02X, error 0x%02X), got none", (unsigned)(api), (unsigned)(error)); \
         else if (tlib_e_.ModuleId != (module) || tlib_e_.ApiId != (api) || tlib_e_.ErrorId != (error)) \
             Tlib_Fail(__FILE__, __LINE__, "expected DET (module %u, api 0x%02X, error 0x%02X), got (module %u, api 0x%02X, error 0x%02X)", \
                       (unsigned)(module), (unsigned)(api), (unsigned)(error), \
                       (unsigned)tlib_e_.ModuleId, (unsigned)tlib_e_.ApiId, (unsigned)tlib_e_.ErrorId); } while (0)

#define EXPECT_NO_DET() \
    do { if (DetSpy_Count() != 0u) { DetSpy_EntryType tlib_e_ = DetSpy_Last(); \
         Tlib_Fail(__FILE__, __LINE__, "unexpected DET report (module %u, api 0x%02X, error 0x%02X)", \
                   (unsigned)tlib_e_.ModuleId, (unsigned)tlib_e_.ApiId, (unsigned)tlib_e_.ErrorId); } } while (0)

#endif /* TLIB_H */
```

`tests/test_main.c`:

```c id=t1-tests-test-main-c create=tests/test_main.c
/* test_main.c - test runner. Usage: tests.exe [--step N] [--suite Name] */
#include "tlib.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

extern const Tlib_Suite *const Tlib_Suites[];   /* generated by build.py (suites.c) */
extern const unsigned          Tlib_SuiteCount;

static int  s_failed;
static char s_msg[512];

void Tlib_Fail(const char *file, int line, const char *fmt, ...)
{
    va_list ap;
    const char *base = strrchr(file, '/');
    const char *base2 = strrchr(file, '\\');
    if (base2 > base) base = base2;
    base = base ? base + 1 : file;
    if (s_failed) return;   /* keep the first failure */
    s_failed = 1;
    va_start(ap, fmt);
    vsnprintf(s_msg, sizeof s_msg, fmt, ap);
    va_end(ap);
    snprintf(s_msg + strlen(s_msg), sizeof s_msg - strlen(s_msg), " (%s:%d)", base, line);
}

int main(int argc, char **argv)
{
    int maxStep = 99, i;
    const char *only = NULL;
    unsigned s, c, total = 0u, passed = 0u;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--step") == 0 && i + 1 < argc) maxStep = atoi(argv[++i]);
        else if (strcmp(argv[i], "--suite") == 0 && i + 1 < argc) only = argv[++i];
    }
    for (s = 0u; s < Tlib_SuiteCount; s++) {
        const Tlib_Suite *su = Tlib_Suites[s];
        int step;
        if (only != NULL && strcmp(only, su->name) != 0) continue;
        for (step = 0; step <= maxStep && step < 10; step++) {
            unsigned run = 0u, ok = 0u;
            for (c = 0u; c < su->count; c++) {
                const Tlib_Case *tc = &su->cases[c];
                if (tc->step != step) continue;
                Vmcu_Reset();
                DetSpy_Reset();
                if (su->setup != NULL) su->setup();
                DetSpy_Reset();
                RegLog_Clear();
                s_failed = 0;
                s_msg[0] = '\0';
                tc->fn();
                run++;
                if (s_failed) printf("FAIL  [%d] %-5s %s: %s\n", step, su->name, tc->name, s_msg);
                else { ok++; printf("PASS  [%d] %-5s %s\n", step, su->name, tc->name); }
            }
            if (run > 0u) printf("Step %d · %s: %u/%u passed\n", step, su->name, ok, run);
            total += run;
            passed += ok;
        }
    }
    printf("RESULT: %u/%u passed\n", passed, total);
    return passed == total ? 0 : 1;
}
```

`tests/test_vmcu_aurix.c`:

```c id=t1-tests-test-vmcu-aurix-c create=tests/test_vmcu_aurix.c
/* test_vmcu_aurix.c - step 0: the AURIX register model itself (no MCAL code involved) */
#include "tlib.h"

#define PIN_LED    VMCU_PIN_ID(0u, 5u)   /* P00.5 */
#define PIN_OD     VMCU_PIN_ID(0u, 6u)   /* P00.6 */
#define PIN_SWITCH VMCU_PIN_ID(0u, 7u)   /* P00.7 */

static const Vmcu_BoardItem s_board[] = {
    { PIN_LED,    VMCU_BOARD_LED,    1u, 0u, "LockLed" },
    { PIN_SWITCH, VMCU_BOARD_SWITCH, 0u, 0u, "DoorSwitch" },
};

static void setup(void)
{
    Vmcu_SetBoard(s_board, 2u);
    Vmcu_Reset();
}

static void set_pc(Vmcu_PortRegs *p, unsigned pin, uint32_t code)
{
    VMCU_MODIFY32(p->IOCR[PORT_IOCR_INDEX(pin)], PORT_IOCR_PC_MASK(pin), code << PORT_IOCR_PC_SHIFT(pin));
}

static void omr_sets_clears_and_toggles(void)
{
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u) | PORT_OMR_PS(9u));
    EXPECT_EQ(P00->OUT, (1u << 5) | (1u << 9));
    VMCU_WRITE32(P00->OMR, PORT_OMR_PCL(9u));
    EXPECT_EQ(P00->OUT, 1u << 5);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u) | PORT_OMR_PCL(5u) | PORT_OMR_PS(1u) | PORT_OMR_PCL(1u));
    EXPECT_EQ(P00->OUT, 1u << 1);
    EXPECT_EQ(VMCU_READ32(P00->OMR), 0u);
}

static void output_drives_pad_and_led(void)
{
    set_pc(P00, 5u, PORT_PC_OUTPUT);
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 0);
    EXPECT_EQ(Vmcu_LedOn(PIN_LED), 0);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(5u));
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 1);
    EXPECT_EQ(Vmcu_LedOn(PIN_LED), 1);
    EXPECT_EQ(VMCU_READ32(P00->IN) & (1u << 5), 1u << 5);
}

static void input_reads_pull_and_switch(void)
{
    set_pc(P00, 7u, PORT_PC_INPUT_PULLUP);
    EXPECT_EQ((VMCU_READ32(P00->IN) >> 7) & 1u, 1u);
    Vmcu_SetSwitch(PIN_SWITCH, 1);
    EXPECT_EQ((VMCU_READ32(P00->IN) >> 7) & 1u, 0u);
    set_pc(P00, 8u, PORT_PC_INPUT_PULLDOWN);
    EXPECT_EQ(Vmcu_PinState(VMCU_PIN_ID(0u, 8u)), 0);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void floating_input_warns_once(void)
{
    (void)VMCU_READ32(P00->IN);   /* every P00 pin is an input with no pull after reset */
    EXPECT_EQ(Vmcu_PinState(PIN_SWITCH), -1);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
    {
        uint32_t n = Vmcu_WarnCount();
        (void)VMCU_READ32(P00->IN);
        EXPECT_EQ(Vmcu_WarnCount(), n);
    }
}

static void open_drain_drives_low_or_releases(void)
{
    set_pc(P00, 6u, PORT_PC_OUTPUT | PORT_PC_OPENDRAIN);
    EXPECT_EQ(Vmcu_PinState(PIN_OD), 0);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(6u));
    EXPECT_EQ(Vmcu_PinState(PIN_OD), -1);   /* released, nothing pulls it */
}

static void contention_warns_and_output_wins(void)
{
    set_pc(P00, 7u, PORT_PC_OUTPUT);
    VMCU_WRITE32(P00->OMR, PORT_OMR_PS(7u));
    Vmcu_SetSwitch(PIN_SWITCH, 1);
    EXPECT_EQ(Vmcu_PinLevel(PIN_SWITCH), 1);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

static void unsupported_pc_code_warns(void)
{
    set_pc(P00, 3u, 0x05u);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

static void read_only_writes_are_ignored(void)
{
    VMCU_WRITE32(P00->IN, 0xFFFFu);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    VMCU_WRITE32(STM0->TIM0, 5u);
    EXPECT_EQ(Vmcu_WarnCount(), 2u);
}

static void unknown_address_warns(void)
{
    static volatile uint32_t notARegister;
    (void)VMCU_READ32(notARegister);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void each_access_costs_10ns(void)
{
    uint64_t t0 = Vmcu_Now();
    (void)VMCU_READ32(STM0->TIM0);
    (void)VMCU_READ32(STM0->TIM0);
    EXPECT_EQ(Vmcu_Now() - t0, 2u * VMCU_ACCESS_NS);
}

static void reset_clock_is_backup_100mhz(void)
{
    EXPECT_EQ(Vmcu_SysClockHz(), 100000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 100000000u);
    EXPECT_EQ(SCU->OSCCON, 20u);
}

static void stm_counts_at_timer_clock(void)
{
    Vmcu_RunFor(1000u);   /* 1 us at 100 MHz = 100 ticks */
    EXPECT_NEAR(VMCU_READ32(STM0->TIM0), 101u, 1u);
}

static void pll_locks_after_50us(void)
{
    VMCU_WRITE32(SCU->SYSPLLCON1, 1u << SCU_SYSPLLCON1_K2DIV_SHIFT);
    VMCU_WRITE32(SCU->SYSPLLCON0, (29u << SCU_SYSPLLCON0_NDIV_SHIFT) | SCU_SYSPLLCON0_PLLPWD);   /* VCO 600 MHz */
    EXPECT_EQ(VMCU_READ32(SCU->SYSPLLSTAT) & SCU_SYSPLLSTAT_PLOCK, 0u);
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    EXPECT_EQ(VMCU_READ32(SCU->SYSPLLSTAT) & SCU_SYSPLLSTAT_PLOCK, SCU_SYSPLLSTAT_PLOCK);
    VMCU_WRITE32(SCU->CCUCON0, (1u << SCU_CCUCON0_CLKSEL_SHIFT) | (3u << SCU_CCUCON0_STMDIV_SHIFT));
    EXPECT_EQ(Vmcu_SysClockHz(), 300000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 100000000u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void pll_out_of_range_never_locks(void)
{
    VMCU_WRITE32(SCU->SYSPLLCON0, (9u << SCU_SYSPLLCON0_NDIV_SHIFT) | SCU_SYSPLLCON0_PLLPWD);   /* VCO 200 MHz */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(SCU->SYSPLLSTAT & SCU_SYSPLLSTAT_PLOCK, 0u);
}

static void selecting_unlocked_pll_warns(void)
{
    VMCU_WRITE32(SCU->CCUCON0, (1u << SCU_CCUCON0_CLKSEL_SHIFT) | (1u << SCU_CCUCON0_STMDIV_SHIFT));
    EXPECT_EQ(Vmcu_SysClockHz(), 100000000u);
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

static uint64_t s_isrAt;
static int s_isrCount;
static void stm_isr(void)
{
    s_isrAt = Vmcu_Now();
    s_isrCount++;
    VMCU_WRITE32(STM0->ISCR, STM_ISCR_CMPIRR(0u));
}

static void stm_compare_interrupt_at_exact_time(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_STM0_SR0, stm_isr);
    VMCU_WRITE32(STM0->CMCON, 31u << STM_CMCON_MSIZE_SHIFT(0u));
    VMCU_WRITE32(SRC->STMSR[0][0], SRC_SRE);
    VMCU_WRITE32(STM0->CMP[0], 1000u);                /* tick 1000 at 100 MHz = 10 us */
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));
    Vmcu_RunFor(20000u);
    EXPECT_EQ(s_isrCount, 1);
    EXPECT_EQ(s_isrAt, 10000u);                       /* tick 1000 = exactly 10 us */
    EXPECT_EQ(STM0->ICR & STM_ICR_CMPIR(0u), 0u);
}

static void stm_match_without_sre_only_sets_flag(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_STM0_SR0, stm_isr);
    VMCU_WRITE32(STM0->CMCON, 31u << STM_CMCON_MSIZE_SHIFT(0u));
    VMCU_WRITE32(STM0->CMP[0], 100u);
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));
    Vmcu_RunFor(5000u);
    EXPECT_EQ(s_isrCount, 0);
    EXPECT_EQ(STM0->ICR & STM_ICR_CMPIR(0u), STM_ICR_CMPIR(0u));
}

static void wrong_cmcon_warns(void)
{
    VMCU_WRITE32(STM0->ICR, STM_ICR_CMPEN(0u));   /* CMCON is 0 after reset: MSIZE0 = 0 */
    EXPECT_TRUE(Vmcu_WarnCount() > 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, omr_sets_clears_and_toggles),
    TLIB_CASE(0, output_drives_pad_and_led),
    TLIB_CASE(0, input_reads_pull_and_switch),
    TLIB_CASE(0, floating_input_warns_once),
    TLIB_CASE(0, open_drain_drives_low_or_releases),
    TLIB_CASE(0, contention_warns_and_output_wins),
    TLIB_CASE(0, unsupported_pc_code_warns),
    TLIB_CASE(0, read_only_writes_are_ignored),
    TLIB_CASE(0, unknown_address_warns),
    TLIB_CASE(0, each_access_costs_10ns),
    TLIB_CASE(0, reset_clock_is_backup_100mhz),
    TLIB_CASE(0, stm_counts_at_timer_clock),
    TLIB_CASE(0, pll_locks_after_50us),
    TLIB_CASE(0, pll_out_of_range_never_locks),
    TLIB_CASE(0, selecting_unlocked_pll_warns),
    TLIB_CASE(0, stm_compare_interrupt_at_exact_time),
    TLIB_CASE(0, stm_match_without_sre_only_sets_flag),
    TLIB_CASE(0, wrong_cmcon_warns),
};

const Tlib_Suite Suite_Vmcu = { "Vmcu", setup, s_cases, TLIB_COUNT(s_cases) };
```

Temporary suite list for this task and Task 2 (in `build/`, git-ignored; `build.py` generates the real one from Task 4 on):

```c id=t1-suites create=build/suites_vmcu.c
#include "tlib.h"
extern const Tlib_Suite Suite_Vmcu;
const Tlib_Suite *const Tlib_Suites[] = { &Suite_Vmcu };
const unsigned Tlib_SuiteCount = 1u;
```

Apply:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t1-gitignore t1-mcal-include-std-types-h t1-det-det-h t1-det-det-c \
  t1-tests-tlib-h t1-tests-test-main-c t1-tests-test-vmcu-aurix-c t1-suites
```

- [ ] **Step 2: Run the tests to see them fail**

```bash
clang -std=c99 -Wall -Wextra -Werror -D_CRT_SECURE_NO_WARNINGS -DVMCU_AURIX -Ivmcu -Imcal/include -Idet -Itests vmcu/vmcu.c vmcu/aurix/aurix.c vmcu/aurix/meta.c det/Det.c tests/test_main.c tests/test_vmcu_aurix.c build/suites_vmcu.c -o build/t_aurix.exe && ./build/t_aurix.exe
```

Expected: `clang: error: no such file or directory: 'vmcu/vmcu.c'` (and the same for the AURIX files): nothing implements the virtual MCU yet.

- [ ] **Step 3: Write the virtual MCU core and the AURIX model**

`vmcu/vmcu.h`:

```c id=t1-vmcu-vmcu-h create=vmcu/vmcu.h
/* vmcu.h - virtual microcontroller: flavour-independent API.
 * Drivers include this header and access registers only through the VMCU_* macros.
 * Build with -DVMCU_AURIX or -DVMCU_SPC58. */
#ifndef VMCU_H
#define VMCU_H

#include <stdint.h>

#if defined(VMCU_AURIX)
#include "aurix/regs.h"
#elif defined(VMCU_SPC58)
#include "spc58/regs.h"
#else
#error "Build with -DVMCU_AURIX or -DVMCU_SPC58"
#endif

/* ---------- register access: every driver register access goes through these ---------- */
#define VMCU_ACCESS_NS 10u   /* virtual time cost of one register access */

uint32_t Vmcu_Read32(const volatile uint32_t *reg, const char *func, int line);
void     Vmcu_Write32(volatile uint32_t *reg, uint32_t value, const char *func, int line);
uint8_t  Vmcu_Read8(const volatile uint8_t *reg, const char *func, int line);
void     Vmcu_Write8(volatile uint8_t *reg, uint8_t value, const char *func, int line);

#define VMCU_READ32(r)             Vmcu_Read32(&(r), __func__, __LINE__)
#define VMCU_WRITE32(r, v)         Vmcu_Write32(&(r), (uint32_t)(v), __func__, __LINE__)
#define VMCU_MODIFY32(r, clr, set) VMCU_WRITE32((r), (VMCU_READ32(r) & ~(uint32_t)(clr)) | (uint32_t)(set))
#define VMCU_READ8(r)              Vmcu_Read8(&(r), __func__, __LINE__)
#define VMCU_WRITE8(r, v)          Vmcu_Write8(&(r), (uint8_t)(v), __func__, __LINE__)

/* ---------- virtual time ---------- */
uint64_t Vmcu_Now(void);                 /* nanoseconds since reset */
void     Vmcu_RunFor(uint64_t ns);       /* advance time by ns, dispatching interrupts on the way */
void     Vmcu_WaitForInterrupt(void);    /* jump to the next event (paced in dashboard mode) */

/* ---------- interrupts (stand-in for the OS vector table) ---------- */
typedef void (*Vmcu_IsrType)(void);
void Irq_Install(Irq_SourceType src, Vmcu_IsrType isr);

/* ---------- board: LEDs and switches wired to pins (generated Board_Cfg.c) ---------- */
#define VMCU_BOARD_LED    0u   /* arg = active level (1 = lights when pin drives high) */
#define VMCU_BOARD_SWITCH 1u   /* arg = level the switch pulls to when closed (0 = GND, 1 = VDD) */
typedef struct {
    uint16_t    pin;
    uint8_t     kind;
    uint8_t     arg;
    uint8_t     closedAtReset;
    const char *name;
} Vmcu_BoardItem;
void                  Vmcu_SetBoard(const Vmcu_BoardItem *items, uint16_t count);  /* call before Vmcu_Start/Vmcu_Reset */
const Vmcu_BoardItem *Vmcu_BoardItems(void);
uint16_t              Vmcu_BoardCount(void);

void Vmcu_SetSwitch(uint16_t pin, int closed);
int  Vmcu_PinLevel(uint16_t pin);   /* pad level as an input buffer sees it: 0/1 (floating = pseudo-random) */
int  Vmcu_PinState(uint16_t pin);   /* 0, 1, or -1 when floating (no randomness; for display/tests) */
int  Vmcu_LedOn(uint16_t pin);

/* ---------- lifecycle ---------- */
void Vmcu_Reset(void);                    /* registers to reset values, time 0, logs cleared */
void Vmcu_Start(int argc, char **argv);   /* --events  --pace <x>  --max-ms <n> */
int  Vmcu_Running(void);
int  Vmcu_Finish(void);

/* ---------- clocks ---------- */
uint32_t Vmcu_SysClockHz(void);
uint32_t Vmcu_TimerClockHz(void);         /* fSTM (AURIX) or fPER (SPC58) */

/* ---------- diagnostics ---------- */
void        Vmcu_Warn(const char *fmt, ...);
uint32_t    Vmcu_WarnCount(void);
const char *Vmcu_LastWarn(void);
int         Vmcu_EventsOn(void);
void        Vmcu_Emitf(const char *fmt, ...);   /* emits one JSON line when events are on */

/* ---------- register log (used by tests) ---------- */
void     RegLog_Clear(void);
uint32_t RegLog_WritesTo(const volatile void *reg);
uint32_t RegLog_ReadsOf(const volatile void *reg);
int32_t  RegLog_FirstWrite(const volatile void *reg);   /* sequence number of the first write, -1 if none */
uint32_t RegLog_LastValue(const volatile void *reg);    /* value of the last write (0 if none) */

/* ---------- flavour interface (implemented by aurix/aurix.c or spc58/spc58.c) ---------- */
typedef struct {
    uint8_t isOutput;     /* output driver enabled */
    uint8_t outLevel;     /* level the output drives (0/1) */
    uint8_t openDrain;    /* 1: drives low only, releases for high */
    uint8_t pull;         /* VMCU_PULL_* */
    uint8_t inputEnabled; /* input buffer enabled (reads return 0 otherwise) */
    uint8_t mode;         /* 0 = GPIO, n = alternate function n */
} Vmcu_PinCfg;
#define VMCU_PULL_NONE 0u
#define VMCU_PULL_UP   1u
#define VMCU_PULL_DOWN 2u

void     VmcuF_Reset(void);
int      VmcuF_Describe(const volatile void *addr, char *periph, char *name); /* 1 if a modelled register */
uint32_t VmcuF_OnRead(const volatile void *addr, unsigned size);
void     VmcuF_OnWrite(volatile void *addr, unsigned size, uint32_t value);
uint64_t VmcuF_NextEvent(void);              /* absolute time of the next peripheral event, UINT64_MAX if none */
void     VmcuF_ProcessEvent(uint64_t t);     /* handle every event due at time t */
int      VmcuF_PinInfo(uint16_t pin, Vmcu_PinCfg *cfg);   /* 0 if pin not modelled */
void     VmcuF_PinName(uint16_t pin, char *buf);           /* e.g. "P00.5" or "PA5" */
int      VmcuF_PinByName(const char *name);                /* -1 if unknown */
uint32_t VmcuF_SysClockHz(void);
uint32_t VmcuF_TimerClockHz(void);
int      VmcuF_PllLocked(void);
void     VmcuF_EmitMeta(void);

/* core services for the flavour models */
void     Vmcu_RequestIrq(Irq_SourceType src);
uint64_t Vmcu_TicksToNs(uint64_t ticks, uint32_t hz);  /* ceil(ticks * 1e9 / hz) */
uint64_t Vmcu_NsToTicks(uint64_t ns, uint32_t hz);     /* floor(ns * hz / 1e9) */
void     Vmcu_PinsChanged(void);                       /* re-evaluate pins, emit pin events */

#endif /* VMCU_H */
```

`vmcu/vmcu.c`:

```c id=t1-vmcu-vmcu-c create=vmcu/vmcu.c
/* vmcu.c - virtual microcontroller core: time, register access, interrupts, pins, events */
#include "vmcu.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#include <sys/select.h>
#include <unistd.h>
#endif

#define VMCU_MAX_PIN 1024u
#define REGLOG_SIZE  8192u

typedef struct { const volatile void *addr; uint8_t write; uint32_t value; } RegLogEntry;

static uint64_t     s_now;
static int          s_inIsr;
static uint8_t      s_pending[IRQ_COUNT];
static Vmcu_IsrType s_isr[IRQ_COUNT];
static uint8_t      s_switchClosed[VMCU_MAX_PIN];
static int8_t       s_pinShown[VMCU_MAX_PIN];      /* last emitted state: -2 unknown */
static int8_t       s_pinDirShown[VMCU_MAX_PIN];
static uint8_t      s_floatWarned[VMCU_MAX_PIN];
static uint32_t     s_rng;
static uint32_t     s_warnCount;
static char         s_lastWarn[256];
static int          s_events;
static double       s_pace;            /* 0 = run flat out */
static uint64_t     s_maxNs;           /* 0 = no limit */
static int          s_running;
static int          s_paused;
static const Vmcu_BoardItem *s_board;
static uint16_t     s_boardCount;
static RegLogEntry  s_log[REGLOG_SIZE];
static uint32_t     s_logCount;

/* ---------------------------------------------------------------- events */
int Vmcu_EventsOn(void) { return s_events; }

void Vmcu_Emitf(const char *fmt, ...)
{
    va_list ap;
    if (!s_events) return;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
}

void Vmcu_Warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_lastWarn, sizeof s_lastWarn, fmt, ap);
    va_end(ap);
    s_warnCount++;
    if (s_events) {
        char esc[512];
        size_t i, n = 0u;
        for (i = 0u; s_lastWarn[i] != '\0' && n < sizeof esc - 2u; i++) {
            char ch = s_lastWarn[i];
            if (ch == '"' || ch == '\\') esc[n++] = '\\';
            esc[n++] = (ch == '\n' || ch == '\r') ? ' ' : ch;
        }
        esc[n] = '\0';
        Vmcu_Emitf("{\"type\":\"warn\",\"t\":%llu,\"text\":\"%s\"}", (unsigned long long)s_now, esc);
    }
}

uint32_t Vmcu_WarnCount(void) { return s_warnCount; }
const char *Vmcu_LastWarn(void) { return s_lastWarn; }

/* ---------------------------------------------------------------- time math */
uint64_t Vmcu_TicksToNs(uint64_t ticks, uint32_t hz)
{
    uint64_t q, r;
    if (hz == 0u) return UINT64_MAX;
    q = ticks / hz;
    r = ticks % hz;
    return q * 1000000000ull + (r * 1000000000ull + hz - 1u) / hz;
}

uint64_t Vmcu_NsToTicks(uint64_t ns, uint32_t hz)
{
    return (ns / 1000000000ull) * hz + ((ns % 1000000000ull) * hz) / 1000000000ull;
}

uint64_t Vmcu_Now(void) { return s_now; }

/* emits a clock event when the system clock, timer clock or PLL lock state changed */
static uint32_t s_shownSys, s_shownTimer;
static int      s_shownLock = -1;
static void emit_clock(void)
{
    uint32_t sys = VmcuF_SysClockHz(), tim = VmcuF_TimerClockHz();
    int lock = VmcuF_PllLocked();
    if (!s_events || (sys == s_shownSys && tim == s_shownTimer && lock == s_shownLock)) return;
    s_shownSys = sys;
    s_shownTimer = tim;
    s_shownLock = lock;
    Vmcu_Emitf("{\"type\":\"clock\",\"t\":%llu,\"sysHz\":%lu,\"timerHz\":%lu,\"pllLocked\":%s}",
               (unsigned long long)s_now, (unsigned long)sys, (unsigned long)tim, lock ? "true" : "false");
}

static void advance_to(uint64_t t)
{
    uint64_t e;
    while ((e = VmcuF_NextEvent()) <= t) {
        if (e > s_now) s_now = e;
        VmcuF_ProcessEvent(s_now);
        emit_clock();
    }
    if (t > s_now) s_now = t;
}

/* ---------------------------------------------------------------- interrupts */
void Irq_Install(Irq_SourceType src, Vmcu_IsrType isr)
{
    if ((int)src >= 0 && (int)src < IRQ_COUNT) s_isr[src] = isr;
}

void Vmcu_RequestIrq(Irq_SourceType src)
{
    if ((int)src >= 0 && (int)src < IRQ_COUNT) s_pending[src] = 1u;
}

static int any_pending(void)
{
    int i;
    for (i = 0; i < IRQ_COUNT; i++) if (s_pending[i]) return 1;
    return 0;
}

static void dispatch(void)
{
    int i, guard = 0;
    if (s_inIsr) return;
    while (any_pending() && guard++ < 1000) {
        for (i = 0; i < IRQ_COUNT; i++) {
            if (!s_pending[i]) continue;
            s_pending[i] = 0u;
            Vmcu_Emitf("{\"type\":\"irq\",\"t\":%llu,\"source\":%d}", (unsigned long long)s_now, i);
            if (s_isr[i] != NULL) {
                s_inIsr = 1;
                s_isr[i]();
                s_inIsr = 0;
            } else {
                Vmcu_Warn("interrupt %d requested but no ISR installed (Irq_Install)", i);
            }
        }
    }
}

/* ---------------------------------------------------------------- register log */
void RegLog_Clear(void) { s_logCount = 0u; }

static void log_access(const volatile void *addr, uint8_t write, uint32_t value)
{
    if (s_logCount < REGLOG_SIZE) {
        s_log[s_logCount].addr = addr;
        s_log[s_logCount].write = write;
        s_log[s_logCount].value = value;
        s_logCount++;
    }
}

uint32_t RegLog_WritesTo(const volatile void *reg)
{
    uint32_t i, n = 0u;
    for (i = 0u; i < s_logCount; i++) if (s_log[i].addr == reg && s_log[i].write) n++;
    return n;
}

uint32_t RegLog_ReadsOf(const volatile void *reg)
{
    uint32_t i, n = 0u;
    for (i = 0u; i < s_logCount; i++) if (s_log[i].addr == reg && !s_log[i].write) n++;
    return n;
}

int32_t RegLog_FirstWrite(const volatile void *reg)
{
    uint32_t i;
    for (i = 0u; i < s_logCount; i++) if (s_log[i].addr == reg && s_log[i].write) return (int32_t)i;
    return -1;
}

uint32_t RegLog_LastValue(const volatile void *reg)
{
    uint32_t i;
    for (i = s_logCount; i > 0u; i--) if (s_log[i - 1u].addr == reg && s_log[i - 1u].write) return s_log[i - 1u].value;
    return 0u;
}

/* ---------------------------------------------------------------- register access */
static void before_access(void) { advance_to(s_now + VMCU_ACCESS_NS); }

static void emit_reg(const volatile void *addr, uint32_t oldv, uint32_t newv, const char *func, int line)
{
    char periph[16], name[24];
    if (!s_events) return;
    if (!VmcuF_Describe(addr, periph, name)) return;
    Vmcu_Emitf("{\"type\":\"reg\",\"t\":%llu,\"periph\":\"%s\",\"reg\":\"%s\",\"old\":%lu,\"new\":%lu,\"func\":\"%s\",\"line\":%d}",
               (unsigned long long)s_now, periph, name, (unsigned long)oldv, (unsigned long)newv, func, line);
}

static void check_known(const volatile void *addr, const char *func, int line)
{
    char periph[16], name[24];
    if (!VmcuF_Describe(addr, periph, name)) Vmcu_Warn("%s:%d accessed an address that is not a modelled register", func, line);
}

uint32_t Vmcu_Read32(const volatile uint32_t *reg, const char *func, int line)
{
    uint32_t v;
    before_access();
    check_known(reg, func, line);
    v = VmcuF_OnRead(reg, 4u);
    log_access(reg, 0u, v);
    dispatch();
    return v;
}

void Vmcu_Write32(volatile uint32_t *reg, uint32_t value, const char *func, int line)
{
    uint32_t oldv;
    before_access();
    check_known(reg, func, line);
    oldv = *reg;
    VmcuF_OnWrite(reg, 4u, value);
    log_access(reg, 1u, value);
    emit_reg(reg, oldv, *reg, func, line);
    emit_clock();
    Vmcu_PinsChanged();
    dispatch();
}

uint8_t Vmcu_Read8(const volatile uint8_t *reg, const char *func, int line)
{
    uint8_t v;
    before_access();
    check_known(reg, func, line);
    v = (uint8_t)VmcuF_OnRead(reg, 1u);
    log_access(reg, 0u, v);
    dispatch();
    return v;
}

void Vmcu_Write8(volatile uint8_t *reg, uint8_t value, const char *func, int line)
{
    uint8_t oldv;
    before_access();
    check_known(reg, func, line);
    oldv = *reg;
    VmcuF_OnWrite(reg, 1u, value);
    log_access(reg, 1u, value);
    emit_reg(reg, oldv, *reg, func, line);
    emit_clock();
    Vmcu_PinsChanged();
    dispatch();
}

/* ---------------------------------------------------------------- pins and board */
void Vmcu_SetBoard(const Vmcu_BoardItem *items, uint16_t count)
{
    s_board = items;
    s_boardCount = items != NULL ? count : 0u;
}

const Vmcu_BoardItem *Vmcu_BoardItems(void) { return s_board; }
uint16_t Vmcu_BoardCount(void) { return s_boardCount; }

static int board_switch_level(uint16_t pin, int *level)
{
    uint16_t i;
    for (i = 0u; i < s_boardCount; i++) {
        if (s_board[i].pin == pin && s_board[i].kind == VMCU_BOARD_SWITCH && s_switchClosed[pin]) {
            *level = s_board[i].arg;
            return 1;
        }
    }
    return 0;
}

/* returns 0/1, or -1 when floating */
static int pad_state(uint16_t pin, int warn)
{
    Vmcu_PinCfg c;
    int sw;
    if (pin >= VMCU_MAX_PIN || !VmcuF_PinInfo(pin, &c)) return 0;
    if (c.isOutput && (!c.openDrain || c.outLevel == 0u)) {
        if (warn && board_switch_level(pin, &sw) && sw != (int)c.outLevel && !(s_floatWarned[pin] & 2u)) {
            char nm[16];
            VmcuF_PinName(pin, nm);
            s_floatWarned[pin] |= 2u;   /* bit 1: contention reported */
            Vmcu_Warn("contention on %s: output drives %d but a closed switch pulls to %d (output wins)", nm, c.outLevel, sw);
        }
        return c.outLevel;
    }
    if (board_switch_level(pin, &sw)) return sw;
    if (c.pull == VMCU_PULL_UP) return 1;
    if (c.pull == VMCU_PULL_DOWN) return 0;
    return -1;
}

int Vmcu_PinState(uint16_t pin) { return pad_state(pin, 0); }

static int board_has_switch(uint16_t pin)
{
    uint16_t i;
    for (i = 0u; i < s_boardCount; i++)
        if (s_board[i].pin == pin && s_board[i].kind == VMCU_BOARD_SWITCH) return 1;
    return 0;
}

/* Floating pins read pseudo-random levels. The warning is given once per pin, and only for
 * pins wired to a board switch: reading a port register samples all 16 pins, and unused pins
 * floating is normal. */
int Vmcu_PinLevel(uint16_t pin)
{
    int s = pad_state(pin, 1);
    if (s >= 0) return s;
    if (!(s_floatWarned[pin] & 1u) && board_has_switch(pin)) {
        char nm[16];
        VmcuF_PinName(pin, nm);
        s_floatWarned[pin] |= 1u;   /* bit 0: floating reported */
        Vmcu_Warn("floating input %s: the switch is open and the pin has no pull, reads are random", nm);
    }
    s_rng = s_rng * 1103515245u + 12345u;
    return (int)((s_rng >> 16) & 1u);
}

int Vmcu_LedOn(uint16_t pin)
{
    uint16_t i;
    Vmcu_PinCfg c;
    if (!VmcuF_PinInfo(pin, &c) || !c.isOutput) return 0;
    for (i = 0u; i < s_boardCount; i++) {
        if (s_board[i].pin == pin && s_board[i].kind == VMCU_BOARD_LED) {
            int s = pad_state(pin, 0);
            return s == (int)s_board[i].arg;
        }
    }
    return 0;
}

void Vmcu_SetSwitch(uint16_t pin, int closed)
{
    char nm[16];
    if (pin >= VMCU_MAX_PIN) return;
    s_switchClosed[pin] = closed ? 1u : 0u;
    VmcuF_PinName(pin, nm);
    Vmcu_Emitf("{\"type\":\"switch\",\"t\":%llu,\"pin\":\"%s\",\"closed\":%s}", (unsigned long long)s_now, nm,
               closed ? "true" : "false");
    Vmcu_PinsChanged();
}

void Vmcu_PinsChanged(void)
{
    uint16_t pin;
    Vmcu_PinCfg c;
    if (!s_events) return;
    for (pin = 0u; pin < VMCU_MAX_PIN; pin++) {
        int st, dir;
        if (!VmcuF_PinInfo(pin, &c)) continue;
        st = pad_state(pin, 0);
        dir = c.isOutput ? 1 : 0;
        if (st != s_pinShown[pin] || dir != s_pinDirShown[pin]) {
            char nm[16];
            s_pinShown[pin] = (int8_t)st;
            s_pinDirShown[pin] = (int8_t)dir;
            VmcuF_PinName(pin, nm);
            Vmcu_Emitf("{\"type\":\"pin\",\"t\":%llu,\"pin\":\"%s\",\"dir\":\"%s\",\"level\":%d,\"mode\":%u,\"led\":%d}",
                       (unsigned long long)s_now, nm, dir ? "out" : "in", st, c.mode, Vmcu_LedOn(pin));
        }
    }
}

/* ---------------------------------------------------------------- clocks */
uint32_t Vmcu_SysClockHz(void) { return VmcuF_SysClockHz(); }
uint32_t Vmcu_TimerClockHz(void) { return VmcuF_TimerClockHz(); }

/* ---------------------------------------------------------------- lifecycle */
void Vmcu_Reset(void)
{
    uint16_t i;
    s_now = 0u;
    s_inIsr = 0;
    memset(s_pending, 0, sizeof s_pending);
    memset(s_isr, 0, sizeof s_isr);
    memset(s_switchClosed, 0, sizeof s_switchClosed);
    memset(s_floatWarned, 0, sizeof s_floatWarned);
    memset(s_pinShown, -2, sizeof s_pinShown);
    memset(s_pinDirShown, -2, sizeof s_pinDirShown);
    s_rng = 12345u;
    s_warnCount = 0u;
    s_lastWarn[0] = '\0';
    s_logCount = 0u;
    s_shownSys = s_shownTimer = 0u;
    s_shownLock = -1;
    VmcuF_Reset();
    for (i = 0u; i < s_boardCount; i++) {
        if (s_board[i].kind == VMCU_BOARD_SWITCH && s_board[i].pin < VMCU_MAX_PIN)
            s_switchClosed[s_board[i].pin] = s_board[i].closedAtReset;
    }
}

void Vmcu_RunFor(uint64_t ns)
{
    uint64_t target = s_now + ns, next;
    dispatch();
    while ((next = VmcuF_NextEvent()) <= target) {
        advance_to(next);
        dispatch();
    }
    advance_to(target);
    dispatch();
}

/* ---- host helpers for dashboard mode (pacing and stdin commands) ---- */
static uint64_t real_ms(void)
{
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
#endif
}

static void sleep_ms(unsigned ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000u;
    ts.tv_nsec = (long)(ms % 1000u) * 1000000L;
    nanosleep(&ts, NULL);
#endif
}

/* reads one complete line from stdin if available, without blocking */
static int read_command(char *buf, size_t size)
{
    static char acc[512];
    static size_t len;
    char *nl;
    for (;;) {
        nl = memchr(acc, '\n', len);
        if (nl != NULL) {
            size_t n = (size_t)(nl - acc);
            if (n >= size) n = size - 1u;
            memcpy(buf, acc, n);
            buf[n] = '\0';
            len -= (size_t)(nl - acc) + 1u;
            memmove(acc, nl + 1, len);
            return 1;
        }
        if (len >= sizeof acc - 1u) len = 0u;
        {
#ifdef _WIN32
            HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
            DWORD avail = 0, got = 0;
            if (!PeekNamedPipe(h, NULL, 0, NULL, &avail, NULL) || avail == 0) return 0;
            if (avail > (DWORD)(sizeof acc - 1u - len)) avail = (DWORD)(sizeof acc - 1u - len);
            if (!ReadFile(h, acc + len, avail, &got, NULL) || got == 0) return 0;
            len += got;
#else
            fd_set fds;
            struct timeval tv = {0, 0};
            ssize_t got;
            FD_ZERO(&fds);
            FD_SET(0, &fds);
            if (select(1, &fds, NULL, NULL, &tv) <= 0) return 0;
            got = read(0, acc + len, sizeof acc - 1u - len);
            if (got <= 0) return 0;
            len += (size_t)got;
#endif
        }
    }
}

static const char *json_str(const char *line, const char *key, char *out, size_t size)
{
    char pat[32];
    const char *p, *e;
    snprintf(pat, sizeof pat, "\"%s\":\"", key);
    p = strstr(line, pat);
    if (p == NULL) return NULL;
    p += strlen(pat);
    e = strchr(p, '"');
    if (e == NULL || (size_t)(e - p) >= size) return NULL;
    memcpy(out, p, (size_t)(e - p));
    out[e - p] = '\0';
    return out;
}

/* applies one command; returns 1 if the main loop should regain control */
static int apply_command(const char *line)
{
    char cmd[16], pin[16];
    if (json_str(line, "cmd", cmd, sizeof cmd) == NULL) return 0;
    if (strcmp(cmd, "switch") == 0 && json_str(line, "pin", pin, sizeof pin) != NULL) {
        int id = VmcuF_PinByName(pin);
        if (id >= 0) Vmcu_SetSwitch((uint16_t)id, strstr(line, "\"closed\":true") != NULL);
        return 1;
    }
    if (strcmp(cmd, "speed") == 0) {
        const char *x = strstr(line, "\"x\":");
        if (x != NULL) { double v = atof(x + 4); if (v > 0.0) s_pace = v; }
        return 0;
    }
    if (strcmp(cmd, "pause") == 0) { s_paused = 1; return 0; }
    if (strcmp(cmd, "resume") == 0) { s_paused = 0; return 0; }
    if (strcmp(cmd, "quit") == 0) { s_running = 0; return 1; }
    return 0;
}

/* waits in real time until virtual time reaches target (UINT64_MAX = wait for a command) */
static void paced_wait_until(uint64_t target)
{
    uint64_t rbase = real_ms(), vbase = s_now, lastFrame = 0u;
    char line[512];
    while (s_running) {
        uint64_t r = real_ms(), v;
        while (read_command(line, sizeof line)) {
            uint64_t vnow = s_paused ? s_now : vbase + (uint64_t)((double)(r - rbase) * 1e6 * s_pace);
            if (vnow > target) vnow = target;
            advance_to(vnow);
            if (apply_command(line)) return;
            rbase = real_ms();
            vbase = s_now;
        }
        if (s_paused) { sleep_ms(10u); rbase = real_ms(); vbase = s_now; continue; }
        v = vbase + (uint64_t)((double)(r - rbase) * 1e6 * s_pace);
        if (r - lastFrame >= 100u) {
            lastFrame = r;
            Vmcu_Emitf("{\"type\":\"time\",\"t\":%llu}", (unsigned long long)(v < target ? v : target));
        }
        if (v >= target) { advance_to(target); return; }
        sleep_ms(5u);
    }
}

void Vmcu_Start(int argc, char **argv)
{
    int i;
    s_events = 0;
    s_pace = 0.0;
    s_maxNs = 0u;
    s_paused = 0;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--events") == 0) s_events = 1;
        else if (strcmp(argv[i], "--pace") == 0 && i + 1 < argc) s_pace = atof(argv[++i]);
        else if (strcmp(argv[i], "--max-ms") == 0 && i + 1 < argc) s_maxNs = (uint64_t)atof(argv[++i]) * 1000000ull;
    }
    Vmcu_Reset();
    s_running = 1;
    if (s_events) {
        VmcuF_EmitMeta();
        emit_clock();
        Vmcu_PinsChanged();
    }
}

int Vmcu_Running(void) { return s_running; }

void Vmcu_WaitForInterrupt(void)
{
    uint64_t next;
    if (any_pending()) { dispatch(); return; }
    next = VmcuF_NextEvent();
    if (s_maxNs != 0u && next > s_maxNs) next = s_maxNs;
    if (s_pace > 0.0) {
        paced_wait_until(next);
    } else {
        if (next == UINT64_MAX) { s_running = 0; return; }
        advance_to(next);
    }
    if (s_maxNs != 0u && s_now >= s_maxNs) s_running = 0;
    dispatch();
}

int Vmcu_Finish(void)
{
    Vmcu_Emitf("{\"type\":\"end\",\"t\":%llu,\"warnings\":%lu}", (unsigned long long)s_now, (unsigned long)s_warnCount);
    return 0;
}
```

`vmcu/aurix/regs.h`:

```c id=t1-vmcu-aurix-regs-h create=vmcu/aurix/regs.h
/* aurix/regs.h - AURIX TC3xx-style register model (simplified).
 * Register and field NAMES and the PCx/OMR/STM encodings follow the TC3xx User Manual.
 * Items marked "lab layout" use the lab's own bit positions. Addresses are not real. */
#ifndef VMCU_AURIX_REGS_H
#define VMCU_AURIX_REGS_H

#include <stdint.h>

#define VMCU_FLAVOR_NAME "aurix"

/* ---------------- PORT module: P00, P02, P10, P11, P13, P14, P15, P20, P21, P22, P23, P33 (16 pins each) ---------------- */
typedef struct {
    volatile uint32_t OUT;      /* output latch, bits 0..15 */
    volatile uint32_t OMR;      /* output modification: bits 0..15 PSx (set), 16..31 PCLx (clear); both = toggle; reads 0 */
    volatile uint32_t IOCR[4];  /* IOCR0, IOCR4, IOCR8, IOCR12: 5-bit PCx code per pin */
    volatile uint32_t IN;       /* pad levels, read-only */
} Vmcu_PortRegs;

#define VMCU_NUM_PORTS 12u
extern Vmcu_PortRegs Vmcu_AurixPorts[VMCU_NUM_PORTS];
extern const uint8_t Vmcu_AurixPortNumbers[VMCU_NUM_PORTS];
Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber);   /* NULL if the port is not modelled */

#define P00 (&Vmcu_AurixPorts[0])
#define P02 (&Vmcu_AurixPorts[1])
#define P10 (&Vmcu_AurixPorts[2])
#define P11 (&Vmcu_AurixPorts[3])
#define P13 (&Vmcu_AurixPorts[4])
#define P14 (&Vmcu_AurixPorts[5])
#define P15 (&Vmcu_AurixPorts[6])
#define P20 (&Vmcu_AurixPorts[7])
#define P21 (&Vmcu_AurixPorts[8])
#define P22 (&Vmcu_AurixPorts[9])
#define P23 (&Vmcu_AurixPorts[10])
#define P33 (&Vmcu_AurixPorts[11])

/* lab pin ID = port number * 16 + pin, e.g. P00.5 = 5, P33.4 = 532 */
#define VMCU_PIN_ID(port, pin)  ((uint16_t)((port) * 16u + (pin)))
#define VMCU_PIN_PORT(id)       ((uint8_t)((id) / 16u))
#define VMCU_PIN_INDEX(id)      ((uint8_t)((id) % 16u))

#define PORT_OMR_PS(pin)        (1u << (pin))
#define PORT_OMR_PCL(pin)       (1u << ((pin) + 16u))
#define PORT_IOCR_INDEX(pin)    ((pin) >> 2)                     /* IOCR[0] = IOCR0 holds pins 0..3 */
#define PORT_IOCR_PC_SHIFT(pin) (3u + 8u * ((pin) & 3u))         /* PCx in bits [7:3], [15:11], [23:19], [31:27] */
#define PORT_IOCR_PC_MASK(pin)  (0x1Fu << PORT_IOCR_PC_SHIFT(pin))

/* PCx codes (TC3xx User Manual, Ports chapter) */
#define PORT_PC_INPUT_NOPULL    0x00u
#define PORT_PC_INPUT_PULLDOWN  0x01u
#define PORT_PC_INPUT_PULLUP    0x02u
#define PORT_PC_OUTPUT          0x10u   /* output, push-pull; | ALT number (0 = GPIO) */
#define PORT_PC_OPENDRAIN       0x08u   /* add to an output code for open-drain */
#define PORT_PC_ALT_MASK        0x07u

/* ---------------- STM0, STM1: system timers ---------------- */
typedef struct {
    volatile uint32_t TIM0;     /* free-running counter, low 32 bits, read-only */
    volatile uint32_t CMP[2];   /* CMP0, CMP1 */
    volatile uint32_t CMCON;    /* compare match control */
    volatile uint32_t ICR;      /* interrupt control */
    volatile uint32_t ISCR;     /* interrupt set/clear, reads 0 */
} Vmcu_StmRegs;

extern Vmcu_StmRegs Vmcu_AurixStm[2];
#define STM0 (&Vmcu_AurixStm[0])
#define STM1 (&Vmcu_AurixStm[1])

#define STM_CMCON_MSIZE_SHIFT(x)  (16u * (x))          /* MSIZE0 [4:0], MSIZE1 [20:16] */
#define STM_CMCON_MSTART_SHIFT(x) (16u * (x) + 8u)     /* MSTART0 [12:8], MSTART1 [28:24] */
#define STM_CMCON_FIELD_MASK      0x1Fu
#define STM_ICR_CMPEN(x)          (1u << (4u * (x)))       /* CMP0EN bit 0, CMP1EN bit 4 */
#define STM_ICR_CMPIR(x)          (1u << (4u * (x) + 1u))  /* CMP0IR bit 1, CMP1IR bit 5 (status) */
#define STM_ISCR_CMPIRR(x)        (1u << (2u * (x)))       /* clear CMPxIR */
#define STM_ISCR_CMPIRS(x)        (1u << (2u * (x) + 1u))  /* set CMPxIR */

/* ---------------- SRC: service request control for the STM compares ---------------- */
typedef struct {
    volatile uint32_t STMSR[2][2];   /* [stm][compare]: SRC_STM0SR0, SRC_STM0SR1, SRC_STM1SR0, SRC_STM1SR1 */
} Vmcu_SrcRegs;
extern Vmcu_SrcRegs Vmcu_AurixSrc;
#define SRC (&Vmcu_AurixSrc)
#define SRC_SRE (1u << 10)            /* service request enable */

/* ---------------- SCU clock control (lab layout for bit positions) ---------------- */
typedef struct {
    volatile uint32_t OSCCON;      /* fixed 20 MHz crystal, read-only in the lab */
    volatile uint32_t SYSPLLCON0;  /* NDIV, PLLPWD, PDIV */
    volatile uint32_t SYSPLLCON1;  /* K2DIV */
    volatile uint32_t SYSPLLSTAT;  /* PLOCK, read-only */
    volatile uint32_t CCUCON0;     /* STMDIV, CLKSEL */
} Vmcu_ScuRegs;
extern Vmcu_ScuRegs Vmcu_AurixScu;
#define SCU (&Vmcu_AurixScu)

#define SCU_SYSPLLCON0_NDIV_SHIFT   9u    /* lab layout: NDIV [15:9] */
#define SCU_SYSPLLCON0_NDIV_MASK    0x7Fu
#define SCU_SYSPLLCON0_PLLPWD       (1u << 16)   /* lab layout: 1 = PLL powered */
#define SCU_SYSPLLCON0_PDIV_SHIFT   24u   /* lab layout: PDIV [26:24] */
#define SCU_SYSPLLCON0_PDIV_MASK    0x7u
#define SCU_SYSPLLCON1_K2DIV_SHIFT  0u    /* lab layout: K2DIV [2:0] */
#define SCU_SYSPLLCON1_K2DIV_MASK   0x7u
#define SCU_SYSPLLSTAT_PLOCK        (1u << 2)    /* lab layout */
#define SCU_CCUCON0_STMDIV_SHIFT    0u    /* lab layout: STMDIV [3:0], 1..15 */
#define SCU_CCUCON0_STMDIV_MASK     0xFu
#define SCU_CCUCON0_CLKSEL_SHIFT    28u   /* lab layout: CLKSEL [29:28]: 0 = back-up 100 MHz, 1 = PLL0 */
#define SCU_CCUCON0_CLKSEL_MASK     0x3u

#define VMCU_FOSC_HZ        20000000u
#define VMCU_BACKUP_HZ      100000000u
#define VMCU_PLL_LOCK_NS    50000u
#define VMCU_VCO_MIN_HZ     400000000u
#define VMCU_VCO_MAX_HZ     800000000u

/* ---------------- interrupt sources ---------------- */
typedef enum {
    IRQ_STM0_SR0 = 0,  /* STM0 compare 0 */
    IRQ_STM0_SR1,      /* STM0 compare 1 */
    IRQ_STM1_SR0,
    IRQ_STM1_SR1,
    IRQ_COUNT
} Irq_SourceType;

#endif /* VMCU_AURIX_REGS_H */
```

`vmcu/aurix/aurix.c`:

```c id=t1-vmcu-aurix-aurix-c create=vmcu/aurix/aurix.c
/* aurix/aurix.c - behaviour of the AURIX TC3xx-style peripherals */
#include "../vmcu.h"
#include <string.h>
#include <stdio.h>
#include <stddef.h>

Vmcu_PortRegs Vmcu_AurixPorts[VMCU_NUM_PORTS];
const uint8_t Vmcu_AurixPortNumbers[VMCU_NUM_PORTS] = { 0u, 2u, 10u, 11u, 13u, 14u, 15u, 20u, 21u, 22u, 23u, 33u };
Vmcu_StmRegs Vmcu_AurixStm[2];
Vmcu_SrcRegs Vmcu_AurixSrc;
Vmcu_ScuRegs Vmcu_AurixScu;

typedef struct {
    uint64_t tickBase;   /* 64-bit count at timeBase */
    uint64_t timeBase;
    uint64_t match[2];   /* absolute time of the next compare match, UINT64_MAX if none */
} StmState;

static StmState s_stm[2];
static uint64_t s_lockAt;        /* PLL lock time, UINT64_MAX if not locking */
static uint32_t s_sysHz;         /* effective fSOURCE */
static uint32_t s_stmHz;         /* effective fSTM */

Vmcu_PortRegs *Vmcu_AurixPort(uint8_t portNumber)
{
    unsigned i;
    for (i = 0u; i < VMCU_NUM_PORTS; i++) if (Vmcu_AurixPortNumbers[i] == portNumber) return &Vmcu_AurixPorts[i];
    return NULL;
}

/* ---------------------------------------------------------------- clocks */
static uint32_t pll_hz(void)
{
    uint32_t c0 = SCU->SYSPLLCON0, c1 = SCU->SYSPLLCON1;
    uint32_t ndiv = (c0 >> SCU_SYSPLLCON0_NDIV_SHIFT) & SCU_SYSPLLCON0_NDIV_MASK;
    uint32_t pdiv = (c0 >> SCU_SYSPLLCON0_PDIV_SHIFT) & SCU_SYSPLLCON0_PDIV_MASK;
    uint32_t k2 = (c1 >> SCU_SYSPLLCON1_K2DIV_SHIFT) & SCU_SYSPLLCON1_K2DIV_MASK;
    return (uint32_t)((uint64_t)VMCU_FOSC_HZ * (ndiv + 1u) / ((pdiv + 1u) * (k2 + 1u)));
}

static uint64_t vco_hz(void)
{
    uint32_t c0 = SCU->SYSPLLCON0;
    uint32_t ndiv = (c0 >> SCU_SYSPLLCON0_NDIV_SHIFT) & SCU_SYSPLLCON0_NDIV_MASK;
    uint32_t pdiv = (c0 >> SCU_SYSPLLCON0_PDIV_SHIFT) & SCU_SYSPLLCON0_PDIV_MASK;
    return (uint64_t)VMCU_FOSC_HZ * (ndiv + 1u) / (pdiv + 1u);
}

static uint64_t stm_count(int x, uint64_t t)
{
    return s_stm[x].tickBase + Vmcu_NsToTicks(t - s_stm[x].timeBase, s_stmHz);
}

static void stm_schedule(int x);

static void update_clocks(void)
{
    uint64_t now = Vmcu_Now();
    uint32_t clksel = (SCU->CCUCON0 >> SCU_CCUCON0_CLKSEL_SHIFT) & SCU_CCUCON0_CLKSEL_MASK;
    uint32_t stmdiv = (SCU->CCUCON0 >> SCU_CCUCON0_STMDIV_SHIFT) & SCU_CCUCON0_STMDIV_MASK;
    uint32_t sys = VMCU_BACKUP_HZ, stm;
    int x;
    if (clksel == 1u) {
        if (SCU->SYSPLLSTAT & SCU_SYSPLLSTAT_PLOCK) sys = pll_hz();
        else Vmcu_Warn("CCUCON0.CLKSEL selects PLL0 but SYSPLLSTAT.PLOCK = 0: clock stays on the back-up clock");
    } else if (clksel != 0u) {
        Vmcu_Warn("CCUCON0.CLKSEL = %u is not modelled (0 = back-up, 1 = PLL0)", clksel);
    }
    if (stmdiv == 0u) Vmcu_Warn("CCUCON0.STMDIV = 0 stops the STM clock");
    stm = stmdiv ? sys / stmdiv : 0u;
    if (stm != s_stmHz) {
        for (x = 0; x < 2; x++) {
            s_stm[x].tickBase = s_stmHz ? stm_count(x, now) : s_stm[x].tickBase;
            s_stm[x].timeBase = now;
        }
        s_stmHz = stm;
        for (x = 0; x < 2; x++) stm_schedule(x);
    }
    s_sysHz = sys;
}

uint32_t VmcuF_SysClockHz(void) { return s_sysHz; }
uint32_t VmcuF_TimerClockHz(void) { return s_stmHz; }
int      VmcuF_PllLocked(void) { return (SCU->SYSPLLSTAT & SCU_SYSPLLSTAT_PLOCK) != 0u; }

/* ---------------------------------------------------------------- STM */
static void stm_schedule_one(int x, int c)
{
    uint32_t cmcon = Vmcu_AurixStm[x].CMCON;
    uint32_t msize = (cmcon >> STM_CMCON_MSIZE_SHIFT(c)) & STM_CMCON_FIELD_MASK;
    uint32_t mstart = (cmcon >> STM_CMCON_MSTART_SHIFT(c)) & STM_CMCON_FIELD_MASK;
    uint64_t now = Vmcu_Now(), cnt, delta;
    s_stm[x].match[c] = UINT64_MAX;
    if (msize != 31u || mstart != 0u || s_stmHz == 0u) return;
    cnt = stm_count(x, now);
    delta = (uint64_t)((Vmcu_AurixStm[x].CMP[c] - (uint32_t)cnt) & 0xFFFFFFFFu);
    if (delta == 0u) delta = 0x100000000ull;
    s_stm[x].match[c] = s_stm[x].timeBase + Vmcu_TicksToNs(cnt + delta - s_stm[x].tickBase, s_stmHz);
}

static void stm_schedule(int x)
{
    stm_schedule_one(x, 0);
    stm_schedule_one(x, 1);
}

static void stm_check_cmcon(int x)
{
    int c;
    for (c = 0; c < 2; c++) {
        uint32_t cmcon = Vmcu_AurixStm[x].CMCON;
        uint32_t msize = (cmcon >> STM_CMCON_MSIZE_SHIFT(c)) & STM_CMCON_FIELD_MASK;
        uint32_t mstart = (cmcon >> STM_CMCON_MSTART_SHIFT(c)) & STM_CMCON_FIELD_MASK;
        if ((Vmcu_AurixStm[x].ICR & STM_ICR_CMPEN(c)) && (msize != 31u || mstart != 0u))
            Vmcu_Warn("STM%d compare %d enabled with CMCON MSIZE%d=%u MSTART%d=%u: the lab models only MSIZE=31, MSTART=0, so it never matches",
                      x, c, c, msize, c, mstart);
    }
}

/* ---------------------------------------------------------------- reset */
void VmcuF_Reset(void)
{
    memset(Vmcu_AurixPorts, 0, sizeof Vmcu_AurixPorts);
    memset(Vmcu_AurixStm, 0, sizeof Vmcu_AurixStm);
    memset(&Vmcu_AurixSrc, 0, sizeof Vmcu_AurixSrc);
    memset(&Vmcu_AurixScu, 0, sizeof Vmcu_AurixScu);
    memset(s_stm, 0, sizeof s_stm);
    SCU->OSCCON = VMCU_FOSC_HZ / 1000000u;     /* shows 20 (MHz) */
    SCU->CCUCON0 = 1u << SCU_CCUCON0_STMDIV_SHIFT;
    s_lockAt = UINT64_MAX;
    s_stmHz = 0u;
    s_sysHz = VMCU_BACKUP_HZ;
    s_stm[0].match[0] = s_stm[0].match[1] = s_stm[1].match[0] = s_stm[1].match[1] = UINT64_MAX;
    update_clocks();
}

/* ---------------------------------------------------------------- pins */
int VmcuF_PinInfo(uint16_t pin, Vmcu_PinCfg *cfg)
{
    Vmcu_PortRegs *p = Vmcu_AurixPort(VMCU_PIN_PORT(pin));
    uint8_t idx = VMCU_PIN_INDEX(pin);
    uint32_t pc;
    if (p == NULL) return 0;
    pc = (p->IOCR[PORT_IOCR_INDEX(idx)] >> PORT_IOCR_PC_SHIFT(idx)) & 0x1Fu;
    memset(cfg, 0, sizeof *cfg);
    cfg->inputEnabled = 1u;
    if (pc & PORT_PC_OUTPUT) {
        cfg->isOutput = 1u;
        cfg->openDrain = (pc & PORT_PC_OPENDRAIN) ? 1u : 0u;
        cfg->mode = (uint8_t)(pc & PORT_PC_ALT_MASK);
        cfg->outLevel = cfg->mode == 0u ? (uint8_t)((p->OUT >> idx) & 1u) : 0u;
    } else {
        cfg->pull = pc == PORT_PC_INPUT_PULLUP ? VMCU_PULL_UP : pc == PORT_PC_INPUT_PULLDOWN ? VMCU_PULL_DOWN : VMCU_PULL_NONE;
    }
    return 1;
}

void VmcuF_PinName(uint16_t pin, char *buf)
{
    sprintf(buf, "P%02u.%u", (unsigned)VMCU_PIN_PORT(pin), (unsigned)VMCU_PIN_INDEX(pin));
}

int VmcuF_PinByName(const char *name)
{
    unsigned port, idx;
    if (sscanf(name, "P%u.%u", &port, &idx) != 2 || idx > 15u || port > 255u || Vmcu_AurixPort((uint8_t)port) == NULL) return -1;
    return (int)VMCU_PIN_ID(port, idx);
}

/* ---------------------------------------------------------------- register reads */
static int port_of(const volatile void *addr, int *pi, size_t *off)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr;
    const volatile uint8_t *base = (const volatile uint8_t *)Vmcu_AurixPorts;
    if (a < base || a >= base + sizeof Vmcu_AurixPorts) return 0;
    *pi = (int)((size_t)(a - base) / sizeof(Vmcu_PortRegs));
    *off = (size_t)(a - base) % sizeof(Vmcu_PortRegs);
    return 1;
}

static int stm_of(const volatile void *addr, int *x, size_t *off)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr;
    const volatile uint8_t *base = (const volatile uint8_t *)Vmcu_AurixStm;
    if (a < base || a >= base + sizeof Vmcu_AurixStm) return 0;
    *x = (int)((size_t)(a - base) / sizeof(Vmcu_StmRegs));
    *off = (size_t)(a - base) % sizeof(Vmcu_StmRegs);
    return 1;
}

uint32_t VmcuF_OnRead(const volatile void *addr, unsigned size)
{
    int pi, x;
    size_t off;
    (void)size;
    if (port_of(addr, &pi, &off)) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[pi];
        if (off == offsetof(Vmcu_PortRegs, IN)) {
            uint32_t v = 0u;
            unsigned i;
            for (i = 0u; i < 16u; i++)
                if (Vmcu_PinLevel(VMCU_PIN_ID(Vmcu_AurixPortNumbers[pi], i))) v |= 1u << i;
            p->IN = v;
        }
        if (off == offsetof(Vmcu_PortRegs, OMR)) return 0u;
    }
    if (stm_of(addr, &x, &off)) {
        if (off == offsetof(Vmcu_StmRegs, TIM0)) Vmcu_AurixStm[x].TIM0 = (uint32_t)stm_count(x, Vmcu_Now());
        if (off == offsetof(Vmcu_StmRegs, ISCR)) return 0u;
    }
    return *(const volatile uint32_t *)addr;
}

/* ---------------------------------------------------------------- register writes */
static void check_pc_codes(uint32_t iocr, int pi, unsigned reg)
{
    unsigned k;
    for (k = 0u; k < 4u; k++) {
        uint32_t pc = (iocr >> (3u + 8u * k)) & 0x1Fu;
        if (pc > PORT_PC_INPUT_PULLUP && pc < PORT_PC_OUTPUT)
            Vmcu_Warn("P%02u.%u: PCx code 0x%02X is not modelled (input codes 0x00-0x02, output codes 0x10-0x1F): treated as input, no pull",
                      (unsigned)Vmcu_AurixPortNumbers[pi], reg * 4u + k, (unsigned)pc);
    }
}

static void pll_restart(void)
{
    uint64_t vco = vco_hz();
    SCU->SYSPLLSTAT &= ~SCU_SYSPLLSTAT_PLOCK;
    s_lockAt = UINT64_MAX;
    if (!(SCU->SYSPLLCON0 & SCU_SYSPLLCON0_PLLPWD)) return;
    if (vco < VMCU_VCO_MIN_HZ || vco > VMCU_VCO_MAX_HZ) {
        Vmcu_Warn("PLL VCO = %lu MHz is outside %u..%u MHz: the PLL will not lock",
                  (unsigned long)(vco / 1000000u), VMCU_VCO_MIN_HZ / 1000000u, VMCU_VCO_MAX_HZ / 1000000u);
        return;
    }
    s_lockAt = Vmcu_Now() + VMCU_PLL_LOCK_NS;
}

void VmcuF_OnWrite(volatile void *addr, unsigned size, uint32_t v)
{
    int pi, x;
    size_t off;
    (void)size;
    if (port_of(addr, &pi, &off)) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[pi];
        if (off == offsetof(Vmcu_PortRegs, OMR)) {
            uint32_t set = v & 0xFFFFu, clr = v >> 16, tog = set & clr;
            p->OUT = ((p->OUT | (set & ~tog)) & ~(clr & ~tog)) ^ tog;
            p->OMR = 0u;
        } else if (off == offsetof(Vmcu_PortRegs, IN)) {
            Vmcu_Warn("write to read-only P%02u_IN ignored", (unsigned)Vmcu_AurixPortNumbers[pi]);
        } else if (off == offsetof(Vmcu_PortRegs, OUT)) {
            p->OUT = v & 0xFFFFu;
        } else {
            *(volatile uint32_t *)addr = v;
            check_pc_codes(v, pi, (unsigned)((off - offsetof(Vmcu_PortRegs, IOCR)) / 4u));
        }
        return;
    }
    if (stm_of(addr, &x, &off)) {
        Vmcu_StmRegs *s = &Vmcu_AurixStm[x];
        if (off == offsetof(Vmcu_StmRegs, TIM0)) {
            Vmcu_Warn("write to read-only STM%d_TIM0 ignored", x);
        } else if (off == offsetof(Vmcu_StmRegs, ISCR)) {
            int c;
            for (c = 0; c < 2; c++) {
                if (v & STM_ISCR_CMPIRR(c)) s->ICR &= ~STM_ICR_CMPIR(c);
                if (v & STM_ISCR_CMPIRS(c)) s->ICR |= STM_ICR_CMPIR(c);
            }
        } else if (off == offsetof(Vmcu_StmRegs, ICR)) {
            s->ICR = (s->ICR & (STM_ICR_CMPIR(0) | STM_ICR_CMPIR(1))) | (v & ~(STM_ICR_CMPIR(0) | STM_ICR_CMPIR(1)));
            stm_check_cmcon(x);
        } else {
            *(volatile uint32_t *)addr = v;
            stm_schedule(x);
            stm_check_cmcon(x);
        }
        return;
    }
    if (addr == &SCU->SYSPLLSTAT || addr == &SCU->OSCCON) {
        Vmcu_Warn("write to read-only SCU register ignored");
        return;
    }
    *(volatile uint32_t *)addr = v;
    if (addr == &SCU->SYSPLLCON0) {
        int wasPll = (SCU->CCUCON0 >> SCU_CCUCON0_CLKSEL_SHIFT & SCU_CCUCON0_CLKSEL_MASK) == 1u;
        pll_restart();
        if (wasPll) Vmcu_Warn("SYSPLLCON0 changed while running on PLL0: the PLL lost lock");
        update_clocks();
    } else if (addr == &SCU->SYSPLLCON1 || addr == &SCU->CCUCON0) {
        update_clocks();
    }
}

/* ---------------------------------------------------------------- events */
uint64_t VmcuF_NextEvent(void)
{
    uint64_t e = s_lockAt;
    int x, c;
    for (x = 0; x < 2; x++)
        for (c = 0; c < 2; c++)
            if (s_stm[x].match[c] < e) e = s_stm[x].match[c];
    return e;
}

void VmcuF_ProcessEvent(uint64_t t)
{
    int x, c;
    if (s_lockAt <= t) {
        s_lockAt = UINT64_MAX;
        SCU->SYSPLLSTAT |= SCU_SYSPLLSTAT_PLOCK;
        update_clocks();
    }
    for (x = 0; x < 2; x++) {
        for (c = 0; c < 2; c++) {
            if (s_stm[x].match[c] > t) continue;
            Vmcu_AurixStm[x].ICR |= STM_ICR_CMPIR(c);
            if ((Vmcu_AurixStm[x].ICR & STM_ICR_CMPEN(c)) && (SRC->STMSR[x][c] & SRC_SRE))
                Vmcu_RequestIrq((Irq_SourceType)(x * 2 + c));
            stm_schedule_one(x, c);   /* TIM0 == CMP now, so the next match is one full wrap later */
        }
    }
}
```

`vmcu/aurix/meta.c`:

```c id=t1-vmcu-aurix-meta-c create=vmcu/aurix/meta.c
/* aurix/meta.c - register names and bit fields for the dashboard */
#include "../vmcu.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stddef.h>

static const char *const s_portRegs[] = { "OUT", "OMR", "IOCR0", "IOCR4", "IOCR8", "IOCR12", "IN" };
static const char *const s_stmRegs[] = { "TIM0", "CMP0", "CMP1", "CMCON", "ICR", "ISCR" };
static const char *const s_scuRegs[] = { "OSCCON", "SYSPLLCON0", "SYSPLLCON1", "SYSPLLSTAT", "CCUCON0" };

int VmcuF_Describe(const volatile void *addr, char *periph, char *name)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr;
    const volatile uint8_t *b;
    b = (const volatile uint8_t *)Vmcu_AurixPorts;
    if (a >= b && a < b + sizeof Vmcu_AurixPorts && ((size_t)(a - b) % 4u) == 0u) {
        size_t i = (size_t)(a - b) / sizeof(Vmcu_PortRegs), r = ((size_t)(a - b) % sizeof(Vmcu_PortRegs)) / 4u;
        sprintf(periph, "P%02u", (unsigned)Vmcu_AurixPortNumbers[i]);
        strcpy(name, s_portRegs[r]);
        return 1;
    }
    b = (const volatile uint8_t *)Vmcu_AurixStm;
    if (a >= b && a < b + sizeof Vmcu_AurixStm && ((size_t)(a - b) % 4u) == 0u) {
        size_t i = (size_t)(a - b) / sizeof(Vmcu_StmRegs), r = ((size_t)(a - b) % sizeof(Vmcu_StmRegs)) / 4u;
        sprintf(periph, "STM%u", (unsigned)i);
        strcpy(name, s_stmRegs[r]);
        return 1;
    }
    b = (const volatile uint8_t *)&Vmcu_AurixSrc;
    if (a >= b && a < b + sizeof Vmcu_AurixSrc && ((size_t)(a - b) % 4u) == 0u) {
        size_t r = (size_t)(a - b) / 4u;
        strcpy(periph, "SRC");
        sprintf(name, "STM%uSR%u", (unsigned)(r / 2u), (unsigned)(r % 2u));
        return 1;
    }
    b = (const volatile uint8_t *)&Vmcu_AurixScu;
    if (a >= b && a < b + sizeof Vmcu_AurixScu && ((size_t)(a - b) % 4u) == 0u) {
        strcpy(periph, "SCU");
        strcpy(name, s_scuRegs[(size_t)(a - b) / 4u]);
        return 1;
    }
    return 0;
}

static char s_buf[65536];
static size_t s_len;

static void put(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    s_len += (size_t)vsnprintf(s_buf + s_len, sizeof s_buf - s_len, fmt, ap);
    va_end(ap);
}

static void reg(const char *name, uint32_t value, const char *fields)
{
    put("{\"name\":\"%s\",\"value\":%lu,\"fields\":[%s]},", name, (unsigned long)value, fields);
}

static void end_list(void)
{
    if (s_len > 0u && s_buf[s_len - 1u] == ',') s_len--;
}

void VmcuF_EmitMeta(void)
{
    unsigned i, k;
    char f[1024];
    uint16_t pin;
    s_len = 0u;
    put("{\"type\":\"meta\",\"flavor\":\"aurix\",\"periphs\":[");
    for (i = 0u; i < VMCU_NUM_PORTS; i++) {
        Vmcu_PortRegs *p = &Vmcu_AurixPorts[i];
        size_t n = 0u;
        put("{\"name\":\"P%02u\",\"regs\":[", (unsigned)Vmcu_AurixPortNumbers[i]);
        for (k = 0u; k < 16u; k++) n += (size_t)sprintf(f + n, "%s[\"P%u\",%u,1]", k ? "," : "", k, k);
        reg("OUT", p->OUT, f);
        reg("OMR", 0u, "[\"PS0-15\",0,16],[\"PCL0-15\",16,16]");
        for (k = 0u; k < 4u; k++) {
            char nm[8];
            sprintf(f, "[\"PC%u\",3,5],[\"PC%u\",11,5],[\"PC%u\",19,5],[\"PC%u\",27,5]", 4u * k, 4u * k + 1u, 4u * k + 2u, 4u * k + 3u);
            sprintf(nm, "IOCR%u", 4u * k);
            reg(nm, p->IOCR[k], f);
        }
        n = 0u;
        for (k = 0u; k < 16u; k++) n += (size_t)sprintf(f + n, "%s[\"P%u\",%u,1]", k ? "," : "", k, k);
        reg("IN", p->IN, f);
        end_list();
        put("]},");
    }
    for (i = 0u; i < 2u; i++) {
        Vmcu_StmRegs *s = &Vmcu_AurixStm[i];
        put("{\"name\":\"STM%u\",\"regs\":[", i);
        reg("TIM0", s->TIM0, "");
        reg("CMP0", s->CMP[0], "");
        reg("CMP1", s->CMP[1], "");
        reg("CMCON", s->CMCON, "[\"MSIZE0\",0,5],[\"MSTART0\",8,5],[\"MSIZE1\",16,5],[\"MSTART1\",24,5]");
        reg("ICR", s->ICR, "[\"CMP0EN\",0,1],[\"CMP0IR\",1,1],[\"CMP1EN\",4,1],[\"CMP1IR\",5,1]");
        reg("ISCR", 0u, "[\"CMP0IRR\",0,1],[\"CMP0IRS\",1,1],[\"CMP1IRR\",2,1],[\"CMP1IRS\",3,1]");
        end_list();
        put("]},");
    }
    put("{\"name\":\"SRC\",\"regs\":[");
    for (i = 0u; i < 4u; i++) {
        char nm[16];
        sprintf(nm, "STM%uSR%u", i / 2u, i % 2u);
        reg(nm, SRC->STMSR[i / 2u][i % 2u], "[\"SRE\",10,1]");
    }
    end_list();
    put("]},{\"name\":\"SCU\",\"regs\":[");
    reg("OSCCON", SCU->OSCCON, "");
    reg("SYSPLLCON0", SCU->SYSPLLCON0, "[\"NDIV\",9,7],[\"PLLPWD\",16,1],[\"PDIV\",24,3]");
    reg("SYSPLLCON1", SCU->SYSPLLCON1, "[\"K2DIV\",0,3]");
    reg("SYSPLLSTAT", SCU->SYSPLLSTAT, "[\"PLOCK\",2,1]");
    reg("CCUCON0", SCU->CCUCON0, "[\"STMDIV\",0,4],[\"CLKSEL\",28,2]");
    end_list();
    put("]}],\"pins\":[");
    for (pin = 0u; pin < 1024u; pin++) {
        Vmcu_PinCfg c;
        char nm[16];
        if (!VmcuF_PinInfo(pin, &c)) continue;
        VmcuF_PinName(pin, nm);
        put("\"%s\",", nm);
    }
    end_list();
    put("],\"board\":[");
    for (i = 0u; i < Vmcu_BoardCount(); i++) {
        const Vmcu_BoardItem *bi = &Vmcu_BoardItems()[i];
        char nm[16];
        VmcuF_PinName(bi->pin, nm);
        put("{\"name\":\"%s\",\"pin\":\"%s\",\"kind\":\"%s\",\"arg\":%u,\"closed\":%u},", bi->name, nm,
            bi->kind == VMCU_BOARD_LED ? "led" : "switch", bi->arg, bi->closedAtReset);
    }
    end_list();
    put("],\"irqs\":[\"STM0_SR0\",\"STM0_SR1\",\"STM1_SR0\",\"STM1_SR1\"],\"sysHz\":%lu,\"timerHz\":%lu}",
        (unsigned long)VmcuF_SysClockHz(), (unsigned long)VmcuF_TimerClockHz());
    Vmcu_Emitf("%s", s_buf);
}
```

Apply:

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t1-vmcu-vmcu-h t1-vmcu-vmcu-c t1-vmcu-aurix-regs-h t1-vmcu-aurix-aurix-c \
  t1-vmcu-aurix-meta-c
```

- [ ] **Step 4: Run the tests to see them pass**

```bash
clang -std=c99 -Wall -Wextra -Werror -D_CRT_SECURE_NO_WARNINGS -DVMCU_AURIX -Ivmcu -Imcal/include -Idet -Itests vmcu/vmcu.c vmcu/aurix/aurix.c vmcu/aurix/meta.c det/Det.c tests/test_main.c tests/test_vmcu_aurix.c build/suites_vmcu.c -o build/t_aurix.exe && ./build/t_aurix.exe
```

Expected: 18 `PASS  [0] Vmcu ...` lines, then `Step 0 · Vmcu: 18/18 passed` and `RESULT: 18/18 passed`; no compiler warnings.

- [ ] **Step 5: Commit**

```bash
cd D:/Embedded/AUTOSAR/06_mcal_lab
rtk git add .gitignore mcal/include/Std_Types.h det tests/tlib.h tests/test_main.c tests/test_vmcu_aurix.c vmcu
rtk git commit -m "feat(mcal-lab): MCU ao (thoi gian, truy cap thanh ghi, ngat, chan) va mo hinh AURIX" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 2: SPC58 register model

**Files:**
- Create: `tests/test_vmcu_spc58.c`, `vmcu/spc58/regs.h`, `vmcu/spc58/spc58.c`, `vmcu/spc58/meta.c`

**Interfaces:**
- Consumes: Task 1's core and flavour interface (`VmcuF_*`), `tlib.h`, `build/suites_vmcu.c`.
- Produces: `spc58/regs.h`: `SIUL2` (`MSCR[128]`, `GPDO[128]`, `GPDI[128]` bytes) and `SIUL2_MSCR_*`, `PIT` (`MCR`, `CH[4].LDVAL/CVAL/TCTRL/TFLG`) and `PIT_*`, `INTC->PSR[4]`, `PLLDIG` (`PLL0DV`, `PLL0SR`) and `PLLDIG_*`, `MC_ME` (`GS`, `MCTL`, `DRUN_MC`) and `MC_ME_*`, `MC_CGM->SC_DC0` and `MC_CGM_DC_*`, `VMCU_PLL_LOCK_NS`, `VMCU_MTRANS_NS`, `VMCU_PIN_ID/PORT/INDEX` (port A = 0), `Irq_SourceType` (`IRQ_PIT_CH0`..`IRQ_PIT_CH3`).

- [ ] **Step 1: Write the failing SPC58 model tests**

`tests/test_vmcu_spc58.c`:

```c id=t2-tests-test-vmcu-spc58-c create=tests/test_vmcu_spc58.c
/* test_vmcu_spc58.c - step 0: the SPC58 register model itself (no MCAL code involved) */
#include "tlib.h"

#define PIN_LED    VMCU_PIN_ID(0u, 5u)   /* PA5 */
#define PIN_OD     VMCU_PIN_ID(0u, 6u)   /* PA6 */
#define PIN_SWITCH VMCU_PIN_ID(0u, 7u)   /* PA7 */

static const Vmcu_BoardItem s_board[] = {
    { PIN_LED,    VMCU_BOARD_LED,    1u, 0u, "LockLed" },
    { PIN_SWITCH, VMCU_BOARD_SWITCH, 0u, 0u, "DoorSwitch" },
};

static void setup(void)
{
    Vmcu_SetBoard(s_board, 2u);
    Vmcu_Reset();
}

static void gpdo_drives_output_and_led(void)
{
    VMCU_WRITE32(SIUL2->MSCR[PIN_LED], SIUL2_MSCR_OBE);
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 0);
    VMCU_WRITE8(SIUL2->GPDO[PIN_LED], 1u);
    EXPECT_EQ(Vmcu_PinState(PIN_LED), 1);
    EXPECT_EQ(Vmcu_LedOn(PIN_LED), 1);
}

static void gpdi_needs_ibe(void)
{
    VMCU_WRITE32(SIUL2->MSCR[PIN_SWITCH], SIUL2_MSCR_PUE | SIUL2_MSCR_PUS);
    EXPECT_EQ(VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]), 0u);   /* pad is high, but the input buffer is off */
    VMCU_WRITE32(SIUL2->MSCR[PIN_SWITCH], SIUL2_MSCR_IBE | SIUL2_MSCR_PUE | SIUL2_MSCR_PUS);
    EXPECT_EQ(VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]), 1u);
    Vmcu_SetSwitch(PIN_SWITCH, 1);
    EXPECT_EQ(VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]), 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void pull_down_reads_low(void)
{
    VMCU_WRITE32(SIUL2->MSCR[8], SIUL2_MSCR_IBE | SIUL2_MSCR_PUE);
    EXPECT_EQ(Vmcu_PinState(8u), 0);
}

static void floating_switch_pin_warns_once(void)
{
    VMCU_WRITE32(SIUL2->MSCR[PIN_SWITCH], SIUL2_MSCR_IBE);
    (void)VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]);
    (void)VMCU_READ8(SIUL2->GPDI[PIN_SWITCH]);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static void open_drain_drives_low_or_releases(void)
{
    VMCU_WRITE32(SIUL2->MSCR[PIN_OD], SIUL2_MSCR_OBE | SIUL2_MSCR_ODE | SIUL2_MSCR_PUE | SIUL2_MSCR_PUS);
    EXPECT_EQ(Vmcu_PinState(PIN_OD), 0);
    VMCU_WRITE8(SIUL2->GPDO[PIN_OD], 1u);
    EXPECT_EQ(Vmcu_PinState(PIN_OD), 1);   /* released, the pull-up wins */
}

static void alternate_function_ignores_gpdo(void)
{
    VMCU_WRITE32(SIUL2->MSCR[17], SIUL2_MSCR_OBE | 1u);
    VMCU_WRITE8(SIUL2->GPDO[17], 1u);
    EXPECT_EQ(Vmcu_PinState(17u), 0);
}

static void read_only_writes_are_ignored(void)
{
    VMCU_WRITE8(SIUL2->GPDI[3], 1u);
    VMCU_WRITE32(PIT->CH[0].CVAL, 5u);
    VMCU_WRITE32(PLLDIG->PLL0SR, PLLDIG_PLL0SR_LOCK);
    EXPECT_EQ(Vmcu_WarnCount(), 3u);
    EXPECT_EQ(PLLDIG->PLL0SR, 0u);
}

static void reset_clock_is_irc_16mhz(void)
{
    EXPECT_EQ(Vmcu_SysClockHz(), 16000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 16000000u);
    EXPECT_EQ(PIT->MCR, PIT_MCR_MDIS);
}

static void pll_locks_after_50us(void)
{
    VMCU_WRITE32(PLLDIG->PLL0DV, (1u << PLLDIG_PLL0DV_PREDIV_SHIFT) | (16u << PLLDIG_PLL0DV_MFD_SHIFT) |
                                 (4u << PLLDIG_PLL0DV_RFDPHI_SHIFT));   /* VCO 640 MHz, PHI 160 MHz */
    EXPECT_EQ(VMCU_READ32(PLLDIG->PLL0SR) & PLLDIG_PLL0SR_LOCK, 0u);
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    EXPECT_EQ(VMCU_READ32(PLLDIG->PLL0SR) & PLLDIG_PLL0SR_LOCK, PLLDIG_PLL0SR_LOCK);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void pll_out_of_range_never_locks(void)
{
    VMCU_WRITE32(PLLDIG->PLL0DV, (1u << PLLDIG_PLL0DV_PREDIV_SHIFT) | (10u << PLLDIG_PLL0DV_MFD_SHIFT) |
                                 (4u << PLLDIG_PLL0DV_RFDPHI_SHIFT));   /* VCO 400 MHz */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(PLLDIG->PLL0SR & PLLDIG_PLL0SR_LOCK, 0u);
}

static void mode_change(uint32_t key1, uint32_t key2)
{
    VMCU_WRITE32(MC_ME->MCTL, (MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT) | key1);
    VMCU_WRITE32(MC_ME->MCTL, (MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT) | key2);
}

static void mode_change_switches_to_pll(void)
{
    VMCU_WRITE32(PLLDIG->PLL0DV, (1u << PLLDIG_PLL0DV_PREDIV_SHIFT) | (16u << PLLDIG_PLL0DV_MFD_SHIFT) |
                                 (4u << PLLDIG_PLL0DV_RFDPHI_SHIFT));
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    VMCU_WRITE32(MC_CGM->SC_DC0, MC_CGM_DC_DE | (3u << MC_CGM_DC_DIV_SHIFT));
    EXPECT_EQ(Vmcu_TimerClockHz(), 4000000u);
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    mode_change(MC_ME_MCTL_KEY, MC_ME_MCTL_INVKEY);
    EXPECT_EQ(VMCU_READ32(MC_ME->GS) & MC_ME_GS_S_MTRANS, MC_ME_GS_S_MTRANS);
    Vmcu_RunFor(VMCU_MTRANS_NS);
    EXPECT_EQ(VMCU_READ32(MC_ME->GS) & (MC_ME_GS_S_MTRANS | MC_ME_GS_S_SYSCLK_MASK), MC_ME_SYSCLK_PLL_PHI);
    EXPECT_EQ(Vmcu_SysClockHz(), 160000000u);
    EXPECT_EQ(Vmcu_TimerClockHz(), 40000000u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void wrong_key_changes_nothing(void)
{
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    mode_change(MC_ME_MCTL_KEY, MC_ME_MCTL_KEY);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_EQ(MC_ME->GS & MC_ME_GS_S_MTRANS, 0u);
    Vmcu_RunFor(VMCU_MTRANS_NS);
    EXPECT_EQ(Vmcu_SysClockHz(), 16000000u);
}

static void pll_selected_unlocked_stays_on_irc(void)
{
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    mode_change(MC_ME_MCTL_KEY, MC_ME_MCTL_INVKEY);
    Vmcu_RunFor(VMCU_MTRANS_NS);
    EXPECT_EQ(Vmcu_SysClockHz(), 16000000u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
}

static uint64_t s_isrAt[4];
static int s_isrCount;
static void pit0_isr(void)
{
    if (s_isrCount < 4) s_isrAt[s_isrCount] = Vmcu_Now();
    s_isrCount++;
    VMCU_WRITE32(PIT->CH[0].TFLG, PIT_TFLG_TIF);
}

static void pit_start(uint32_t ldval)
{
    VMCU_WRITE32(PIT->MCR, 0u);
    VMCU_WRITE32(INTC->PSR[0], 1u);
    VMCU_WRITE32(PIT->CH[0].LDVAL, ldval);
    VMCU_WRITE32(PIT->CH[0].TCTRL, PIT_TCTRL_TEN | PIT_TCTRL_TIE);   /* 4th access: t = 40 ns */
}

static void pit_period_is_ldval_plus_one_and_reloads(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_PIT_CH0, pit0_isr);
    pit_start(159u);                       /* 160 ticks at 16 MHz = 10 us */
    Vmcu_RunFor(25000u);
    EXPECT_EQ(s_isrCount, 2);
    EXPECT_EQ(s_isrAt[0], 10000u);         /* started at t = 40 ns, inside tick 0 (ticks are 62.5 ns) */
    EXPECT_EQ(s_isrAt[1], 20000u);
    EXPECT_EQ(PIT->CH[0].TFLG, 0u);
}

static void pit_cval_counts_down(void)
{
    pit_start(1599u);                      /* 100 us */
    Vmcu_RunFor(10000u - 50u);             /* the CVAL read below lands at t = 40 + 10000 ns */
    EXPECT_EQ(VMCU_READ32(PIT->CH[0].CVAL), 1599u - 160u);
}

static void pit_needs_intc_priority(void)
{
    s_isrCount = 0;
    Irq_Install(IRQ_PIT_CH0, pit0_isr);
    VMCU_WRITE32(PIT->MCR, 0u);
    VMCU_WRITE32(PIT->CH[0].LDVAL, 15u);
    VMCU_WRITE32(PIT->CH[0].TCTRL, PIT_TCTRL_TEN | PIT_TCTRL_TIE);
    Vmcu_RunFor(5000u);
    EXPECT_EQ(s_isrCount, 0);
    EXPECT_EQ(PIT->CH[0].TFLG, PIT_TFLG_TIF);
}

static void pit_stays_off_while_mdis(void)
{
    VMCU_WRITE32(PIT->CH[0].LDVAL, 15u);
    VMCU_WRITE32(PIT->CH[0].TCTRL, PIT_TCTRL_TEN);
    Vmcu_RunFor(5000u);
    EXPECT_EQ(PIT->CH[0].TFLG, 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, gpdo_drives_output_and_led),
    TLIB_CASE(0, gpdi_needs_ibe),
    TLIB_CASE(0, pull_down_reads_low),
    TLIB_CASE(0, floating_switch_pin_warns_once),
    TLIB_CASE(0, open_drain_drives_low_or_releases),
    TLIB_CASE(0, alternate_function_ignores_gpdo),
    TLIB_CASE(0, read_only_writes_are_ignored),
    TLIB_CASE(0, reset_clock_is_irc_16mhz),
    TLIB_CASE(0, pll_locks_after_50us),
    TLIB_CASE(0, pll_out_of_range_never_locks),
    TLIB_CASE(0, mode_change_switches_to_pll),
    TLIB_CASE(0, wrong_key_changes_nothing),
    TLIB_CASE(0, pll_selected_unlocked_stays_on_irc),
    TLIB_CASE(0, pit_period_is_ldval_plus_one_and_reloads),
    TLIB_CASE(0, pit_cval_counts_down),
    TLIB_CASE(0, pit_needs_intc_priority),
    TLIB_CASE(0, pit_stays_off_while_mdis),
};

const Tlib_Suite Suite_Vmcu = { "Vmcu", setup, s_cases, TLIB_COUNT(s_cases) };
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t2-tests-test-vmcu-spc58-c
```

- [ ] **Step 2: Run the tests to see them fail**

```bash
clang -std=c99 -Wall -Wextra -Werror -D_CRT_SECURE_NO_WARNINGS -DVMCU_SPC58 -Ivmcu -Imcal/include -Idet -Itests vmcu/vmcu.c vmcu/spc58/spc58.c vmcu/spc58/meta.c det/Det.c tests/test_main.c tests/test_vmcu_spc58.c build/suites_vmcu.c -o build/t_spc58.exe && ./build/t_spc58.exe
```

Expected: `clang: error: no such file or directory: 'vmcu/spc58/spc58.c'` (and `meta.c`).

- [ ] **Step 3: Write the SPC58 model**

`vmcu/spc58/regs.h`:

```c id=t2-vmcu-spc58-regs-h create=vmcu/spc58/regs.h
/* spc58/regs.h - ST SPC58-style register model (simplified).
 * Register and field NAMES follow the SPC58 reference manual, with bit positions converted to
 * LSB = 0 numbering (the manual numbers bits PowerPC-style, bit 0 = MSB).
 * Items marked "lab layout" use the lab's own bit positions. Addresses are not real. */
#ifndef VMCU_SPC58_REGS_H
#define VMCU_SPC58_REGS_H

#include <stdint.h>

#define VMCU_FLAVOR_NAME "spc58"

/* ---------------- SIUL2: 128 pins PA0..PH15, lab pin ID = MSCR index ---------------- */
#define VMCU_NUM_PINS 128u

typedef struct {
    volatile uint32_t MSCR[VMCU_NUM_PINS];  /* pad configuration, one per pin */
    volatile uint8_t  GPDO[VMCU_NUM_PINS];  /* lab layout: one byte per pin, PDO in bit 0 */
    volatile uint8_t  GPDI[VMCU_NUM_PINS];  /* lab layout: one byte per pin, PDI in bit 0, read-only */
} Vmcu_Siul2Regs;
extern Vmcu_Siul2Regs Vmcu_Spc58Siul2;
#define SIUL2 (&Vmcu_Spc58Siul2)

/* lab pin ID = port * 16 + pin, port A = 0 ... H = 7, e.g. PA5 = 5, PB1 = 17 */
#define VMCU_PIN_ID(port, pin)  ((uint16_t)((port) * 16u + (pin)))
#define VMCU_PIN_PORT(id)       ((uint8_t)((id) / 16u))
#define VMCU_PIN_INDEX(id)      ((uint8_t)((id) % 16u))

#define SIUL2_MSCR_OBE        (1u << 25)   /* output buffer enable */
#define SIUL2_MSCR_ODE        (1u << 24)   /* open-drain enable */
#define SIUL2_MSCR_IBE        (1u << 19)   /* input buffer enable */
#define SIUL2_MSCR_PUS        (1u << 17)   /* pull select: 1 = up, 0 = down */
#define SIUL2_MSCR_PUE        (1u << 16)   /* pull enable */
#define SIUL2_MSCR_SSS_SHIFT  0u           /* source signal select: 0 = GPIO (GPDO), 1..15 = alternate */
#define SIUL2_MSCR_SSS_MASK   0xFu

/* ---------------- PIT: periodic interrupt timer, 4 channels ---------------- */
typedef struct {
    volatile uint32_t LDVAL;   /* load value: period = LDVAL + 1 ticks */
    volatile uint32_t CVAL;    /* current value, counts down, read-only */
    volatile uint32_t TCTRL;   /* TEN, TIE */
    volatile uint32_t TFLG;    /* TIF, write 1 to clear */
} Vmcu_PitChRegs;

typedef struct {
    volatile uint32_t MCR;     /* MDIS: 1 = module disabled (reset value) */
    Vmcu_PitChRegs    CH[4];
} Vmcu_PitRegs;
extern Vmcu_PitRegs Vmcu_Spc58Pit;
#define PIT (&Vmcu_Spc58Pit)

#define PIT_MCR_MDIS    (1u << 1)
#define PIT_TCTRL_TEN   (1u << 0)
#define PIT_TCTRL_TIE   (1u << 1)
#define PIT_TFLG_TIF    (1u << 0)

/* ---------------- INTC: priority per interrupt source (lab: only the PIT sources) ---------------- */
typedef struct {
    volatile uint32_t PSR[4];  /* lab layout: 32-bit, PRIN bits 3:0; 0 = source disabled */
} Vmcu_IntcRegs;
extern Vmcu_IntcRegs Vmcu_Spc58Intc;
#define INTC (&Vmcu_Spc58Intc)
#define INTC_PSR_PRIN_MASK 0xFu

/* ---------------- clocks: PLLDIG, MC_ME, MC_CGM (lab layout for bit positions) ---------------- */
typedef struct {
    volatile uint32_t PLL0DV;  /* PREDIV, MFD, RFDPHI */
    volatile uint32_t PLL0SR;  /* LOCK, read-only */
} Vmcu_PllRegs;
extern Vmcu_PllRegs Vmcu_Spc58Pll;
#define PLLDIG (&Vmcu_Spc58Pll)

#define PLLDIG_PLL0DV_MFD_SHIFT     0u    /* lab layout: MFD [6:0], 8..127 */
#define PLLDIG_PLL0DV_MFD_MASK      0x7Fu
#define PLLDIG_PLL0DV_PREDIV_SHIFT  12u   /* lab layout: PREDIV [14:12], 1..7 */
#define PLLDIG_PLL0DV_PREDIV_MASK   0x7u
#define PLLDIG_PLL0DV_RFDPHI_SHIFT  16u   /* lab layout: RFDPHI [21:16], 1..63 */
#define PLLDIG_PLL0DV_RFDPHI_MASK   0x3Fu
#define PLLDIG_PLL0SR_LOCK          (1u << 2)

typedef struct {
    volatile uint32_t GS;       /* global status: S_CURRENT_MODE, S_MTRANS, S_SYSCLK; read-only */
    volatile uint32_t MCTL;     /* mode control: TARGET_MODE, KEY */
    volatile uint32_t DRUN_MC;  /* DRUN mode configuration: SYSCLK */
} Vmcu_MeRegs;
extern Vmcu_MeRegs Vmcu_Spc58Me;
#define MC_ME (&Vmcu_Spc58Me)

#define MC_ME_GS_S_CURRENT_MODE_SHIFT 28u
#define MC_ME_GS_S_MTRANS             (1u << 27)
#define MC_ME_GS_S_SYSCLK_MASK        0xFu         /* bits 3:0 */
#define MC_ME_MCTL_TARGET_MODE_SHIFT  28u
#define MC_ME_MCTL_KEY_MASK           0xFFFFu
#define MC_ME_MCTL_KEY                0x5AF0u
#define MC_ME_MCTL_INVKEY             0xA50Fu
#define MC_ME_MODE_DRUN               3u
#define MC_ME_MC_SYSCLK_MASK          0xFu         /* bits 3:0 */
#define MC_ME_SYSCLK_IRC              0u           /* 16 MHz internal RC */
#define MC_ME_SYSCLK_PLL_PHI          2u

typedef struct {
    volatile uint32_t SC_DC0;   /* system clock divider 0: peripheral clock fPER */
} Vmcu_CgmRegs;
extern Vmcu_CgmRegs Vmcu_Spc58Cgm;
#define MC_CGM (&Vmcu_Spc58Cgm)

#define MC_CGM_DC_DE         (1u << 31)    /* divider enable */
#define MC_CGM_DC_DIV_SHIFT  16u           /* lab layout: DIV [19:16], divide by DIV + 1 */
#define MC_CGM_DC_DIV_MASK   0xFu

#define VMCU_XOSC_HZ        40000000u
#define VMCU_IRC_HZ         16000000u
#define VMCU_PLL_LOCK_NS    50000u
#define VMCU_MTRANS_NS      10000u
#define VMCU_VCO_MIN_HZ     600000000u
#define VMCU_VCO_MAX_HZ     1200000000u

/* ---------------- interrupt sources ---------------- */
typedef enum {
    IRQ_PIT_CH0 = 0,
    IRQ_PIT_CH1,
    IRQ_PIT_CH2,
    IRQ_PIT_CH3,
    IRQ_COUNT
} Irq_SourceType;

#endif /* VMCU_SPC58_REGS_H */
```

`vmcu/spc58/spc58.c`:

```c id=t2-vmcu-spc58-spc58-c create=vmcu/spc58/spc58.c
/* spc58/spc58.c - behaviour of the SPC58-style peripherals */
#include "../vmcu.h"
#include <string.h>
#include <stdio.h>
#include <stddef.h>

Vmcu_Siul2Regs Vmcu_Spc58Siul2;
Vmcu_PitRegs   Vmcu_Spc58Pit;
Vmcu_IntcRegs  Vmcu_Spc58Intc;
Vmcu_PllRegs   Vmcu_Spc58Pll;
Vmcu_MeRegs    Vmcu_Spc58Me;
Vmcu_CgmRegs   Vmcu_Spc58Cgm;

typedef struct {
    int      running;
    uint64_t cycleStart;   /* tick count when the current period started */
    uint64_t period;       /* ticks in the current period (LDVAL + 1) */
    uint64_t next;         /* absolute time of the next timeout, UINT64_MAX if none */
} PitState;

static PitState s_pit[4];
static uint64_t s_tickBase, s_timeBase;   /* fPER tick count at s_timeBase */
static uint32_t s_sysHz, s_perHz;
static uint64_t s_lockAt;                 /* PLL lock time, UINT64_MAX if not locking */
static uint64_t s_transEnd;               /* end of an MC_ME mode transition, UINT64_MAX if none */
static int      s_keyStage;               /* 1 after the first MC_ME key write */
static uint32_t s_keyTarget;

/* ---------------------------------------------------------------- clocks */
static uint64_t pit_ticks(uint64_t t)
{
    return s_tickBase + Vmcu_NsToTicks(t - s_timeBase, s_perHz);
}

static uint32_t field(uint32_t v, unsigned shift, uint32_t mask) { return (v >> shift) & mask; }

static uint32_t phi_hz(void)
{
    uint32_t dv = PLLDIG->PLL0DV;
    uint32_t prediv = field(dv, PLLDIG_PLL0DV_PREDIV_SHIFT, PLLDIG_PLL0DV_PREDIV_MASK);
    uint32_t mfd = field(dv, PLLDIG_PLL0DV_MFD_SHIFT, PLLDIG_PLL0DV_MFD_MASK);
    uint32_t rfd = field(dv, PLLDIG_PLL0DV_RFDPHI_SHIFT, PLLDIG_PLL0DV_RFDPHI_MASK);
    if (prediv == 0u || rfd == 0u) return 0u;
    return (uint32_t)((uint64_t)VMCU_XOSC_HZ * mfd / ((uint64_t)prediv * rfd));
}

static void pit_schedule(int c)
{
    PitState *p = &s_pit[c];
    p->next = UINT64_MAX;
    if (!p->running || s_perHz == 0u) return;
    p->next = s_timeBase + Vmcu_TicksToNs(p->cycleStart + p->period - s_tickBase, s_perHz);
}

static void update_clocks(void)
{
    uint64_t now = Vmcu_Now();
    uint32_t dc = MC_CGM->SC_DC0, per;
    uint32_t sysclk = MC_ME->GS & MC_ME_GS_S_SYSCLK_MASK;
    int c;
    s_sysHz = sysclk == MC_ME_SYSCLK_PLL_PHI ? phi_hz() : VMCU_IRC_HZ;
    if (!(dc & MC_CGM_DC_DE)) Vmcu_Warn("MC_CGM_SC_DC0.DE = 0 stops the peripheral clock (PIT)");
    per = (dc & MC_CGM_DC_DE) ? s_sysHz / (field(dc, MC_CGM_DC_DIV_SHIFT, MC_CGM_DC_DIV_MASK) + 1u) : 0u;
    if (per != s_perHz) {
        if (s_perHz != 0u) s_tickBase = pit_ticks(now);
        s_timeBase = now;
        s_perHz = per;
        for (c = 0; c < 4; c++) pit_schedule(c);
    }
}

uint32_t VmcuF_SysClockHz(void) { return s_sysHz; }
uint32_t VmcuF_TimerClockHz(void) { return s_perHz; }
int      VmcuF_PllLocked(void) { return (PLLDIG->PLL0SR & PLLDIG_PLL0SR_LOCK) != 0u; }

/* ---------------------------------------------------------------- PIT */
static uint32_t pit_cval(int c)
{
    PitState *p = &s_pit[c];
    uint64_t e;
    if (!p->running || s_perHz == 0u) return PIT->CH[c].CVAL;
    e = pit_ticks(Vmcu_Now()) - p->cycleStart;
    if (e >= p->period) e = p->period - 1u;
    return (uint32_t)(p->period - 1u - e);
}

static void pit_start(int c)
{
    PitState *p = &s_pit[c];
    p->running = 1;
    p->cycleStart = pit_ticks(Vmcu_Now());
    p->period = (uint64_t)PIT->CH[c].LDVAL + 1u;
    PIT->CH[c].CVAL = PIT->CH[c].LDVAL;
    pit_schedule(c);
}

static void pit_stop(int c)
{
    PIT->CH[c].CVAL = pit_cval(c);
    s_pit[c].running = 0;
    s_pit[c].next = UINT64_MAX;
}

static int pit_should_run(int c)
{
    return !(PIT->MCR & PIT_MCR_MDIS) && (PIT->CH[c].TCTRL & PIT_TCTRL_TEN);
}

static void pit_sync(int c)
{
    int want = pit_should_run(c);
    if (want && !s_pit[c].running) pit_start(c);
    else if (!want && s_pit[c].running) pit_stop(c);
}

/* ---------------------------------------------------------------- reset */
void VmcuF_Reset(void)
{
    memset(&Vmcu_Spc58Siul2, 0, sizeof Vmcu_Spc58Siul2);
    memset(&Vmcu_Spc58Pit, 0, sizeof Vmcu_Spc58Pit);
    memset(&Vmcu_Spc58Intc, 0, sizeof Vmcu_Spc58Intc);
    memset(&Vmcu_Spc58Pll, 0, sizeof Vmcu_Spc58Pll);
    memset(&Vmcu_Spc58Me, 0, sizeof Vmcu_Spc58Me);
    memset(&Vmcu_Spc58Cgm, 0, sizeof Vmcu_Spc58Cgm);
    memset(s_pit, 0, sizeof s_pit);
    s_pit[0].next = s_pit[1].next = s_pit[2].next = s_pit[3].next = UINT64_MAX;
    PIT->MCR = PIT_MCR_MDIS;
    MC_ME->GS = (MC_ME_MODE_DRUN << MC_ME_GS_S_CURRENT_MODE_SHIFT) | MC_ME_SYSCLK_IRC;
    MC_ME->DRUN_MC = MC_ME_SYSCLK_IRC;
    MC_CGM->SC_DC0 = MC_CGM_DC_DE;
    s_tickBase = 0u;
    s_timeBase = 0u;
    s_perHz = 0u;
    s_lockAt = UINT64_MAX;
    s_transEnd = UINT64_MAX;
    s_keyStage = 0;
    update_clocks();
}

/* ---------------------------------------------------------------- pins */
int VmcuF_PinInfo(uint16_t pin, Vmcu_PinCfg *cfg)
{
    uint32_t m;
    if (pin >= VMCU_NUM_PINS) return 0;
    m = SIUL2->MSCR[pin];
    memset(cfg, 0, sizeof *cfg);
    cfg->inputEnabled = (m & SIUL2_MSCR_IBE) ? 1u : 0u;
    cfg->mode = (uint8_t)field(m, SIUL2_MSCR_SSS_SHIFT, SIUL2_MSCR_SSS_MASK);
    if (m & SIUL2_MSCR_PUE) cfg->pull = (m & SIUL2_MSCR_PUS) ? VMCU_PULL_UP : VMCU_PULL_DOWN;
    if (m & SIUL2_MSCR_OBE) {
        cfg->isOutput = 1u;
        cfg->openDrain = (m & SIUL2_MSCR_ODE) ? 1u : 0u;
        cfg->outLevel = cfg->mode == 0u ? (uint8_t)(SIUL2->GPDO[pin] & 1u) : 0u;
    }
    return 1;
}

void VmcuF_PinName(uint16_t pin, char *buf)
{
    sprintf(buf, "P%c%u", 'A' + VMCU_PIN_PORT(pin), (unsigned)VMCU_PIN_INDEX(pin));
}

int VmcuF_PinByName(const char *name)
{
    char port;
    unsigned idx;
    if (sscanf(name, "P%c%u", &port, &idx) != 2 || port < 'A' || port > 'H' || idx > 15u) return -1;
    return (int)VMCU_PIN_ID((unsigned)(port - 'A'), idx);
}

/* ---------------------------------------------------------------- address decoding */
static int in_block(const volatile void *addr, const volatile void *base, size_t size, size_t *off)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr, *b = (const volatile uint8_t *)base;
    if (a < b || a >= b + size) return 0;
    *off = (size_t)(a - b);
    return 1;
}

/* ---------------------------------------------------------------- register reads */
uint32_t VmcuF_OnRead(const volatile void *addr, unsigned size)
{
    size_t off;
    (void)size;
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) {
        uint16_t pin = (uint16_t)off;
        SIUL2->GPDI[pin] = (SIUL2->MSCR[pin] & SIUL2_MSCR_IBE) ? (uint8_t)Vmcu_PinLevel(pin) : 0u;
        return SIUL2->GPDI[pin];
    }
    if (in_block(addr, SIUL2->GPDO, sizeof SIUL2->GPDO, &off)) return SIUL2->GPDO[off];
    if (in_block(addr, PIT->CH, sizeof PIT->CH, &off) && off % sizeof(Vmcu_PitChRegs) == offsetof(Vmcu_PitChRegs, CVAL)) {
        int c = (int)(off / sizeof(Vmcu_PitChRegs));
        PIT->CH[c].CVAL = pit_cval(c);
    }
    return *(const volatile uint32_t *)addr;
}

/* ---------------------------------------------------------------- register writes */
static void pll_write(void)
{
    uint32_t dv = PLLDIG->PLL0DV;
    uint32_t prediv = field(dv, PLLDIG_PLL0DV_PREDIV_SHIFT, PLLDIG_PLL0DV_PREDIV_MASK);
    uint32_t mfd = field(dv, PLLDIG_PLL0DV_MFD_SHIFT, PLLDIG_PLL0DV_MFD_MASK);
    uint32_t rfd = field(dv, PLLDIG_PLL0DV_RFDPHI_SHIFT, PLLDIG_PLL0DV_RFDPHI_MASK);
    uint64_t vco;
    PLLDIG->PLL0SR &= ~PLLDIG_PLL0SR_LOCK;
    s_lockAt = UINT64_MAX;
    if ((MC_ME->GS & MC_ME_GS_S_SYSCLK_MASK) == MC_ME_SYSCLK_PLL_PHI) {
        Vmcu_Warn("PLL0DV changed while the system runs on PLL_PHI: the PLL lost lock, system clock falls back to the IRC");
        MC_ME->GS = (MC_ME->GS & ~MC_ME_GS_S_SYSCLK_MASK) | MC_ME_SYSCLK_IRC;
        update_clocks();
    }
    if (prediv == 0u || rfd == 0u || mfd < 8u) {
        Vmcu_Warn("PLL0DV PREDIV=%u MFD=%u RFDPHI=%u is not valid (PREDIV 1..7, MFD 8..127, RFDPHI 1..63): the PLL will not lock",
                  prediv, mfd, rfd);
        return;
    }
    vco = (uint64_t)VMCU_XOSC_HZ * mfd / prediv;
    if (vco < VMCU_VCO_MIN_HZ || vco > VMCU_VCO_MAX_HZ) {
        Vmcu_Warn("PLL VCO = %lu MHz is outside %u..%u MHz: the PLL will not lock",
                  (unsigned long)(vco / 1000000u), VMCU_VCO_MIN_HZ / 1000000u, VMCU_VCO_MAX_HZ / 1000000u);
        return;
    }
    s_lockAt = Vmcu_Now() + VMCU_PLL_LOCK_NS;
}

static void mctl_write(uint32_t v)
{
    uint32_t key = v & MC_ME_MCTL_KEY_MASK, target = v >> MC_ME_MCTL_TARGET_MODE_SHIFT;
    if (s_keyStage == 0) {
        if (key == MC_ME_MCTL_KEY) { s_keyStage = 1; s_keyTarget = target; return; }
        Vmcu_Warn("MC_ME invalid key 0x%04X: write target mode with key 0x5AF0, then with 0xA50F", (unsigned)key);
        return;
    }
    s_keyStage = 0;
    if (key != MC_ME_MCTL_INVKEY || target != s_keyTarget) {
        Vmcu_Warn("MC_ME invalid key sequence: the second MCTL write must repeat the target mode with key 0xA50F");
        return;
    }
    if (target != MC_ME_MODE_DRUN) {
        Vmcu_Warn("MC_ME target mode %u is not modelled (only DRUN = 3)", (unsigned)target);
        return;
    }
    MC_ME->GS |= MC_ME_GS_S_MTRANS;
    s_transEnd = Vmcu_Now() + VMCU_MTRANS_NS;
}

static void read_only(const char *name)
{
    Vmcu_Warn("write to read-only %s ignored", name);
}

void VmcuF_OnWrite(volatile void *addr, unsigned size, uint32_t v)
{
    size_t off;
    (void)size;
    if (in_block(addr, SIUL2->GPDO, sizeof SIUL2->GPDO, &off)) { SIUL2->GPDO[off] = (uint8_t)(v & 1u); return; }
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) { read_only("SIUL2_GPDI"); return; }
    if (in_block(addr, SIUL2->MSCR, sizeof SIUL2->MSCR, &off)) { *(volatile uint32_t *)addr = v; return; }
    if (in_block(addr, PIT->CH, sizeof PIT->CH, &off)) {
        int c = (int)(off / sizeof(Vmcu_PitChRegs));
        size_t r = off % sizeof(Vmcu_PitChRegs);
        if (r == offsetof(Vmcu_PitChRegs, CVAL)) read_only("PIT_CVAL");
        else if (r == offsetof(Vmcu_PitChRegs, TFLG)) { if (v & PIT_TFLG_TIF) PIT->CH[c].TFLG &= ~PIT_TFLG_TIF; }
        else if (r == offsetof(Vmcu_PitChRegs, TCTRL)) { PIT->CH[c].TCTRL = v & (PIT_TCTRL_TEN | PIT_TCTRL_TIE); pit_sync(c); }
        else PIT->CH[c].LDVAL = v;   /* takes effect at the next reload, as on the real PIT */
        return;
    }
    if (addr == &PIT->MCR) {
        int c;
        PIT->MCR = v & PIT_MCR_MDIS;
        for (c = 0; c < 4; c++) pit_sync(c);
        return;
    }
    if (addr == &PLLDIG->PLL0SR) { read_only("PLLDIG_PLL0SR"); return; }
    if (addr == &MC_ME->GS) { read_only("MC_ME_GS"); return; }
    *(volatile uint32_t *)addr = v;
    if (addr == &PLLDIG->PLL0DV) pll_write();
    else if (addr == &MC_ME->MCTL) mctl_write(v);
    else if (addr == &MC_CGM->SC_DC0) update_clocks();
}

/* ---------------------------------------------------------------- events */
uint64_t VmcuF_NextEvent(void)
{
    uint64_t e = s_lockAt < s_transEnd ? s_lockAt : s_transEnd;
    int c;
    for (c = 0; c < 4; c++) if (s_pit[c].next < e) e = s_pit[c].next;
    return e;
}

static void finish_transition(void)
{
    uint32_t want = MC_ME->DRUN_MC & MC_ME_MC_SYSCLK_MASK;
    s_transEnd = UINT64_MAX;
    MC_ME->GS &= ~MC_ME_GS_S_MTRANS;
    if (want == MC_ME_SYSCLK_PLL_PHI && !(PLLDIG->PLL0SR & PLLDIG_PLL0SR_LOCK)) {
        Vmcu_Warn("DRUN_MC.SYSCLK selects PLL_PHI but PLLDIG_PLL0SR.LOCK = 0: system clock stays on the IRC");
        return;
    }
    if (want != MC_ME_SYSCLK_IRC && want != MC_ME_SYSCLK_PLL_PHI) {
        Vmcu_Warn("DRUN_MC.SYSCLK = %u is not modelled (0 = IRC, 2 = PLL_PHI)", (unsigned)want);
        return;
    }
    MC_ME->GS = (MC_ME->GS & ~MC_ME_GS_S_SYSCLK_MASK) | want;
    update_clocks();
}

void VmcuF_ProcessEvent(uint64_t t)
{
    int c;
    if (s_lockAt <= t) {
        s_lockAt = UINT64_MAX;
        PLLDIG->PLL0SR |= PLLDIG_PLL0SR_LOCK;
    }
    if (s_transEnd <= t) finish_transition();
    for (c = 0; c < 4; c++) {
        PitState *p = &s_pit[c];
        if (p->next > t) continue;
        PIT->CH[c].TFLG |= PIT_TFLG_TIF;
        if ((PIT->CH[c].TCTRL & PIT_TCTRL_TIE) && (INTC->PSR[c] & INTC_PSR_PRIN_MASK) != 0u)
            Vmcu_RequestIrq((Irq_SourceType)c);
        p->cycleStart += p->period;                 /* reload: the next period uses the current LDVAL */
        p->period = (uint64_t)PIT->CH[c].LDVAL + 1u;
        pit_schedule(c);
    }
}
```

`vmcu/spc58/meta.c`:

```c id=t2-vmcu-spc58-meta-c create=vmcu/spc58/meta.c
/* spc58/meta.c - register names and bit fields for the dashboard */
#include "../vmcu.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stddef.h>

static const char *const s_pitRegs[] = { "LDVAL", "CVAL", "TCTRL", "TFLG" };

static int in_block(const volatile void *addr, const volatile void *base, size_t size, size_t *off)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr, *b = (const volatile uint8_t *)base;
    if (a < b || a >= b + size) return 0;
    *off = (size_t)(a - b);
    return 1;
}

int VmcuF_Describe(const volatile void *addr, char *periph, char *name)
{
    size_t off;
    if (in_block(addr, SIUL2->MSCR, sizeof SIUL2->MSCR, &off) && off % 4u == 0u) {
        sprintf(periph, "SIUL2_P%c", 'A' + (int)(off / 4u / 16u));
        sprintf(name, "MSCR%u", (unsigned)(off / 4u));
        return 1;
    }
    if (in_block(addr, SIUL2->GPDO, sizeof SIUL2->GPDO, &off)) {
        sprintf(periph, "SIUL2_P%c", 'A' + (int)(off / 16u));
        sprintf(name, "GPDO%u", (unsigned)off);
        return 1;
    }
    if (in_block(addr, SIUL2->GPDI, sizeof SIUL2->GPDI, &off)) {
        sprintf(periph, "SIUL2_P%c", 'A' + (int)(off / 16u));
        sprintf(name, "GPDI%u", (unsigned)off);
        return 1;
    }
    if (addr == &PIT->MCR) { strcpy(periph, "PIT"); strcpy(name, "MCR"); return 1; }
    if (in_block(addr, PIT->CH, sizeof PIT->CH, &off) && off % 4u == 0u) {
        strcpy(periph, "PIT");
        sprintf(name, "%s%u", s_pitRegs[off % sizeof(Vmcu_PitChRegs) / 4u], (unsigned)(off / sizeof(Vmcu_PitChRegs)));
        return 1;
    }
    if (in_block(addr, INTC->PSR, sizeof INTC->PSR, &off) && off % 4u == 0u) {
        strcpy(periph, "INTC");
        sprintf(name, "PSR%u", (unsigned)(off / 4u));
        return 1;
    }
    if (addr == &PLLDIG->PLL0DV) { strcpy(periph, "PLLDIG"); strcpy(name, "PLL0DV"); return 1; }
    if (addr == &PLLDIG->PLL0SR) { strcpy(periph, "PLLDIG"); strcpy(name, "PLL0SR"); return 1; }
    if (addr == &MC_ME->GS) { strcpy(periph, "MC_ME"); strcpy(name, "GS"); return 1; }
    if (addr == &MC_ME->MCTL) { strcpy(periph, "MC_ME"); strcpy(name, "MCTL"); return 1; }
    if (addr == &MC_ME->DRUN_MC) { strcpy(periph, "MC_ME"); strcpy(name, "DRUN_MC"); return 1; }
    if (addr == &MC_CGM->SC_DC0) { strcpy(periph, "MC_CGM"); strcpy(name, "SC_DC0"); return 1; }
    return 0;
}

static char s_buf[65536];
static size_t s_len;

static void put(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    s_len += (size_t)vsnprintf(s_buf + s_len, sizeof s_buf - s_len, fmt, ap);
    va_end(ap);
}

static void reg(const char *name, uint32_t value, const char *fields)
{
    put("{\"name\":\"%s\",\"value\":%lu,\"fields\":[%s]},", name, (unsigned long)value, fields);
}

static void end_list(void)
{
    if (s_len > 0u && s_buf[s_len - 1u] == ',') s_len--;
}

void VmcuF_EmitMeta(void)
{
    unsigned port, k, i;
    char nm[16];
    uint16_t pin;
    s_len = 0u;
    put("{\"type\":\"meta\",\"flavor\":\"spc58\",\"periphs\":[");
    for (port = 0u; port < 8u; port++) {
        put("{\"name\":\"SIUL2_P%c\",\"regs\":[", 'A' + port);
        for (k = 0u; k < 16u; k++) {
            sprintf(nm, "MSCR%u", port * 16u + k);
            reg(nm, SIUL2->MSCR[port * 16u + k], "[\"OBE\",25,1],[\"ODE\",24,1],[\"IBE\",19,1],[\"PUS\",17,1],[\"PUE\",16,1],[\"SSS\",0,4]");
        }
        for (k = 0u; k < 16u; k++) {
            sprintf(nm, "GPDO%u", port * 16u + k);
            reg(nm, SIUL2->GPDO[port * 16u + k], "[\"PDO\",0,1]");
        }
        for (k = 0u; k < 16u; k++) {
            sprintf(nm, "GPDI%u", port * 16u + k);
            reg(nm, SIUL2->GPDI[port * 16u + k], "[\"PDI\",0,1]");
        }
        end_list();
        put("]},");
    }
    put("{\"name\":\"PIT\",\"regs\":[");
    reg("MCR", PIT->MCR, "[\"MDIS\",1,1]");
    for (i = 0u; i < 4u; i++) {
        sprintf(nm, "LDVAL%u", i);
        reg(nm, PIT->CH[i].LDVAL, "");
        sprintf(nm, "CVAL%u", i);
        reg(nm, PIT->CH[i].CVAL, "");
        sprintf(nm, "TCTRL%u", i);
        reg(nm, PIT->CH[i].TCTRL, "[\"TEN\",0,1],[\"TIE\",1,1]");
        sprintf(nm, "TFLG%u", i);
        reg(nm, PIT->CH[i].TFLG, "[\"TIF\",0,1]");
    }
    end_list();
    put("]},{\"name\":\"INTC\",\"regs\":[");
    for (i = 0u; i < 4u; i++) {
        sprintf(nm, "PSR%u", i);
        reg(nm, INTC->PSR[i], "[\"PRIN\",0,4]");
    }
    end_list();
    put("]},{\"name\":\"PLLDIG\",\"regs\":[");
    reg("PLL0DV", PLLDIG->PLL0DV, "[\"MFD\",0,7],[\"PREDIV\",12,3],[\"RFDPHI\",16,6]");
    reg("PLL0SR", PLLDIG->PLL0SR, "[\"LOCK\",2,1]");
    end_list();
    put("]},{\"name\":\"MC_ME\",\"regs\":[");
    reg("GS", MC_ME->GS, "[\"S_SYSCLK\",0,4],[\"S_MTRANS\",27,1],[\"S_CURRENT_MODE\",28,4]");
    reg("MCTL", MC_ME->MCTL, "[\"KEY\",0,16],[\"TARGET_MODE\",28,4]");
    reg("DRUN_MC", MC_ME->DRUN_MC, "[\"SYSCLK\",0,4]");
    end_list();
    put("]},{\"name\":\"MC_CGM\",\"regs\":[");
    reg("SC_DC0", MC_CGM->SC_DC0, "[\"DIV\",16,4],[\"DE\",31,1]");
    end_list();
    put("]}],\"pins\":[");
    for (pin = 0u; pin < VMCU_NUM_PINS; pin++) {
        VmcuF_PinName(pin, nm);
        put("\"%s\",", nm);
    }
    end_list();
    put("],\"board\":[");
    for (i = 0u; i < Vmcu_BoardCount(); i++) {
        const Vmcu_BoardItem *bi = &Vmcu_BoardItems()[i];
        VmcuF_PinName(bi->pin, nm);
        put("{\"name\":\"%s\",\"pin\":\"%s\",\"kind\":\"%s\",\"arg\":%u,\"closed\":%u},", bi->name, nm,
            bi->kind == VMCU_BOARD_LED ? "led" : "switch", bi->arg, bi->closedAtReset);
    }
    end_list();
    put("],\"irqs\":[\"PIT_CH0\",\"PIT_CH1\",\"PIT_CH2\",\"PIT_CH3\"],\"sysHz\":%lu,\"timerHz\":%lu}",
        (unsigned long)VmcuF_SysClockHz(), (unsigned long)VmcuF_TimerClockHz());
    Vmcu_Emitf("%s", s_buf);
}
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t2-vmcu-spc58-regs-h t2-vmcu-spc58-spc58-c t2-vmcu-spc58-meta-c
```

- [ ] **Step 4: Run the tests to see them pass, and re-run AURIX**

```bash
clang -std=c99 -Wall -Wextra -Werror -D_CRT_SECURE_NO_WARNINGS -DVMCU_SPC58 -Ivmcu -Imcal/include -Idet -Itests vmcu/vmcu.c vmcu/spc58/spc58.c vmcu/spc58/meta.c det/Det.c tests/test_main.c tests/test_vmcu_spc58.c build/suites_vmcu.c -o build/t_spc58.exe && ./build/t_spc58.exe
clang -std=c99 -Wall -Wextra -Werror -D_CRT_SECURE_NO_WARNINGS -DVMCU_AURIX -Ivmcu -Imcal/include -Idet -Itests vmcu/vmcu.c vmcu/aurix/aurix.c vmcu/aurix/meta.c det/Det.c tests/test_main.c tests/test_vmcu_aurix.c build/suites_vmcu.c -o build/t_aurix.exe && ./build/t_aurix.exe
```

Expected: `Step 0 · Vmcu: 17/17 passed` and `RESULT: 17/17 passed` for SPC58; still `RESULT: 18/18 passed` for AURIX.

- [ ] **Step 5: Commit**

```bash
rtk git add vmcu/spc58 tests/test_vmcu_spc58.c
rtk git commit -m "feat(mcal-lab): mo hinh thanh ghi SPC58 (SIUL2, PIT, PLLDIG, MC_ME, MC_CGM, INTC)" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 3: MCAL headers, configuration generator and configurations

**Files:**
- Create: `mcal/include/Port.h`, `Dio.h`, `Mcu.h`, `Gpt.h`, `Mcal_Hw.h`; `tools/gen_config.py`; `tests/config/aurix/Mcal.arxml`, `tests/config/aurix/board.json`, `tests/config/spc58/Mcal.arxml`, `tests/config/spc58/board.json`; `config/aurix/Mcal.arxml`, `config/aurix/board.json`, `config/spc58/Mcal.arxml`, `config/spc58/board.json`; `tests/test_gen.py`

**Interfaces:**
- Consumes: `Std_Types.h`, `vmcu.h` (`Vmcu_BoardItem`, used by the generated `Board_Cfg.h`).
- Produces:
  - API headers (R4.4 signatures) with service IDs `*_SID_*`, error IDs, types `Port_PinConfigType {Pin, Direction, Mode, Level, Pull, OpenDrain, DirectionChangeable, ModeChangeable, AllowedModes, InitReg}`, `Port_ConfigType {Pins, PinCount}`, `Dio_ChannelGroupType {mask, offset, port}`, `Mcu_ClockSettingConfigType` (AURIX `Ndiv, Pdiv, K2div, StmDiv`; SPC58 `Prediv, Mfd, Rfdphi, PerDiv`), `Mcu_ConfigType`, `Gpt_ChannelConfigType {Channel, HwChannel, Mode, TickFrequency, TickValueMax, Notification}`, `Gpt_ConfigType`, and `Port_Lab_Reset`, `Mcu_Lab_Reset`, `Gpt_Lab_Reset`.
  - `Mcal_Hw.h`: `Port_Hw_InitPin`, `Port_Hw_Apply`, `Dio_Hw_ReadChannel/WriteChannel/FlipChannel/ReadPort/WritePortMasked`, `Mcu_Hw_StartPll/PllLocked/SwitchToPll`, `Gpt_Hw_Init/Start/Stop/Elapsed/Expired`, `Gpt_Lab_Isr(hwChannel)`.
  - Generator CLI: `python tools/gen_config.py --flavor F --arxml A --board B --out DIR` writes `Mcu_Cfg.h, Mcu_PBcfg.c, Port_Cfg.h, Port_PBcfg.c, Dio_Cfg.h, Dio_Lcfg.c, Gpt_Cfg.h, Gpt_PBcfg.c, Board_Cfg.h, Board_Cfg.c`; on errors prints `ERROR <path>: <message>`, writes nothing, exits 1. Generated globals: `Mcu_Config`, `Port_Config`, `Gpt_Config`, `Dio_ConfiguredChannels/Count`, `Dio_ConfiguredPorts/Count`, `Dio_ChannelGroups/Count`, `Board_Items`, `Board_Count`; symbols `McuConf_McuClockSettingConfig_<N>`, `PortConf_PortPin_<N>`, `DioConf_DioChannel_<N>`, `DioConf_DioPort_<N>`, `DioConf_DioChannelGroup_<N>`, `GptConf_GptChannelConfiguration_<N>`, `GptConf_TickFrequency_<N>`.
  - Fixture names used by the Task 4 tests: pins `LockLed`, `AuxLed`, `DoorSwitch`, `Sense`, `Flex`, `Bus0..3`; Dio ports `Port0`, `FlexPort`, `BusPort`; groups `Nibble`, `Upper2`; clock settings `Main`, `Slow`; Gpt channels `Task10ms` (→ `App_Gpt10msNotification`), `OneShot` (→ `Test_GptNotifyOneShot`), `NoNotif`, `Cont` (→ `Test_GptNotifyCont`).

- [ ] **Step 1: Write the generator tests and the configurations they read**

`tests/test_gen.py`:

```python id=t3-tests-test-gen-py create=tests/test_gen.py
#!/usr/bin/env python3
"""test_gen.py - step 7: the configuration generator accepts the lab configurations and rejects
every invalid configuration with `ERROR <ARXML path>: <message>`.

Each test takes a valid fixture ARXML, breaks one value, and checks the error. Run:
    python tests/test_gen.py
"""
import contextlib
import io
import os
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_config  # noqa: E402

NS = "http://autosar.org/schema/r4.0"
ET.register_namespace("", NS)
Q = "{%s}" % NS


def fixture(flavor):
    return os.path.join(ROOT, "tests", "config", flavor, "Mcal.arxml")


def board(flavor):
    return os.path.join(ROOT, "tests", "config", flavor, "board.json")


class Arxml:
    """A fixture ARXML that a test can change before running the generator."""

    def __init__(self, flavor="aurix"):
        self.flavor = flavor
        self.tree = ET.parse(fixture(flavor))

    def _values(self, name, param):
        """The PARAMETER-VALUES of the container called `name` that has `param` (Port pins and
        Dio channels share short names), and the values of `param` in it."""
        for c in self.tree.iter(Q + "ECUC-CONTAINER-VALUE"):
            pv = c.find(Q + "PARAMETER-VALUES")
            if c.find(Q + "SHORT-NAME").text != name or pv is None:
                continue
            found = [p for p in pv if p.find(Q + "DEFINITION-REF").text.split("/")[-1] == param]
            if found:
                return pv, found
        raise KeyError("%s/%s" % (name, param))

    def set(self, name, param, value):
        _, found = self._values(name, param)
        found[0].find(Q + "VALUE").text = str(value)
        return self

    def remove(self, name, param):
        pv, found = self._values(name, param)
        for p in found:
            pv.remove(p)
        return self

    def add(self, name, param, value):
        pv, found = self._values(name, param)
        copy = ET.fromstring(ET.tostring(found[0]))
        copy.find(Q + "VALUE").text = str(value)
        pv.append(copy)
        return self

    def generate(self):
        """Runs the generator; returns (exit code, printed lines)."""
        with tempfile.TemporaryDirectory() as tmp:
            path = os.path.join(tmp, "Mcal.arxml")
            self.tree.write(path, encoding="utf-8", xml_declaration=True)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc = gen_config.main(["--flavor", self.flavor, "--arxml", path, "--board", board(self.flavor),
                                      "--out", os.path.join(tmp, "gen")])
            files = os.listdir(os.path.join(tmp, "gen")) if os.path.isdir(os.path.join(tmp, "gen")) else []
        return rc, out.getvalue().splitlines(), files


class ValidConfigurations(unittest.TestCase):
    def test_fixtures_and_learner_configurations_generate(self):
        for flavor in ("aurix", "spc58"):
            for base in (os.path.join("tests", "config"), "config"):
                with tempfile.TemporaryDirectory() as tmp:
                    out = io.StringIO()
                    with contextlib.redirect_stdout(out):
                        rc = gen_config.main(["--flavor", flavor,
                                              "--arxml", os.path.join(ROOT, base, flavor, "Mcal.arxml"),
                                              "--board", os.path.join(ROOT, base, flavor, "board.json"), "--out", tmp])
                    self.assertEqual(rc, 0, "%s/%s: %s" % (base, flavor, out.getvalue()))
                    self.assertEqual(sorted(os.listdir(tmp)), sorted([
                        "Board_Cfg.c", "Board_Cfg.h", "Dio_Cfg.h", "Dio_Lcfg.c", "Gpt_Cfg.h", "Gpt_PBcfg.c",
                        "Mcu_Cfg.h", "Mcu_PBcfg.c", "Port_Cfg.h", "Port_PBcfg.c"]))

    def test_pll_dividers_are_computed(self):
        self.assertEqual(gen_config.pll_aurix(300e6)[1], {"Ndiv": 29, "Pdiv": 0, "K2div": 1})
        self.assertEqual(gen_config.pll_spc58(160e6)[1], {"Prediv": 1, "Mfd": 16, "Rfdphi": 4})


class InvalidConfigurations(unittest.TestCase):
    def expect_error(self, arxml, path_end, message):
        rc, lines, files = arxml.generate()
        self.assertEqual(rc, 1, "the generator accepted a broken configuration")
        self.assertEqual(files, [], "no file may be written when there are errors")
        hits = [l for l in lines if l.startswith("ERROR ") and l.split(": ", 1)[0].endswith(path_end) and message in l]
        self.assertTrue(hits, "expected an error at ...%s containing '%s', got:\n%s" % (path_end, message, "\n".join(lines)))

    def test_duplicate_port_pin_id(self):
        self.expect_error(Arxml().set("AuxLed", "PortPinId", 5), "/AuxLed/PortPinId", "duplicate PortPinId 5")

    def test_pin_id_outside_the_chip(self):
        self.expect_error(Arxml().set("LockLed", "PortPinId", 600), "/LockLed/PortPinId", "does not exist")
        self.expect_error(Arxml("spc58").set("LockLed", "PortPinId", 128), "/LockLed/PortPinId", "does not exist")

    def test_initial_mode_not_in_the_mode_list(self):
        self.expect_error(Arxml().set("Flex", "PortPinInitialMode", "PORT_PIN_MODE_ALT3"),
                          "/Flex/PortPinInitialMode", "not one of the PortPinMode values")

    def test_alternate_mode_the_pin_does_not_have(self):
        self.expect_error(Arxml().add("LockLed", "PortPinMode", "PORT_PIN_MODE_ALT5"),
                          "/LockLed/PortPinMode", "does not support PORT_PIN_MODE_ALT5")

    def test_output_without_level(self):
        self.expect_error(Arxml().remove("LockLed", "PortPinLevelValue"), "/LockLed/PortPinLevelValue", "needs PortPinLevelValue")

    def test_dio_channel_without_port_pin(self):
        self.expect_error(Arxml().set("Sense", "DioChannelId", 9), "/Sense/DioChannelId", "no PortPin is configured")

    def test_duplicate_dio_channel_id(self):
        self.expect_error(Arxml().set("Bus1", "DioChannelId", 0), "/Bus1/DioChannelId", "duplicate DioChannelId 0")

    def test_duplicate_gpt_channel_id(self):
        self.expect_error(Arxml().set("OneShot", "GptChannelId", 0), "/OneShot/GptChannelId", "duplicate GptChannelId 0")

    def test_group_mask_not_contiguous_with_offset(self):
        self.expect_error(Arxml().set("Nibble", "DioPortMask", 11), "/Nibble/DioPortMask", "not a contiguous run")
        self.expect_error(Arxml().set("Upper2", "DioPortOffset", 1), "/Upper2/DioPortMask", "not a contiguous run")

    def test_tick_frequency_differs_from_the_timer_clock(self):
        self.expect_error(Arxml().set("Cont", "GptChannelTickFrequency", 50000000),
                          "/Cont/GptChannelTickFrequency", "differs from the timer clock")

    def test_tick_value_max_above_32_bits(self):
        self.expect_error(Arxml().set("Cont", "GptChannelTickValueMax", 4294967296),
                          "/Cont/GptChannelTickValueMax", "does not fit the 32-bit timer")

    def test_unsupported_gpt_mode(self):
        self.expect_error(Arxml().set("Cont", "GptChannelMode", "GPT_CH_MODE_FREERUN"),
                          "/Cont/GptChannelMode", "is not supported")

    def test_unknown_hardware_channel(self):
        self.expect_error(Arxml().set("Cont", "GptHwChannel", "STM2_CMP0"), "/Cont/GptHwChannel", "is not a timer channel")

    def test_unreachable_pll_frequency(self):
        self.expect_error(Arxml().set("Main", "McuTargetFrequency", 900000000), "/Main/McuTargetFrequency", "cannot reach")
        self.expect_error(Arxml("spc58").set("Main", "McuTargetFrequency", 2000000000), "/Main/McuTargetFrequency", "cannot reach")

    def test_notification_without_function_name(self):
        self.expect_error(Arxml().set("OneShot", "GptNotification", ""), "/OneShot/GptNotification", "has no function name")


if __name__ == "__main__":
    unittest.main()
```

`tests/config/aurix/Mcal.arxml`:

```xml id=t3-tests-config-aurix-mcal-arxml create=tests/config/aurix/Mcal.arxml
<?xml version="1.0" encoding="UTF-8"?>
<!-- MCAL lab test fixture configuration (aurix). The tests depend on it: do not edit. -->
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucConfig</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Mcu</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Mcu</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>McuModuleConfiguration</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Main</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuClockSettingId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTargetFrequency</DEFINITION-REF>
                      <VALUE>300000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTimerClockDivider</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Slow</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuClockSettingId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTargetFrequency</DEFINITION-REF>
                      <VALUE>200000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTimerClockDivider</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Port</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Port</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>PortConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>AuxLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>6</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>true</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_HIGH</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinOutputType</DEFINITION-REF>
                          <VALUE>OPEN_DRAIN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinPull</DEFINITION-REF>
                          <VALUE>UP</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Sense</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>8</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinPull</DEFINITION-REF>
                          <VALUE>DOWN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_Flex</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Flex</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>328</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT5</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>true</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_Bus</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus0</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>32</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus1</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>33</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus2</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>34</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus3</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>35</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Dio</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Dio</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>DioConfig</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Port0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>AuxLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>6</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Sense</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>8</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>FlexPort</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>20</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Flex</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>8</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>BusPort</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus0</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>0</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus1</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>1</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus2</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>2</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus3</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>3</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Nibble</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup/DioPortMask</DEFINITION-REF>
                          <VALUE>15</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup/DioPortOffset</DEFINITION-REF>
                          <VALUE>0</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Upper2</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup/DioPortMask</DEFINITION-REF>
                          <VALUE>12</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup/DioPortOffset</DEFINITION-REF>
                          <VALUE>2</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Gpt</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Gpt</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>GptChannelConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Task10ms</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>100000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>STM0_CMP0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>App_Gpt10msNotification</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>OneShot</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_ONESHOT</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>100000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>1000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>STM0_CMP1</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>Test_GptNotifyOneShot</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>NoNotif</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>100000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>STM1_CMP0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Cont</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>100000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>STM1_CMP1</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>Test_GptNotifyCont</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
```

`tests/config/aurix/board.json`:

```json id=t3-tests-config-aurix-board-json create=tests/config/aurix/board.json
{
  "leds": [
    {
      "name": "LockLed",
      "pin": "P00.5",
      "activeHigh": true
    },
    {
      "name": "AuxLed",
      "pin": "P00.6",
      "activeHigh": false
    }
  ],
  "switches": [
    {
      "name": "DoorSwitch",
      "pin": "P00.7",
      "pullsTo": "GND",
      "closed": false
    },
    {
      "name": "SenseSwitch",
      "pin": "P00.8",
      "pullsTo": "VDD",
      "closed": false
    }
  ]
}
```

`tests/config/spc58/Mcal.arxml`:

```xml id=t3-tests-config-spc58-mcal-arxml create=tests/config/spc58/Mcal.arxml
<?xml version="1.0" encoding="UTF-8"?>
<!-- MCAL lab test fixture configuration (spc58). The tests depend on it: do not edit. -->
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucConfig</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Mcu</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Mcu</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>McuModuleConfiguration</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Main</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuClockSettingId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTargetFrequency</DEFINITION-REF>
                      <VALUE>160000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTimerClockDivider</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Slow</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuClockSettingId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTargetFrequency</DEFINITION-REF>
                      <VALUE>80000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTimerClockDivider</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Port</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Port</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>PortConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>AuxLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>6</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>true</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_HIGH</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinOutputType</DEFINITION-REF>
                          <VALUE>OPEN_DRAIN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinPull</DEFINITION-REF>
                          <VALUE>UP</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Sense</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>8</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinPull</DEFINITION-REF>
                          <VALUE>DOWN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_Flex</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Flex</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>17</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_ALT1</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>true</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_Bus</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus0</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>32</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus1</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>33</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus2</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>34</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus3</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>35</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Dio</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Dio</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>DioConfig</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Port0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>AuxLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>6</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Sense</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>8</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>FlexPort</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Flex</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>1</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>BusPort</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus0</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>0</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus1</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>1</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus2</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>2</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Bus3</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>3</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Nibble</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup/DioPortMask</DEFINITION-REF>
                          <VALUE>15</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup/DioPortOffset</DEFINITION-REF>
                          <VALUE>0</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>Upper2</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup/DioPortMask</DEFINITION-REF>
                          <VALUE>12</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannelGroup/DioPortOffset</DEFINITION-REF>
                          <VALUE>2</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Gpt</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Gpt</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>GptChannelConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Task10ms</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>40000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>PIT_CH0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>App_Gpt10msNotification</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>OneShot</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>1</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_ONESHOT</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>40000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>1000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>PIT_CH1</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>Test_GptNotifyOneShot</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>NoNotif</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>2</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>40000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>PIT_CH2</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Cont</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>40000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>PIT_CH3</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>Test_GptNotifyCont</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
```

`tests/config/spc58/board.json`:

```json id=t3-tests-config-spc58-board-json create=tests/config/spc58/board.json
{
  "leds": [
    {
      "name": "LockLed",
      "pin": "PA5",
      "activeHigh": true
    },
    {
      "name": "AuxLed",
      "pin": "PA6",
      "activeHigh": false
    }
  ],
  "switches": [
    {
      "name": "DoorSwitch",
      "pin": "PA7",
      "pullsTo": "GND",
      "closed": false
    },
    {
      "name": "SenseSwitch",
      "pin": "PA8",
      "pullsTo": "VDD",
      "closed": false
    }
  ]
}
```

`config/aurix/Mcal.arxml`:

```xml id=t3-config-aurix-mcal-arxml create=config/aurix/Mcal.arxml
<?xml version="1.0" encoding="UTF-8"?>
<!-- MCAL lab configuration (aurix): door-lock application. Edit me (exercise step 7). -->
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucConfig</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Mcu</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Mcu</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>McuModuleConfiguration</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Main</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuClockSettingId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTargetFrequency</DEFINITION-REF>
                      <VALUE>300000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTimerClockDivider</DEFINITION-REF>
                      <VALUE>3</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Port</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Port</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>PortConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinPull</DEFINITION-REF>
                          <VALUE>UP</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Dio</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Dio</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>DioConfig</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Port0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Gpt</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Gpt</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>GptChannelConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Task10ms</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>100000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>STM0_CMP0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>App_Gpt10msNotification</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
```

`config/aurix/board.json`:

```json id=t3-config-aurix-board-json create=config/aurix/board.json
{
  "leds": [
    {
      "name": "LockLed",
      "pin": "P00.5",
      "activeHigh": true
    }
  ],
  "switches": [
    {
      "name": "DoorSwitch",
      "pin": "P00.7",
      "pullsTo": "GND",
      "closed": false
    }
  ]
}
```

`config/spc58/Mcal.arxml`:

```xml id=t3-config-spc58-mcal-arxml create=config/spc58/Mcal.arxml
<?xml version="1.0" encoding="UTF-8"?>
<!-- MCAL lab configuration (spc58): door-lock application. Edit me (exercise step 7). -->
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucConfig</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Mcu</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Mcu</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>McuModuleConfiguration</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Main</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuClockSettingId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTargetFrequency</DEFINITION-REF>
                      <VALUE>160000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/Lab/EcucDefs/Mcu/McuModuleConfiguration/McuClockSettingConfig/McuTimerClockDivider</DEFINITION-REF>
                      <VALUE>4</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Port</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Port</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>PortConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>PortContainer_0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer</DEFINITION-REF>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_OUT</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinLevelValue</DEFINITION-REF>
                          <VALUE>PORT_PIN_LEVEL_LOW</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirection</DEFINITION-REF>
                          <VALUE>PORT_PIN_IN</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinDirectionChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinInitialMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinMode</DEFINITION-REF>
                          <VALUE>PORT_PIN_MODE_DIO</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-BOOLEAN-PARAM-DEF">/AUTOSAR/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinModeChangeable</DEFINITION-REF>
                          <VALUE>false</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                        <ECUC-TEXTUAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Port/PortConfigSet/PortContainer/PortPin/PortPinPull</DEFINITION-REF>
                          <VALUE>UP</VALUE>
                        </ECUC-TEXTUAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Dio</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Dio</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>DioConfig</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Port0</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioPortId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                  <SUB-CONTAINERS>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>LockLed</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>5</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                    <ECUC-CONTAINER-VALUE>
                      <SHORT-NAME>DoorSwitch</SHORT-NAME>
                      <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel</DEFINITION-REF>
                      <PARAMETER-VALUES>
                        <ECUC-NUMERICAL-PARAM-VALUE>
                          <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Dio/DioConfig/DioPort/DioChannel/DioChannelId</DEFINITION-REF>
                          <VALUE>7</VALUE>
                        </ECUC-NUMERICAL-PARAM-VALUE>
                      </PARAMETER-VALUES>
                    </ECUC-CONTAINER-VALUE>
                  </SUB-CONTAINERS>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Gpt</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Gpt</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>GptChannelConfigSet</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>Task10ms</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelId</DEFINITION-REF>
                      <VALUE>0</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelMode</DEFINITION-REF>
                      <VALUE>GPT_CH_MODE_CONTINUOUS</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickFrequency</DEFINITION-REF>
                      <VALUE>40000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptChannelTickValueMax</DEFINITION-REF>
                      <VALUE>4294967295</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-ENUMERATION-PARAM-DEF">/Lab/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptHwChannel</DEFINITION-REF>
                      <VALUE>PIT_CH0</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                    <ECUC-TEXTUAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-FUNCTION-NAME-DEF">/AUTOSAR/EcucDefs/Gpt/GptChannelConfigSet/GptChannelConfiguration/GptNotification</DEFINITION-REF>
                      <VALUE>App_Gpt10msNotification</VALUE>
                    </ECUC-TEXTUAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
```

`config/spc58/board.json`:

```json id=t3-config-spc58-board-json create=config/spc58/board.json
{
  "leds": [
    {
      "name": "LockLed",
      "pin": "PA5",
      "activeHigh": true
    }
  ],
  "switches": [
    {
      "name": "DoorSwitch",
      "pin": "PA7",
      "pullsTo": "GND",
      "closed": false
    }
  ]
}
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t3-tests-test-gen-py t3-tests-config-aurix-mcal-arxml t3-tests-config-aurix-board-json t3-tests-config-spc58-mcal-arxml \
  t3-tests-config-spc58-board-json t3-config-aurix-mcal-arxml t3-config-aurix-board-json t3-config-spc58-mcal-arxml \
  t3-config-spc58-board-json
```

- [ ] **Step 2: Run the generator tests to see them fail**

```bash
python tests/test_gen.py
```

Expected: `ModuleNotFoundError: No module named 'gen_config'`.

- [ ] **Step 3: Write the API headers and the generator**

`mcal/include/Port.h`:

```c id=t3-mcal-include-port-h create=mcal/include/Port.h
/* Port.h - AUTOSAR R4.4 Port driver (lab subset). Module ID 124. */
#ifndef PORT_H
#define PORT_H

#include "Std_Types.h"

#define PORT_MODULE_ID 124u
#define PORT_INSTANCE_ID 0u

/* service IDs (SWS Port, R4.4) */
#define PORT_SID_INIT                   0x00u
#define PORT_SID_SET_PIN_DIRECTION      0x01u
#define PORT_SID_REFRESH_PORT_DIRECTION 0x02u
#define PORT_SID_SET_PIN_MODE           0x04u

/* development errors */
#define PORT_E_PARAM_PIN              0x0Au
#define PORT_E_DIRECTION_UNCHANGEABLE 0x0Bu
#define PORT_E_INIT_FAILED            0x0Cu
#define PORT_E_PARAM_INVALID_MODE     0x0Du
#define PORT_E_MODE_UNCHANGEABLE      0x0Eu
#define PORT_E_UNINIT                 0x0Fu
#define PORT_E_PARAM_POINTER          0x10u

typedef uint16 Port_PinType;       /* lab: hardware pin ID, port * 16 + pin */
typedef uint8  Port_PinModeType;   /* PORT_PIN_MODE_DIO or PORT_PIN_MODE_ALTn */

typedef enum {
    PORT_PIN_IN = 0,
    PORT_PIN_OUT = 1
} Port_PinDirectionType;

/* lab mode values: DIO = GPIO, ALTn = alternate function n (AURIX: ALT1..7, SPC58: SSS 1..15) */
#define PORT_PIN_MODE_DIO  ((Port_PinModeType)0u)
#define PORT_PIN_MODE_ALT(n) ((Port_PinModeType)(n))

/* lab extensions: pull and output driver */
#define PORT_PULL_NONE 0u
#define PORT_PULL_UP   1u
#define PORT_PULL_DOWN 2u

typedef struct {
    Port_PinType          Pin;                  /* hardware pin ID */
    Port_PinDirectionType Direction;            /* direction after Port_Init */
    Port_PinModeType      Mode;                 /* mode after Port_Init */
    uint8                 Level;                /* output level after Port_Init (STD_LOW/STD_HIGH) */
    uint8                 Pull;                 /* PORT_PULL_* */
    boolean               OpenDrain;
    boolean               DirectionChangeable;
    boolean               ModeChangeable;
    uint16                AllowedModes;         /* bit n set: mode n is allowed */
    uint32                InitReg;              /* AURIX: 5-bit PCx code; SPC58: complete MSCR value */
} Port_PinConfigType;

typedef struct {
    const Port_PinConfigType *Pins;
    uint16                    PinCount;
} Port_ConfigType;

#include "Port_Cfg.h"   /* generated: PortConf_PortPin_<Name> symbols */

void Port_Init(const Port_ConfigType *ConfigPtr);
void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction);
void Port_RefreshPortDirection(void);
void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode);

/* lab: forget the initialised state (tests call it between test cases) */
void Port_Lab_Reset(void);

#endif /* PORT_H */
```

`mcal/include/Dio.h`:

```c id=t3-mcal-include-dio-h create=mcal/include/Dio.h
/* Dio.h - AUTOSAR R4.4 DIO driver (lab subset). Module ID 120. */
#ifndef DIO_H
#define DIO_H

#include "Std_Types.h"

#define DIO_MODULE_ID 120u
#define DIO_INSTANCE_ID 0u

/* service IDs (SWS DIO, R4.4) */
#define DIO_SID_READ_CHANNEL        0x00u
#define DIO_SID_WRITE_CHANNEL       0x01u
#define DIO_SID_READ_PORT           0x02u
#define DIO_SID_WRITE_PORT          0x03u
#define DIO_SID_READ_CHANNEL_GROUP  0x04u
#define DIO_SID_WRITE_CHANNEL_GROUP 0x05u
#define DIO_SID_FLIP_CHANNEL        0x11u

/* development errors */
#define DIO_E_PARAM_INVALID_CHANNEL_ID 0x0Au
#define DIO_E_PARAM_INVALID_PORT_ID    0x14u
#define DIO_E_PARAM_INVALID_GROUP      0x1Fu
#define DIO_E_PARAM_POINTER            0x20u

typedef uint16 Dio_ChannelType;     /* lab: hardware pin ID, port * 16 + pin */
typedef uint8  Dio_PortType;        /* AURIX: port number (0, 2, 10 ... 33); SPC58: 0 = PA ... 7 = PH */
typedef uint8  Dio_LevelType;       /* STD_LOW / STD_HIGH */
typedef uint16 Dio_PortLevelType;   /* 16 pins per port */

typedef struct {
    Dio_PortLevelType mask;
    uint8             offset;
    Dio_PortType      port;
} Dio_ChannelGroupType;

#include "Dio_Cfg.h"   /* generated: DioConf_* symbols */

/* generated in Dio_Lcfg.c: the configured channels, ports and groups (used for DET checks) */
extern const Dio_ChannelType      Dio_ConfiguredChannels[];
extern const uint16               Dio_ConfiguredChannelCount;
extern const Dio_PortType         Dio_ConfiguredPorts[];
extern const uint8                Dio_ConfiguredPortCount;
extern const Dio_ChannelGroupType Dio_ChannelGroups[];
extern const uint8                Dio_ChannelGroupCount;

Dio_LevelType     Dio_ReadChannel(Dio_ChannelType ChannelId);
void              Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level);
Dio_PortLevelType Dio_ReadPort(Dio_PortType PortId);
void              Dio_WritePort(Dio_PortType PortId, Dio_PortLevelType Level);
Dio_PortLevelType Dio_ReadChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr);
void              Dio_WriteChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr, Dio_PortLevelType Level);
Dio_LevelType     Dio_FlipChannel(Dio_ChannelType ChannelId);

#endif /* DIO_H */
```

`mcal/include/Mcu.h`:

```c id=t3-mcal-include-mcu-h create=mcal/include/Mcu.h
/* Mcu.h - AUTOSAR R4.4 MCU driver (lab subset: clock only). Module ID 101. */
#ifndef MCU_H
#define MCU_H

#include "Std_Types.h"

#define MCU_MODULE_ID 101u
#define MCU_INSTANCE_ID 0u

/* service IDs (SWS MCU, R4.4) */
#define MCU_SID_INIT                0x00u
#define MCU_SID_INIT_CLOCK          0x02u
#define MCU_SID_DISTRIBUTE_PLL_CLOCK 0x03u
#define MCU_SID_GET_PLL_STATUS      0x04u

/* development errors */
#define MCU_E_PARAM_CONFIG    0x0Au
#define MCU_E_PARAM_CLOCK     0x0Bu
#define MCU_E_PLL_NOT_LOCKED  0x0Eu
#define MCU_E_UNINIT          0x0Fu
#define MCU_E_PARAM_POINTER   0x10u

typedef uint8 Mcu_ClockType;   /* clock setting ID */

typedef enum {
    MCU_PLL_LOCKED = 0,
    MCU_PLL_UNLOCKED = 1,
    MCU_PLL_STATUS_UNDEFINED = 2
} Mcu_PllStatusType;

/* one clock setting; the divider values are computed by the generator (tools/gen_config.py) */
typedef struct {
    Mcu_ClockType ClockSettingId;
    uint32        SystemClockHz;   /* PLL output the setting produces */
    uint32        TimerClockHz;    /* fSTM (AURIX) or fPER (SPC58) after Mcu_DistributePllClock */
#if defined(VMCU_AURIX)
    uint8         Ndiv;            /* SYSPLLCON0.NDIV: multiply by Ndiv + 1 */
    uint8         Pdiv;            /* SYSPLLCON0.PDIV: divide by Pdiv + 1 */
    uint8         K2div;           /* SYSPLLCON1.K2DIV: divide by K2div + 1 */
    uint8         StmDiv;          /* CCUCON0.STMDIV: fSTM = fSOURCE / StmDiv */
#elif defined(VMCU_SPC58)
    uint8         Prediv;          /* PLL0DV.PREDIV: divide by Prediv */
    uint8         Mfd;             /* PLL0DV.MFD: multiply by Mfd */
    uint8         Rfdphi;          /* PLL0DV.RFDPHI: divide by Rfdphi */
    uint8         PerDiv;          /* fPER = fSYS / PerDiv; MC_CGM_SC_DC0.DIV holds PerDiv - 1 */
#endif
} Mcu_ClockSettingConfigType;

typedef struct {
    const Mcu_ClockSettingConfigType *ClockSettings;   /* index = ClockSettingId */
    uint8                             ClockSettingCount;
} Mcu_ConfigType;

#include "Mcu_Cfg.h"   /* generated: McuConf_McuClockSettingConfig_<Name> symbols */

void              Mcu_Init(const Mcu_ConfigType *ConfigPtr);
Std_ReturnType    Mcu_InitClock(Mcu_ClockType ClockSetting);
Std_ReturnType    Mcu_DistributePllClock(void);
Mcu_PllStatusType Mcu_GetPllStatus(void);

void Mcu_Lab_Reset(void);

#endif /* MCU_H */
```

`mcal/include/Gpt.h`:

```c id=t3-mcal-include-gpt-h create=mcal/include/Gpt.h
/* Gpt.h - AUTOSAR R4.4 GPT driver (lab subset). Module ID 100. */
#ifndef GPT_H
#define GPT_H

#include "Std_Types.h"

#define GPT_MODULE_ID 100u
#define GPT_INSTANCE_ID 0u

/* service IDs (SWS GPT, R4.4) */
#define GPT_SID_INIT                 0x01u
#define GPT_SID_GET_TIME_ELAPSED     0x03u
#define GPT_SID_GET_TIME_REMAINING   0x04u
#define GPT_SID_START_TIMER          0x05u
#define GPT_SID_STOP_TIMER           0x06u
#define GPT_SID_ENABLE_NOTIFICATION  0x07u
#define GPT_SID_DISABLE_NOTIFICATION 0x08u

/* development errors */
#define GPT_E_UNINIT              0x0Au
#define GPT_E_BUSY                0x0Bu
#define GPT_E_ALREADY_INITIALIZED 0x0Du
#define GPT_E_INIT_FAILED         0x0Eu
#define GPT_E_PARAM_CHANNEL       0x14u
#define GPT_E_PARAM_VALUE         0x15u
#define GPT_E_PARAM_POINTER       0x16u

typedef uint8  Gpt_ChannelType;
typedef uint32 Gpt_ValueType;
typedef void (*Gpt_NotificationType)(void);

typedef enum {
    GPT_CH_MODE_CONTINUOUS = 0,
    GPT_CH_MODE_ONESHOT = 1
} Gpt_ChannelModeType;

typedef struct {
    Gpt_ChannelType      Channel;        /* = index in the channel table */
    uint8                HwChannel;      /* AURIX: 0 STM0_CMP0, 1 STM0_CMP1, 2 STM1_CMP0, 3 STM1_CMP1; SPC58: PIT channel 0..3 */
    Gpt_ChannelModeType  Mode;
    uint32               TickFrequency;  /* Hz, equals the timer clock */
    Gpt_ValueType        TickValueMax;
    Gpt_NotificationType Notification;   /* NULL_PTR if none configured */
} Gpt_ChannelConfigType;

typedef struct {
    const Gpt_ChannelConfigType *Channels;
    uint8                        ChannelCount;
} Gpt_ConfigType;

#include "Gpt_Cfg.h"   /* generated: GptConf_GptChannelConfiguration_<Name> symbols */

void          Gpt_Init(const Gpt_ConfigType *ConfigPtr);
void          Gpt_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value);
void          Gpt_StopTimer(Gpt_ChannelType Channel);
Gpt_ValueType Gpt_GetTimeElapsed(Gpt_ChannelType Channel);
Gpt_ValueType Gpt_GetTimeRemaining(Gpt_ChannelType Channel);
void          Gpt_EnableNotification(Gpt_ChannelType Channel);
void          Gpt_DisableNotification(Gpt_ChannelType Channel);

void Gpt_Lab_Reset(void);

#endif /* GPT_H */
```

`mcal/include/Mcal_Hw.h`:

```c id=t3-mcal-include-mcal-hw-h create=mcal/include/Mcal_Hw.h
/* Mcal_Hw.h - lab-internal interface between the generic part of each driver (Port.c, Dio.c, ...)
 * and its chip-specific part (aurix/Port_Hw.c or spc58/Port_Hw.c, ...).
 * The generic part does parameter checks, DET reports and state; the Hw part touches registers.
 * Only the Hw part may include vmcu.h. */
#ifndef MCAL_HW_H
#define MCAL_HW_H

#include "Port.h"
#include "Dio.h"
#include "Mcu.h"
#include "Gpt.h"

/* ---- Port ---- */
void Port_Hw_InitPin(const Port_PinConfigType *pin);   /* output level first, then InitReg */
void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode);

/* ---- Dio ---- */
Dio_LevelType     Dio_Hw_ReadChannel(Dio_ChannelType ch);
void              Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level);
Dio_LevelType     Dio_Hw_FlipChannel(Dio_ChannelType ch);   /* returns the level read back after the flip */
Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType port);
void              Dio_Hw_WritePortMasked(Dio_PortType port, Dio_PortLevelType level, Dio_PortLevelType mask);

/* ---- Mcu ---- */
void    Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs);
boolean Mcu_Hw_PllLocked(void);
void    Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs);   /* returns when the switch is complete */

/* ---- Gpt ---- */
void          Gpt_Hw_Init(const Gpt_ConfigType *cfg);   /* module on, interrupt routing, Irq_Install */
void          Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value);
void          Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch);
Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch);              /* ticks since the period started */
void          Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value);   /* ISR: ack, re-arm or stop */
void          Gpt_Lab_Isr(uint8 hwChannel);   /* generic part, called by the Hw part's ISRs */

#endif /* MCAL_HW_H */
```

`tools/gen_config.py`:

```python id=t3-tools-gen-config-py create=tools/gen_config.py
#!/usr/bin/env python3
"""gen_config.py - EcuC ARXML (Mcu, Port, Dio, Gpt) + board.json -> C configuration files.

Usage:
    python tools/gen_config.py --flavor aurix --arxml config/aurix/Mcal.arxml \
        --board config/aurix/board.json --out build/aurix/gen/app

Every configuration error is printed as `ERROR <ARXML path>: <message>`; the exit code is then 1
and no file is written. Standard library only.
"""
import argparse
import json
import os
import sys
import xml.etree.ElementTree as ET

# ----------------------------------------------------------------------------- flavour data
AURIX_PORTS = [0, 2, 10, 11, 13, 14, 15, 20, 21, 22, 23, 33]
GPT_HW = {
    "aurix": ["STM0_CMP0", "STM0_CMP1", "STM1_CMP0", "STM1_CMP1"],
    "spc58": ["PIT_CH0", "PIT_CH1", "PIT_CH2", "PIT_CH3"],
}
TOLERANCE = 0.005   # PLL target frequency must be reached within +/- 0.5 %


def pin_name(flavor, pin):
    if flavor == "aurix":
        return "P%02d.%d" % (pin // 16, pin % 16)
    return "P%s%d" % (chr(ord("A") + pin // 16), pin % 16)


def pin_by_name(flavor, name):
    try:
        if flavor == "aurix":
            port, idx = name[1:].split(".")
            port, idx = int(port), int(idx)
            if port in AURIX_PORTS and 0 <= idx <= 15:
                return port * 16 + idx
        else:
            port, idx = ord(name[1]) - ord("A"), int(name[2:])
            if name[0] == "P" and 0 <= port <= 7 and 0 <= idx <= 15:
                return port * 16 + idx
    except (ValueError, IndexError):
        pass
    return None


def pin_valid(flavor, pin):
    if flavor == "aurix":
        return 0 <= pin and pin // 16 in AURIX_PORTS
    return 0 <= pin < 128


def max_alt(flavor, pin):
    """Lab pin-capability table: highest alternate function the pin supports."""
    if flavor == "aurix":
        return 3 if pin // 16 in (0, 33) else 7
    return 4 if pin // 16 <= 3 else 2


def port_valid(flavor, port):
    return port in AURIX_PORTS if flavor == "aurix" else 0 <= port <= 7


# ----------------------------------------------------------------------------- PLL search
def pll_aurix(target):
    """fPLL = 20 MHz * (NDIV+1) / ((PDIV+1) * (K2DIV+1)), VCO = 20 MHz * (NDIV+1) / (PDIV+1) in 400..800 MHz."""
    best = None
    for pdiv in range(0, 8):
        for ndiv in range(0, 128):
            vco = 20e6 * (ndiv + 1) / (pdiv + 1)
            if not 400e6 <= vco <= 800e6:
                continue
            for k2 in range(0, 8):
                f = vco / (k2 + 1)
                err = abs(f - target) / target
                if best is None or err < best[0]:
                    best = (err, {"Ndiv": ndiv, "Pdiv": pdiv, "K2div": k2}, int(round(f)))
    return best


def pll_spc58(target):
    """fPHI = 40 MHz * MFD / (PREDIV * RFDPHI), VCO = 40 MHz * MFD / PREDIV in 600..1200 MHz."""
    best = None
    for prediv in range(1, 8):
        for mfd in range(8, 128):
            vco = 40e6 * mfd / prediv
            if not 600e6 <= vco <= 1200e6:
                continue
            for rfd in range(1, 64):
                f = vco / rfd
                err = abs(f - target) / target
                if best is None or err < best[0]:
                    best = (err, {"Prediv": prediv, "Mfd": mfd, "Rfdphi": rfd}, int(round(f)))
    return best


# ----------------------------------------------------------------------------- ARXML reading
class Container:
    def __init__(self, name, definition, path):
        self.name = name
        self.definition = definition   # last element of DEFINITION-REF
        self.path = path
        self.params = {}               # parameter name -> list of string values
        self.subs = []

    def has(self, param):
        return param in self.params

    def value(self, param):
        return self.params[param][0]

    def values(self, param):
        return self.params.get(param, [])

    def children(self, definition):
        return [c for c in self.subs if c.definition == definition]


def strip_ns(tag):
    return tag.split("}", 1)[-1]


def child(el, name):
    for c in el:
        if strip_ns(c.tag) == name:
            return c
    return None


def children(el, name):
    return [c for c in el if strip_ns(c.tag) == name]


def read_container(el, parent_path):
    name = child(el, "SHORT-NAME").text.strip()
    definition = child(el, "DEFINITION-REF").text.strip().split("/")[-1]
    c = Container(name, definition, parent_path + "/" + name)
    pv = child(el, "PARAMETER-VALUES")
    if pv is not None:
        for p in pv:
            pname = child(p, "DEFINITION-REF").text.strip().split("/")[-1]
            v = child(p, "VALUE")
            c.params.setdefault(pname, []).append("" if v is None or v.text is None else v.text.strip())
    subs = child(el, "SUB-CONTAINERS")
    if subs is not None:
        for s in children(subs, "ECUC-CONTAINER-VALUE"):
            c.subs.append(read_container(s, c.path))
    return c


def read_arxml(path):
    root = ET.parse(path).getroot()
    modules = {}
    for pkg in root.iter():
        if strip_ns(pkg.tag) != "AR-PACKAGE":
            continue
        pkg_name = child(pkg, "SHORT-NAME").text.strip()
        elements = child(pkg, "ELEMENTS")
        if elements is None:
            continue
        for mod in children(elements, "ECUC-MODULE-CONFIGURATION-VALUES"):
            mname = child(mod, "SHORT-NAME").text.strip()
            top = Container(mname, mname, "/" + pkg_name + "/" + mname)
            conts = child(mod, "CONTAINERS")
            if conts is not None:
                for c in children(conts, "ECUC-CONTAINER-VALUE"):
                    top.subs.append(read_container(c, top.path))
            modules[mname] = top
    return modules


def walk(c, definition):
    """All containers below c (any depth) with the given definition."""
    found = []
    for s in c.subs:
        if s.definition == definition:
            found.append(s)
        found.extend(walk(s, definition))
    return found


# ----------------------------------------------------------------------------- generator
class Gen:
    def __init__(self, flavor, arxml, board):
        self.flavor = flavor
        self.arxml = arxml
        self.board_path = board
        self.errors = []
        self.files = {}

    def error(self, path, msg):
        self.errors.append("ERROR %s: %s" % (path, msg))

    def need(self, c, param):
        if not c.has(param) or c.value(param) == "":
            self.error(c.path + "/" + param, "missing parameter %s" % param)
            return None
        return c.value(param)

    def need_int(self, c, param):
        v = self.need(c, param)
        if v is None:
            return None
        try:
            return int(v, 0)
        except ValueError:
            self.error(c.path + "/" + param, "%s must be an integer, got '%s'" % (param, v))
            return None

    def header(self, name):
        return "/* %s - generated by tools/gen_config.py from %s. Do not edit. */\n" % (
            name, os.path.basename(self.arxml))

    # ---------------------------------------------------------------- Mcu
    def gen_mcu(self, mod):
        settings = []
        for c in walk(mod, "McuClockSettingConfig"):
            sid = self.need_int(c, "McuClockSettingId")
            target = self.need_int(c, "McuTargetFrequency")
            div = self.need_int(c, "McuTimerClockDivider")
            if None in (sid, target, div):
                continue
            lo, hi = (1, 15) if self.flavor == "aurix" else (1, 16)
            if not lo <= div <= hi:
                self.error(c.path + "/McuTimerClockDivider", "divider %d is outside %d..%d" % (div, lo, hi))
                continue
            best = pll_aurix(target) if self.flavor == "aurix" else pll_spc58(target)
            if best is None or best[0] > TOLERANCE:
                near = "" if best is None else " (nearest: %d Hz)" % best[2]
                self.error(c.path + "/McuTargetFrequency",
                           "the PLL cannot reach %d Hz within 0.5 %% using legal divider values%s" % (target, near))
                continue
            settings.append({"name": c.name, "path": c.path, "id": sid, "sys": best[2],
                             "timer": best[2] // div, "div": div, "regs": best[1]})
        settings.sort(key=lambda s: s["id"])
        ids = [s["id"] for s in settings]
        for i, s in enumerate(settings):
            if ids.count(s["id"]) > 1:
                self.error(s["path"] + "/McuClockSettingId", "duplicate McuClockSettingId %d" % s["id"])
            elif s["id"] != i:
                self.error(s["path"] + "/McuClockSettingId",
                           "McuClockSettingId values must be 0..%d without gaps (they index the table)" % (len(settings) - 1))
        self.mcu = settings
        h = self.header("Mcu_Cfg.h") + "#ifndef MCU_CFG_H\n#define MCU_CFG_H\n\n"
        for s in settings:
            h += "#define McuConf_McuClockSettingConfig_%s ((Mcu_ClockType)%du)   /* %d Hz, timer %d Hz */\n" % (
                s["name"], s["id"], s["sys"], s["timer"])
        h += "\nextern const Mcu_ConfigType Mcu_Config;\n\n#endif\n"
        c = self.header("Mcu_PBcfg.c") + '#include "Mcu.h"\n\nstatic const Mcu_ClockSettingConfigType Mcu_ClockSettings[] = {\n'
        for s in settings:
            r = s["regs"]
            if self.flavor == "aurix":
                enc = "%du, %du, %du, %du" % (r["Ndiv"], r["Pdiv"], r["K2div"], s["div"])
                note = "Ndiv, Pdiv, K2div, StmDiv"
            else:
                enc = "%du, %du, %du, %du" % (r["Prediv"], r["Mfd"], r["Rfdphi"], s["div"])
                note = "Prediv, Mfd, Rfdphi, PerDiv"
            c += "    { %du, %du, %du, %s },   /* %s: id, SystemClockHz, TimerClockHz, %s */\n" % (
                s["id"], s["sys"], s["timer"], enc, s["name"], note)
        c += "};\n\nconst Mcu_ConfigType Mcu_Config = { Mcu_ClockSettings, %du };\n" % len(settings)
        self.files["Mcu_Cfg.h"] = h
        self.files["Mcu_PBcfg.c"] = c

    # ---------------------------------------------------------------- Port
    def mode_value(self, path, text):
        if text == "PORT_PIN_MODE_DIO":
            return 0
        if text.startswith("PORT_PIN_MODE_ALT"):
            try:
                n = int(text[len("PORT_PIN_MODE_ALT"):])
                if 1 <= n <= 15:
                    return n
            except ValueError:
                pass
        self.error(path, "unknown mode '%s' (PORT_PIN_MODE_DIO or PORT_PIN_MODE_ALT1..ALT15)" % text)
        return None

    def gen_port(self, mod):
        pins = []
        seen = {}
        for c in walk(mod, "PortPin"):
            pid = self.need_int(c, "PortPinId")
            direction = self.need(c, "PortPinDirection")
            init_mode = self.need(c, "PortPinInitialMode")
            if None in (pid, direction, init_mode):
                continue
            ok = True
            if pid in seen:
                self.error(c.path + "/PortPinId", "duplicate PortPinId %d (also used by %s)" % (pid, seen[pid]))
                ok = False
            seen.setdefault(pid, c.path)
            if not pin_valid(self.flavor, pid):
                self.error(c.path + "/PortPinId", "pin %d does not exist on this %s (lab pin ID = port * 16 + pin)" % (pid, self.flavor))
                continue
            if direction not in ("PORT_PIN_IN", "PORT_PIN_OUT"):
                self.error(c.path + "/PortPinDirection", "must be PORT_PIN_IN or PORT_PIN_OUT, got '%s'" % direction)
                continue
            modes = []
            for m in c.values("PortPinMode") or ["PORT_PIN_MODE_DIO"]:
                v = self.mode_value(c.path + "/PortPinMode", m)
                if v is None:
                    ok = False
                    continue
                if v > max_alt(self.flavor, pid):
                    self.error(c.path + "/PortPinMode", "%s does not support %s (lab pin capabilities: up to ALT%d)" % (
                        pin_name(self.flavor, pid), m, max_alt(self.flavor, pid)))
                    ok = False
                modes.append(v)
            mode = self.mode_value(c.path + "/PortPinInitialMode", init_mode)
            if mode is None:
                continue
            if mode not in modes:
                self.error(c.path + "/PortPinInitialMode", "%s is not one of the PortPinMode values" % init_mode)
                ok = False
            level = 0
            if direction == "PORT_PIN_OUT":
                lv = c.values("PortPinLevelValue")
                if not lv or lv[0] == "":
                    self.error(c.path + "/PortPinLevelValue", "an output pin needs PortPinLevelValue (PORT_PIN_LEVEL_HIGH or PORT_PIN_LEVEL_LOW)")
                    ok = False
                elif lv[0] not in ("PORT_PIN_LEVEL_HIGH", "PORT_PIN_LEVEL_LOW"):
                    self.error(c.path + "/PortPinLevelValue", "must be PORT_PIN_LEVEL_HIGH or PORT_PIN_LEVEL_LOW")
                    ok = False
                else:
                    level = 1 if lv[0] == "PORT_PIN_LEVEL_HIGH" else 0
            pull = (c.values("PortPinPull") or ["NONE"])[0]
            if pull not in ("NONE", "UP", "DOWN"):
                self.error(c.path + "/PortPinPull", "must be NONE, UP or DOWN")
                ok = False
            otype = (c.values("PortPinOutputType") or ["PUSH_PULL"])[0]
            if otype not in ("PUSH_PULL", "OPEN_DRAIN"):
                self.error(c.path + "/PortPinOutputType", "must be PUSH_PULL or OPEN_DRAIN")
                ok = False
            if not ok:
                continue
            pins.append({
                "name": c.name, "id": pid, "out": direction == "PORT_PIN_OUT", "mode": mode, "level": level,
                "pull": pull, "od": otype == "OPEN_DRAIN",
                "dirch": (c.values("PortPinDirectionChangeable") or ["false"])[0].lower() in ("true", "1"),
                "modech": (c.values("PortPinModeChangeable") or ["false"])[0].lower() in ("true", "1"),
                "allowed": sum(1 << m for m in set(modes)),
            })
        self.port_pins = {p["id"]: p for p in pins}
        h = self.header("Port_Cfg.h") + "#ifndef PORT_CFG_H\n#define PORT_CFG_H\n\n"
        for p in pins:
            h += "#define PortConf_PortPin_%s ((Port_PinType)%du)   /* %s */\n" % (p["name"], p["id"], pin_name(self.flavor, p["id"]))
        h += "\nextern const Port_ConfigType Port_Config;\n\n#endif\n"
        c = self.header("Port_PBcfg.c") + '#include "Port.h"\n\n'
        c += "/* Pin, Direction, Mode, Level, Pull, OpenDrain, DirectionChangeable, ModeChangeable, AllowedModes, InitReg */\n"
        c += "static const Port_PinConfigType Port_Pins[] = {\n"
        for p in pins:
            c += "    { %du, %s, %du, %s, %s, %s, %s, %s, 0x%04Xu, 0x%08Xu },   /* %s %s: %s */\n" % (
                p["id"], "PORT_PIN_OUT" if p["out"] else "PORT_PIN_IN", p["mode"], "STD_HIGH" if p["level"] else "STD_LOW",
                "PORT_PULL_" + p["pull"], "TRUE" if p["od"] else "FALSE", "TRUE" if p["dirch"] else "FALSE",
                "TRUE" if p["modech"] else "FALSE", p["allowed"], self.init_reg(p), p["name"],
                pin_name(self.flavor, p["id"]), self.init_note(p))
        c += "};\n\nconst Port_ConfigType Port_Config = { Port_Pins, %du };\n" % len(pins)
        self.files["Port_Cfg.h"] = h
        self.files["Port_PBcfg.c"] = c

    def init_reg(self, p):
        if self.flavor == "aurix":
            if p["out"]:
                return 0x10 | (0x08 if p["od"] else 0) | (p["mode"] & 7)
            return {"NONE": 0x00, "DOWN": 0x01, "UP": 0x02}[p["pull"]]
        v = 1 << 19                                            # IBE: the pad can always be read back
        v |= {"NONE": 0, "DOWN": 1 << 16, "UP": (1 << 16) | (1 << 17)}[p["pull"]]
        if p["out"]:
            v |= (1 << 25) | (p["mode"] & 0xF) | ((1 << 24) if p["od"] else 0)
        return v

    def init_note(self, p):
        r = self.init_reg(p)
        if self.flavor == "aurix":
            return "PCx = 0x%02X" % r
        bits = [n for n, b in (("OBE", 25), ("ODE", 24), ("IBE", 19), ("PUS", 17), ("PUE", 16)) if r & (1 << b)]
        return "MSCR = %s, SSS = %d" % ("|".join(bits), r & 0xF)

    # ---------------------------------------------------------------- Dio
    def gen_dio(self, mod):
        channels, ports, groups = [], [], []
        port_ids = {}
        for pc in walk(mod, "DioPort"):
            pid = self.need_int(pc, "DioPortId")
            if pid is None:
                continue
            if not port_valid(self.flavor, pid):
                self.error(pc.path + "/DioPortId", "port %d does not exist on this %s" % (pid, self.flavor))
                continue
            if pid in port_ids:
                self.error(pc.path + "/DioPortId", "duplicate DioPortId %d (also used by %s)" % (pid, port_ids[pid]))
                continue
            port_ids[pid] = pc.path
            ports.append({"name": pc.name, "id": pid})
            chan_ids = {}
            for cc in pc.children("DioChannel"):
                cid = self.need_int(cc, "DioChannelId")
                if cid is None:
                    continue
                if cid in chan_ids:
                    self.error(cc.path + "/DioChannelId", "duplicate DioChannelId %d in this port (also used by %s)" % (cid, chan_ids[cid]))
                    continue
                chan_ids[cid] = cc.path
                pin = pid * 16 + cid
                if not 0 <= cid <= 15 or pin not in self.port_pins:
                    self.error(cc.path + "/DioChannelId", "no PortPin is configured for %s (PortPinId %d)" % (
                        pin_name(self.flavor, pin) if 0 <= cid <= 15 else "channel %d" % cid, pin))
                    continue
                channels.append({"name": cc.name, "pin": pin})
            for gc in pc.children("DioChannelGroup"):
                mask = self.need_int(gc, "DioPortMask")
                off = self.need_int(gc, "DioPortOffset")
                if None in (mask, off):
                    continue
                low = (mask & -mask).bit_length() - 1 if mask else -1
                contiguous = mask != 0 and ((mask >> low) & ((mask >> low) + 1)) == 0
                if not contiguous or low != off or mask > 0xFFFF:
                    self.error(gc.path + "/DioPortMask", "mask 0x%X with offset %d is not a contiguous run of bits starting at the offset" % (mask, off))
                    continue
                groups.append({"name": gc.name, "mask": mask, "off": off, "port": pid})
        h = self.header("Dio_Cfg.h") + "#ifndef DIO_CFG_H\n#define DIO_CFG_H\n\n"
        for ch in channels:
            h += "#define DioConf_DioChannel_%s ((Dio_ChannelType)%du)   /* %s */\n" % (ch["name"], ch["pin"], pin_name(self.flavor, ch["pin"]))
        for p in ports:
            h += "#define DioConf_DioPort_%s ((Dio_PortType)%du)\n" % (p["name"], p["id"])
        for i, g in enumerate(groups):
            h += "#define DioConf_DioChannelGroup_%s (&Dio_ChannelGroups[%d])   /* mask 0x%04X, offset %d */\n" % (g["name"], i, g["mask"], g["off"])
        h += "\n#endif\n"
        c = self.header("Dio_Lcfg.c") + '#include "Dio.h"\n\n'
        c += "const Dio_ChannelType Dio_ConfiguredChannels[] = { %s };\n" % (", ".join("%du" % ch["pin"] for ch in channels) or "0u")
        c += "const uint16 Dio_ConfiguredChannelCount = %du;\n\n" % len(channels)
        c += "const Dio_PortType Dio_ConfiguredPorts[] = { %s };\n" % (", ".join("%du" % p["id"] for p in ports) or "0u")
        c += "const uint8 Dio_ConfiguredPortCount = %du;\n\n" % len(ports)
        c += "const Dio_ChannelGroupType Dio_ChannelGroups[] = {\n"
        c += "".join("    { 0x%04Xu, %du, %du },   /* %s */\n" % (g["mask"], g["off"], g["port"], g["name"]) for g in groups) or "    { 0u, 0u, 0u }\n"
        c += "};\nconst uint8 Dio_ChannelGroupCount = %du;\n" % len(groups)
        self.files["Dio_Cfg.h"] = h
        self.files["Dio_Lcfg.c"] = c

    # ---------------------------------------------------------------- Gpt
    def gen_gpt(self, mod):
        chans = []
        ids, hws = {}, {}
        timer_hz = self.mcu[0]["timer"] if self.mcu else None
        for c in walk(mod, "GptChannelConfiguration"):
            cid = self.need_int(c, "GptChannelId")
            mode = self.need(c, "GptChannelMode")
            freq = self.need_int(c, "GptChannelTickFrequency")
            vmax = self.need_int(c, "GptChannelTickValueMax")
            hw = self.need(c, "GptHwChannel")
            if None in (cid, mode, freq, vmax, hw):
                continue
            ok = True
            if cid in ids:
                self.error(c.path + "/GptChannelId", "duplicate GptChannelId %d (also used by %s)" % (cid, ids[cid]))
                ok = False
            ids.setdefault(cid, c.path)
            if mode not in ("GPT_CH_MODE_CONTINUOUS", "GPT_CH_MODE_ONESHOT"):
                self.error(c.path + "/GptChannelMode", "mode '%s' is not supported (GPT_CH_MODE_CONTINUOUS or GPT_CH_MODE_ONESHOT)" % mode)
                ok = False
            if timer_hz is not None and freq != timer_hz:
                self.error(c.path + "/GptChannelTickFrequency",
                           "%d Hz differs from the timer clock %d Hz (Mcu clock setting %s); the timer has no per-channel prescaler" % (
                               freq, timer_hz, self.mcu[0]["name"]))
                ok = False
            if not 1 <= vmax <= 0xFFFFFFFF:
                self.error(c.path + "/GptChannelTickValueMax", "%d does not fit the 32-bit timer" % vmax)
                ok = False
            if hw not in GPT_HW[self.flavor]:
                self.error(c.path + "/GptHwChannel", "'%s' is not a timer channel of this %s (%s)" % (hw, self.flavor, ", ".join(GPT_HW[self.flavor])))
                ok = False
            elif hw in hws:
                self.error(c.path + "/GptHwChannel", "%s is already used by %s" % (hw, hws[hw]))
                ok = False
            else:
                hws[hw] = c.path
            notif = None
            if c.has("GptNotification"):
                notif = c.value("GptNotification")
                if notif == "":
                    self.error(c.path + "/GptNotification", "notification is configured but has no function name")
                    ok = False
            if ok:
                chans.append({"name": c.name, "path": c.path, "id": cid, "hw": GPT_HW[self.flavor].index(hw), "hwname": hw,
                              "mode": mode, "freq": freq, "max": vmax, "notif": notif})
        chans.sort(key=lambda ch: ch["id"])
        for i, ch in enumerate(chans):
            if ch["id"] != i:
                self.error(ch["path"] + "/GptChannelId", "GptChannelId values must be 0..%d without gaps (they index the table)" % (len(chans) - 1))
        h = self.header("Gpt_Cfg.h") + "#ifndef GPT_CFG_H\n#define GPT_CFG_H\n\n"
        for ch in chans:
            h += "#define GptConf_GptChannelConfiguration_%s ((Gpt_ChannelType)%du)   /* %s */\n" % (ch["name"], ch["id"], ch["hwname"])
            h += "#define GptConf_TickFrequency_%s %du   /* lab: ticks per second */\n" % (ch["name"], ch["freq"])
        h += "\n"
        for n in sorted({ch["notif"] for ch in chans if ch["notif"]}):
            h += "void %s(void);\n" % n
        h += "\nextern const Gpt_ConfigType Gpt_Config;\n\n#endif\n"
        c = self.header("Gpt_PBcfg.c") + '#include "Gpt.h"\n\n'
        c += "/* Channel, HwChannel, Mode, TickFrequency, TickValueMax, Notification */\n"
        c += "static const Gpt_ChannelConfigType Gpt_Channels[] = {\n"
        for ch in chans:
            c += "    { %du, %du, %s, %du, %du, %s },   /* %s on %s */\n" % (
                ch["id"], ch["hw"], ch["mode"], ch["freq"], ch["max"], ch["notif"] or "NULL_PTR", ch["name"], ch["hwname"])
        c += "};\n\nconst Gpt_ConfigType Gpt_Config = { Gpt_Channels, %du };\n" % len(chans)
        self.files["Gpt_Cfg.h"] = h
        self.files["Gpt_PBcfg.c"] = c

    # ---------------------------------------------------------------- board
    def gen_board(self):
        with open(self.board_path, encoding="utf-8") as f:
            board = json.load(f)
        items = []
        for led in board.get("leds", []):
            pin = pin_by_name(self.flavor, led["pin"])
            if pin is None:
                self.error(self.board_path + "/leds/" + led["name"], "unknown pin '%s'" % led["pin"])
                continue
            items.append((pin, "VMCU_BOARD_LED", 1 if led.get("activeHigh", True) else 0, 0, led["name"]))
        for sw in board.get("switches", []):
            pin = pin_by_name(self.flavor, sw["pin"])
            if pin is None:
                self.error(self.board_path + "/switches/" + sw["name"], "unknown pin '%s'" % sw["pin"])
                continue
            items.append((pin, "VMCU_BOARD_SWITCH", 1 if sw.get("pullsTo", "GND") == "VDD" else 0,
                          1 if sw.get("closed", False) else 0, sw["name"]))
        h = "/* Board_Cfg.h - generated by tools/gen_config.py from %s. Do not edit. */\n" % os.path.basename(self.board_path)
        h += '#ifndef BOARD_CFG_H\n#define BOARD_CFG_H\n\n#include "vmcu.h"\n\n'
        h += "extern const Vmcu_BoardItem Board_Items[];\nextern const uint16_t       Board_Count;\n\n#endif\n"
        c = "/* Board_Cfg.c - generated by tools/gen_config.py from %s. Do not edit. */\n" % os.path.basename(self.board_path)
        c += '#include "Board_Cfg.h"\n\nconst Vmcu_BoardItem Board_Items[] = {\n'
        c += "".join('    { %du, %s, %du, %du, "%s" },   /* %s */\n' % (p, k, a, cl, n, pin_name(self.flavor, p)) for p, k, a, cl, n in items)
        c += "};\nconst uint16_t Board_Count = %du;\n" % len(items)
        self.files["Board_Cfg.h"] = h
        self.files["Board_Cfg.c"] = c

    def run(self):
        try:
            modules = read_arxml(self.arxml)
        except (ET.ParseError, OSError, AttributeError) as e:
            self.error(self.arxml, "cannot read the ARXML: %s" % e)
            return
        self.mcu, self.port_pins = [], {}
        for name in ("Mcu", "Port", "Dio", "Gpt"):
            if name not in modules:
                self.error(self.arxml, "no ECUC-MODULE-CONFIGURATION-VALUES with SHORT-NAME %s" % name)
        if self.errors:
            return
        self.gen_mcu(modules["Mcu"])
        self.gen_port(modules["Port"])
        self.gen_dio(modules["Dio"])
        self.gen_gpt(modules["Gpt"])
        self.gen_board()


def main(argv=None):
    ap = argparse.ArgumentParser(description="EcuC ARXML -> MCAL configuration C files")
    ap.add_argument("--flavor", required=True, choices=["aurix", "spc58"])
    ap.add_argument("--arxml", required=True)
    ap.add_argument("--board", required=True)
    ap.add_argument("--out", required=True)
    args = ap.parse_args(argv)
    g = Gen(args.flavor, args.arxml, args.board)
    g.run()
    if g.errors:
        for e in g.errors:
            print(e)
        return 1
    os.makedirs(args.out, exist_ok=True)
    for name, text in g.files.items():
        with open(os.path.join(args.out, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print("generated %d files in %s" % (len(g.files), args.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t3-mcal-include-port-h t3-mcal-include-dio-h t3-mcal-include-mcu-h t3-mcal-include-gpt-h \
  t3-mcal-include-mcal-hw-h t3-tools-gen-config-py
```

- [ ] **Step 4: Run the generator tests and one generation per flavour**

```bash
python tests/test_gen.py
python tools/gen_config.py --flavor aurix --arxml tests/config/aurix/Mcal.arxml --board tests/config/aurix/board.json --out build/aurix/gen/test
python tools/gen_config.py --flavor spc58 --arxml tests/config/spc58/Mcal.arxml --board tests/config/spc58/board.json --out build/spc58/gen/test
```

Expected: `Ran 17 tests` and `OK`; then `generated 10 files in build/aurix/gen/test` and the same for spc58. Spot checks:
- `build/aurix/gen/test/Mcu_PBcfg.c` contains `{ 0u, 300000000u, 100000000u, 29u, 0u, 1u, 3u },   /* Main: ...`
- `build/spc58/gen/test/Mcu_PBcfg.c` contains `{ 0u, 160000000u, 40000000u, 1u, 16u, 4u, 4u },   /* Main: ...`
- `build/aurix/gen/test/Port_PBcfg.c` contains `/* AuxLed P00.6: PCx = 0x18 */`; `build/spc58/gen/test/Port_PBcfg.c` contains `/* DoorSwitch PA7: MSCR = IBE|PUS|PUE, SSS = 0 */`.

- [ ] **Step 5: Commit**

```bash
rtk git add mcal/include tools/gen_config.py tests/test_gen.py tests/config config
rtk git commit -m "feat(mcal-lab): header API R4.4, bo sinh cau hinh ARXML -> C co kiem tra, cau hinh mau" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 4: Build driver, test suites, learner skeletons and the door-lock app

The test suites come before the reference drivers (Task 5): here they run against the skeletons and fail cleanly, which is also exactly what a learner sees at step 0.

**Files:**
- Create: `tools/build.py`; `tests/lab_test.h`, `tests/test_port.c`, `tests/test_dio.c`, `tests/test_mcu.c`, `tests/test_gpt.c`, `tests/test_app.c`; `mcal/src/Port.c`, `Dio.c`, `Mcu.c`, `Gpt.c`, `mcal/src/aurix/{Port,Dio,Mcu,Gpt}_Hw.c`, `mcal/src/spc58/{Port,Dio,Mcu,Gpt}_Hw.c`; `app/App.h`, `app/App.c`, `app/DoorLock.h`, `app/DoorLock.c`, `app/main.c`

**Interfaces:**
- Consumes: everything from Tasks 1–3.
- Produces:
  - `python tools/build.py test|run|gen|app --flavor aurix|spc58 [--ref] [--step N] [--ms N]`. `test` prints the runner's lines, then source checks (`PASS  [1] Src   drivers_use_vmcu_macros_for_registers`, `PASS  [5] Src   app_has_no_chip_specific_symbols`), then (step ≥ 7) `Step 7 · Gen: 17/17 passed`, then `RESULT (<flavor>[, reference]): p/t passed`; exit 0 only if all pass. Test exe: `build/<F>/tests.exe`; app: `build/<F>/app.exe`. `--ref` links `mcal/reference/*.c` + `mcal/reference/<F>/*.c` instead of `mcal/src`.
  - `lab_test.h`: `Lab_Fresh()`, `Lab_RunToMs(ms)`.
  - `app/App.h`: `App_Init()`, `App_Gpt10msNotification()`; `DoorLock_Init()`, `DoorLock_MainFunction()`.
  - The Gpt test defines `Test_GptNotifyOneShot` and `Test_GptNotifyCont` (named in the fixture ARXML).

- [ ] **Step 1: Write the build driver and the test suites**

`tools/build.py`:

```python id=t4-tools-build-py create=tools/build.py
#!/usr/bin/env python3
"""build.py - MCAL lab build driver: generate -> compile -> link -> run.

    python tools/build.py test --flavor aurix [--ref] [--step N]   build and run the tests
    python tools/build.py run  --flavor aurix [--ref] [--ms N]     build and run the door-lock app (no pacing)
    python tools/build.py gen  --flavor aurix                      run the configuration generator only
    python tools/build.py app  --flavor aurix [--ref]              build build/<flavor>/app.exe only

--ref links mcal/reference instead of your drivers in mcal/src.
--step N runs only the tests of exercise steps 0..N.
Needs clang and Python 3 (standard library only).
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = ".exe" if os.name == "nt" else ""
TEST_TIMEOUT_S = 120

# register fields of both flavours: drivers may only reach them through the VMCU_* macros
REG_FIELDS = ("OUT|OMR|IOCR|IN|TIM0|CMP|CMCON|ICR|ISCR|STMSR|OSCCON|SYSPLLCON0|SYSPLLCON1|SYSPLLSTAT|CCUCON0|"
              "MSCR|GPDO|GPDI|MCR|LDVAL|CVAL|TCTRL|TFLG|PSR|PLL0DV|PLL0SR|GS|MCTL|DRUN_MC|SC_DC0")
# symbols that only exist in one flavour: the application must not use any of them
FLAVOR_SYMBOLS = (r"\b(P\d\d|STM[01]|SRC|SCU|SIUL2|PIT|INTC|PLLDIG|MC_ME|MC_CGM|VMCU_AURIX|VMCU_SPC58|"
                  r"Vmcu_Aurix\w*|Vmcu_Spc58\w*|IRQ_STM\w*|IRQ_PIT\w*|PORT_PC_\w+|SIUL2_\w+|PORT_OMR_\w+|PORT_IOCR_\w+)\b")


def rel(p):
    return os.path.relpath(p, ROOT)


def gen(flavor, kind):
    """kind 'app' uses config/<flavor>, kind 'test' uses the fixture in tests/config/<flavor>."""
    src = os.path.join(ROOT, "config" if kind == "app" else os.path.join("tests", "config"), flavor)
    out = os.path.join(ROOT, "build", flavor, "gen", kind)
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_config.py"), "--flavor", flavor,
                        "--arxml", os.path.join(src, "Mcal.arxml"), "--board", os.path.join(src, "board.json"),
                        "--out", out])
    if r.returncode != 0:
        sys.exit("configuration generator failed (%s)" % rel(os.path.join(src, "Mcal.arxml")))
    return out


def driver_sources(flavor, ref):
    base = os.path.join(ROOT, "mcal", "reference" if ref else "src")
    return sorted(glob.glob(os.path.join(base, "*.c"))) + sorted(glob.glob(os.path.join(base, flavor, "*.c")))


def compile_exe(flavor, ref, sources, includes, out):
    cmd = ["clang", "-std=c99", "-Wall", "-Wextra", "-D_CRT_SECURE_NO_WARNINGS", "-DVMCU_" + flavor.upper()]
    if ref:
        cmd.append("-Werror")
    cmd += ["-I" + i for i in includes] + sources + ["-o", out]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    r = subprocess.run(cmd, cwd=ROOT)
    if r.returncode != 0:
        sys.exit("compile failed")


def common(flavor, ref, gendir):
    sources = [os.path.join(ROOT, "vmcu", "vmcu.c")] + sorted(glob.glob(os.path.join(ROOT, "vmcu", flavor, "*.c")))
    sources += [os.path.join(ROOT, "det", "Det.c")] + driver_sources(flavor, ref) + sorted(glob.glob(os.path.join(gendir, "*.c")))
    includes = [os.path.join(ROOT, d) for d in ("vmcu", "det", os.path.join("mcal", "include"), "app")] + [gendir]
    return sources, includes


def build_app(flavor, ref):
    gendir = gen(flavor, "app")
    sources, includes = common(flavor, ref, gendir)
    sources += sorted(glob.glob(os.path.join(ROOT, "app", "*.c")))
    out = os.path.join(ROOT, "build", flavor, "app" + EXE)
    compile_exe(flavor, ref, sources, includes, out)
    print("built %s" % rel(out))
    return out


SUITE_ORDER = ["vmcu", "port", "dio", "mcu", "gpt", "app"]   # exercise-step order; other files follow


def suite_rank(path):
    stem = os.path.basename(path)[len("test_"):-len(".c")].split("_")[0]
    return (SUITE_ORDER.index(stem) if stem in SUITE_ORDER else len(SUITE_ORDER), path)


def write_suites(flavor, test_files):
    names = []
    for f in sorted(test_files, key=suite_rank):
        with open(f, encoding="utf-8") as fh:
            names += re.findall(r"^const Tlib_Suite Suite_(\w+)", fh.read(), re.M)
    out = os.path.join(ROOT, "build", flavor, "suites.c")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("/* generated by tools/build.py */\n#include \"tlib.h\"\n")
        fh.write("".join("extern const Tlib_Suite Suite_%s;\n" % n for n in names))
        fh.write("const Tlib_Suite *const Tlib_Suites[] = { %s };\n" % ", ".join("&Suite_%s" % n for n in names))
        fh.write("const unsigned Tlib_SuiteCount = %du;\n" % len(names))
    return out


def build_tests(flavor, ref):
    gendir = gen(flavor, "test")
    sources, includes = common(flavor, ref, gendir)
    other = "spc58" if flavor == "aurix" else "aurix"
    tests = [f for f in sorted(glob.glob(os.path.join(ROOT, "tests", "test_*.c")))
             if os.path.basename(f) not in ("test_main.c", "test_vmcu_%s.c" % other)]
    sources += [os.path.join(ROOT, "app", "App.c"), os.path.join(ROOT, "app", "DoorLock.c"),
                os.path.join(ROOT, "tests", "test_main.c")] + tests + [write_suites(flavor, tests)]
    includes.append(os.path.join(ROOT, "tests"))
    out = os.path.join(ROOT, "build", flavor, "tests" + EXE)
    compile_exe(flavor, ref, sources, includes, out)
    return out


# ----------------------------------------------------------------------------- source checks
def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def strip_vmcu_calls(text):
    """Removes VMCU_xxx( ... ) with balanced parentheses: register access inside them is allowed."""
    out, i = [], 0
    for m in re.finditer(r"\bVMCU_\w+\s*\(", text):
        if m.start() < i:
            continue
        out.append(text[i:m.start()])
        depth, j = 1, m.end()
        while j < len(text) and depth:
            depth += {"(": 1, ")": -1}.get(text[j], 0)
            j += 1
        i = j
    out.append(text[i:])
    return "".join(out)


def check_drivers(ref):
    """Drivers must reach registers only through VMCU_* macros (they log, time and model each access)."""
    problems = []
    base = os.path.join(ROOT, "mcal", "reference" if ref else "src")
    for f in sorted(glob.glob(os.path.join(base, "**", "*.c"), recursive=True)):
        with open(f, encoding="utf-8") as fh:
            text = strip_vmcu_calls(strip_comments(fh.read()))
        for m in re.finditer(r"->\s*(%s)\b" % REG_FIELDS, text):
            line = text.count("\n", 0, m.start()) + 1
            problems.append("%s:%d: register %s used outside VMCU_READ/WRITE/MODIFY" % (rel(f), line, m.group(1)))
    return problems


def check_app():
    problems = []
    for f in sorted(glob.glob(os.path.join(ROOT, "app", "*.[ch]"))):
        with open(f, encoding="utf-8") as fh:
            text = strip_comments(fh.read())
        for m in re.finditer(FLAVOR_SYMBOLS, text):
            line = text.count("\n", 0, m.start()) + 1
            problems.append("%s:%d: '%s' belongs to one chip; app/ must use only MCAL APIs" % (rel(f), line, m.group(1)))
    return problems


def run_checks(step, ref):
    """Prints PASS/FAIL lines in the test runner's format; returns (passed, total)."""
    checks = []
    if step >= 1:
        checks.append((1, "drivers_use_vmcu_macros_for_registers", check_drivers(ref)))
    if step >= 5:
        checks.append((5, "app_has_no_chip_specific_symbols", check_app()))
    passed = 0
    for s, name, problems in checks:
        if problems:
            print("FAIL  [%d] Src   %s: %s" % (s, name, problems[0]))
            for p in problems[1:]:
                print("                  %s" % p)
        else:
            passed += 1
            print("PASS  [%d] Src   %s" % (s, name))
    return passed, len(checks)


# ----------------------------------------------------------------------------- commands
def cmd_test(args):
    exe = build_tests(args.flavor, args.ref)
    passed = total = 0
    try:
        r = subprocess.run([exe, "--step", str(args.step)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace", timeout=TEST_TIMEOUT_S)
        out = r.stdout
    except subprocess.TimeoutExpired as e:
        out = (e.stdout.decode() if isinstance(e.stdout, bytes) else e.stdout) or ""
        out += "FAIL  the test program did not finish within %d s: look for a wait loop that never ends\n" % TEST_TIMEOUT_S
        r = None
    for line in out.splitlines():
        m = re.match(r"RESULT: (\d+)/(\d+) passed", line)
        if m:
            passed, total = int(m.group(1)), int(m.group(2))
        else:
            print(line)
    if r is None:
        total += 1
    elif r.returncode not in (0, 1):
        print("FAIL  the test program crashed (exit code %d) after the last line above" % r.returncode)
        total += 1
    p, t = run_checks(args.step, args.ref)
    passed, total = passed + p, total + t
    if args.step >= 7:
        g = subprocess.run([sys.executable, os.path.join(ROOT, "tests", "test_gen.py")], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")
        m = re.search(r"Ran (\d+) test", g.stderr)
        n = int(m.group(1)) if m else 0
        failed = len(re.findall(r"^(FAIL|ERROR):", g.stderr, re.M))
        if g.returncode != 0 and failed == 0:
            failed = max(1, n)
        print("Step 7 · Gen: %d/%d passed" % (n - failed, n))
        if g.returncode != 0:
            print(g.stderr)
        passed, total = passed + n - failed, total + n
    print("RESULT (%s%s): %d/%d passed" % (args.flavor, ", reference" if args.ref else "", passed, total))
    return 0 if passed == total else 1


def cmd_run(args):
    exe = build_app(args.flavor, args.ref)
    r = subprocess.run([exe, "--events", "--max-ms", str(args.ms)], cwd=ROOT, capture_output=True, encoding="utf-8", errors="replace")
    counts = {}
    for line in r.stdout.splitlines():
        try:
            ev = json.loads(line)
        except ValueError:
            print(line)
            continue
        counts[ev["type"]] = counts.get(ev["type"], 0) + 1
        if ev["type"] in ("det", "warn"):
            print("%-4s t=%.3f ms  %s" % (ev["type"], ev["t"] / 1e6, ev.get("text") or "%s %s" % (ev["api"], ev["error"])))
    print("ran %d ms of virtual time: %d Gpt notifications, %d pin changes, %d DET reports, %d warnings" % (
        args.ms, counts.get("gpt", 0), counts.get("pin", 0), counts.get("det", 0), counts.get("warn", 0)))
    print("open the dashboard to see it live: node tools/dashboard.mjs --flavor %s" % args.flavor)
    return r.returncode


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")   # the step summary uses a middle dot
    ap = argparse.ArgumentParser(description="MCAL lab build driver")
    ap.add_argument("command", choices=["test", "run", "gen", "app"])
    ap.add_argument("--flavor", choices=["aurix", "spc58"], default="aurix")
    ap.add_argument("--ref", action="store_true", help="link mcal/reference instead of mcal/src")
    ap.add_argument("--step", type=int, default=99, help="run tests of exercise steps 0..N only")
    ap.add_argument("--ms", type=int, default=2000, help="virtual milliseconds for 'run'")
    args = ap.parse_args()
    if args.command == "gen":
        gen(args.flavor, "app")
        gen(args.flavor, "test")
        return 0
    if args.command == "app":
        build_app(args.flavor, args.ref)
        return 0
    if args.command == "run":
        return cmd_run(args)
    return cmd_test(args)


if __name__ == "__main__":
    sys.exit(main())
```

`tests/lab_test.h`:

```c id=t4-tests-lab-test-h create=tests/lab_test.h
/* lab_test.h - shared set-up for the MCAL test suites (uses the fixture configuration in tests/config/<flavour>) */
#ifndef LAB_TEST_H
#define LAB_TEST_H

#include "tlib.h"
#include "Board_Cfg.h"
#include "Port.h"
#include "Dio.h"
#include "Mcu.h"
#include "Gpt.h"

/* fixture board wired, registers at reset, every driver uninitialised */
static inline void Lab_Fresh(void)
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_Reset();
    Port_Lab_Reset();
    Mcu_Lab_Reset();
    Gpt_Lab_Reset();
}

/* runs virtual time up to an absolute time in milliseconds */
static inline void Lab_RunToMs(uint64_t ms)
{
    uint64_t t = ms * 1000000u;
    if (t > Vmcu_Now()) Vmcu_RunFor(t - Vmcu_Now());
}

#endif /* LAB_TEST_H */
```

`tests/test_port.c`:

```c id=t4-tests-test-port-c create=tests/test_port.c
/* test_port.c - step 1: Port driver */
#include "lab_test.h"

#define LOCK  PortConf_PortPin_LockLed      /* output, push-pull, fixed */
#define AUX   PortConf_PortPin_AuxLed       /* output, open-drain, high, direction changeable */
#define SW    PortConf_PortPin_DoorSwitch   /* input, pull-up */
#define SENSE PortConf_PortPin_Sense        /* input, pull-down */
#define FLEX  PortConf_PortPin_Flex         /* output, DIO + one alternate mode, mode changeable */

static void setup(void) { Lab_Fresh(); }

/* the pad configuration register value of a pin, read directly (tests may look at registers) */
#if defined(VMCU_AURIX)
static uint32_t pad(Port_PinType pin)
{
    Vmcu_PortRegs *p = Vmcu_AurixPort(VMCU_PIN_PORT(pin));
    uint8_t i = VMCU_PIN_INDEX(pin);
    return (p->IOCR[PORT_IOCR_INDEX(i)] >> PORT_IOCR_PC_SHIFT(i)) & 0x1Fu;
}
#define PAD_OUT          0x10u   /* PCx: output, GPIO, push-pull */
#define PAD_OUT_OD       0x18u
#define PAD_IN_PULLUP    0x02u
#define PAD_IN_PULLDOWN  0x01u
#define PAD_IN_NOPULL    0x00u
#define PAD_ALT          0x15u   /* Flex in ALT5 */
#define FLEX_ALT         5u
static uint32_t latch(Port_PinType pin) { return (Vmcu_AurixPort(VMCU_PIN_PORT(pin))->OUT >> VMCU_PIN_INDEX(pin)) & 1u; }
static const volatile void *latch_reg(Port_PinType pin) { return &Vmcu_AurixPort(VMCU_PIN_PORT(pin))->OMR; }
static const volatile void *pad_reg(Port_PinType pin)
{
    return &Vmcu_AurixPort(VMCU_PIN_PORT(pin))->IOCR[PORT_IOCR_INDEX(VMCU_PIN_INDEX(pin))];
}
#else
static uint32_t pad(Port_PinType pin) { return SIUL2->MSCR[pin]; }
#define PAD_OUT          (SIUL2_MSCR_OBE | SIUL2_MSCR_IBE)
#define PAD_OUT_OD       (SIUL2_MSCR_OBE | SIUL2_MSCR_ODE | SIUL2_MSCR_IBE)
#define PAD_IN_PULLUP    (SIUL2_MSCR_IBE | SIUL2_MSCR_PUE | SIUL2_MSCR_PUS)
#define PAD_IN_PULLDOWN  (SIUL2_MSCR_IBE | SIUL2_MSCR_PUE)
#define PAD_IN_NOPULL    SIUL2_MSCR_IBE
#define PAD_ALT          (SIUL2_MSCR_OBE | SIUL2_MSCR_IBE | 1u)   /* Flex with SSS = 1 */
#define FLEX_ALT         1u
static uint32_t latch(Port_PinType pin) { return SIUL2->GPDO[pin] & 1u; }
static const volatile void *latch_reg(Port_PinType pin) { return &SIUL2->GPDO[pin]; }
static const volatile void *pad_reg(Port_PinType pin) { return &SIUL2->MSCR[pin]; }
#endif

static void init_configures_every_pad(void)
{
    Port_Init(&Port_Config);
    EXPECT_EQ(pad(LOCK), PAD_OUT);
    EXPECT_EQ(pad(AUX), PAD_OUT_OD);
    EXPECT_EQ(pad(SW), PAD_IN_PULLUP);
    EXPECT_EQ(pad(SENSE), PAD_IN_PULLDOWN);
    EXPECT_EQ(pad(FLEX), PAD_OUT);
    EXPECT_NO_DET();
}

static void init_sets_initial_levels(void)
{
    Port_Init(&Port_Config);
    EXPECT_EQ(latch(LOCK), 0u);
    EXPECT_EQ(latch(AUX), 1u);
    EXPECT_EQ(Vmcu_PinState(LOCK), 0);
    EXPECT_EQ(Vmcu_PinState(SW), 1);      /* pull-up, switch open */
    EXPECT_EQ(Vmcu_PinState(SENSE), 0);   /* pull-down, switch open */
    EXPECT_EQ(Vmcu_LedOn(AUX), 0);        /* open-drain released: the active-low LED is off */
}

static void level_is_written_before_the_pad_turns_output(void)
{
    Port_Init(&Port_Config);
    EXPECT_TRUE(RegLog_FirstWrite(latch_reg(AUX)) >= 0);
    EXPECT_TRUE(RegLog_FirstWrite(latch_reg(AUX)) < RegLog_FirstWrite(pad_reg(AUX)));
}

static void init_null_reports_init_failed(void)
{
    Port_Init(NULL_PTR);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_INIT, PORT_E_INIT_FAILED);
}

static void apis_before_init_report_uninit(void)
{
    Port_SetPinDirection(AUX, PORT_PIN_IN);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_DIRECTION, PORT_E_UNINIT);
    Port_SetPinMode(FLEX, PORT_PIN_MODE_DIO);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_MODE, PORT_E_UNINIT);
    Port_RefreshPortDirection();
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_REFRESH_PORT_DIRECTION, PORT_E_UNINIT);
    EXPECT_EQ(DetSpy_Count(), 3u);
}

static void set_direction_switches_a_changeable_pin(void)
{
    Port_Init(&Port_Config);
    Port_SetPinDirection(AUX, PORT_PIN_IN);
    EXPECT_EQ(pad(AUX), PAD_IN_NOPULL);
    Port_SetPinDirection(AUX, PORT_PIN_OUT);
    EXPECT_EQ(pad(AUX), PAD_OUT_OD);
    EXPECT_NO_DET();
}

static void set_direction_on_a_fixed_pin_is_refused(void)
{
    Port_Init(&Port_Config);
    Port_SetPinDirection(LOCK, PORT_PIN_IN);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_DIRECTION, PORT_E_DIRECTION_UNCHANGEABLE);
    EXPECT_EQ(pad(LOCK), PAD_OUT);
}

static void unknown_pin_reports_param_pin(void)
{
    Port_Init(&Port_Config);
    Port_SetPinDirection(9u, PORT_PIN_OUT);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_DIRECTION, PORT_E_PARAM_PIN);
    Port_SetPinMode(9u, PORT_PIN_MODE_DIO);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_MODE, PORT_E_PARAM_PIN);
}

static void set_mode_selects_the_alternate_function(void)
{
    Port_Init(&Port_Config);
    Port_SetPinMode(FLEX, PORT_PIN_MODE_ALT(FLEX_ALT));
    EXPECT_EQ(pad(FLEX), PAD_ALT);
    Port_SetPinMode(FLEX, PORT_PIN_MODE_DIO);
    EXPECT_EQ(pad(FLEX), PAD_OUT);
    EXPECT_NO_DET();
}

static void set_mode_not_in_the_allowed_list_is_refused(void)
{
    Port_Init(&Port_Config);
    Port_SetPinMode(FLEX, PORT_PIN_MODE_ALT(2u));
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_MODE, PORT_E_PARAM_INVALID_MODE);
    EXPECT_EQ(pad(FLEX), PAD_OUT);
}

static void set_mode_on_a_fixed_pin_is_refused(void)
{
    Port_Init(&Port_Config);
    Port_SetPinMode(LOCK, PORT_PIN_MODE_DIO);
    EXPECT_DET(PORT_MODULE_ID, PORT_SID_SET_PIN_MODE, PORT_E_MODE_UNCHANGEABLE);
}

static void refresh_restores_only_fixed_pins(void)
{
    Port_Init(&Port_Config);
    Port_SetPinDirection(AUX, PORT_PIN_IN);   /* changeable: must stay an input */
#if defined(VMCU_AURIX)
    VMCU_MODIFY32(P00->IOCR[1], PORT_IOCR_PC_MASK(5u), 0u);   /* disturb LockLed: input, no pull */
#else
    VMCU_WRITE32(SIUL2->MSCR[LOCK], SIUL2_MSCR_IBE);
#endif
    Port_RefreshPortDirection();
    EXPECT_EQ(pad(LOCK), PAD_OUT);
    EXPECT_EQ(pad(AUX), PAD_IN_NOPULL);
    EXPECT_NO_DET();
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(1, init_configures_every_pad),
    TLIB_CASE(1, init_sets_initial_levels),
    TLIB_CASE(1, level_is_written_before_the_pad_turns_output),
    TLIB_CASE(1, init_null_reports_init_failed),
    TLIB_CASE(1, apis_before_init_report_uninit),
    TLIB_CASE(1, set_direction_switches_a_changeable_pin),
    TLIB_CASE(1, set_direction_on_a_fixed_pin_is_refused),
    TLIB_CASE(1, unknown_pin_reports_param_pin),
    TLIB_CASE(1, set_mode_selects_the_alternate_function),
    TLIB_CASE(1, set_mode_not_in_the_allowed_list_is_refused),
    TLIB_CASE(1, set_mode_on_a_fixed_pin_is_refused),
    TLIB_CASE(1, refresh_restores_only_fixed_pins),
};

const Tlib_Suite Suite_Port = { "Port", setup, s_cases, TLIB_COUNT(s_cases) };
```

`tests/test_dio.c`:

```c id=t4-tests-test-dio-c create=tests/test_dio.c
/* test_dio.c - step 2: DIO driver (Port_Init with the fixture configuration runs first) */
#include "lab_test.h"

#define LOCK  DioConf_DioChannel_LockLed
#define AUX   DioConf_DioChannel_AuxLed
#define SW    DioConf_DioChannel_DoorSwitch
#define SENSE DioConf_DioChannel_Sense
#define BUS   DioConf_DioPort_BusPort

static void setup(void)
{
    Lab_Fresh();
    Port_Init(&Port_Config);
}

static void write_channel_drives_the_pad(void)
{
    Dio_WriteChannel(LOCK, STD_HIGH);
    EXPECT_EQ(Vmcu_PinState(LOCK), 1);
    EXPECT_EQ(Vmcu_LedOn(LOCK), 1);
    Dio_WriteChannel(LOCK, STD_LOW);
    EXPECT_EQ(Vmcu_PinState(LOCK), 0);
    EXPECT_NO_DET();
}

static void write_is_one_atomic_register_write(void)
{
    Dio_WriteChannel(LOCK, STD_HIGH);
    (void)Dio_FlipChannel(LOCK);
#if defined(VMCU_AURIX)
    EXPECT_EQ(RegLog_WritesTo(&P00->OUT), 0u);   /* no read-modify-write of Pn_OUT */
    EXPECT_EQ(RegLog_WritesTo(&P00->OMR), 2u);
#else
    EXPECT_EQ(RegLog_WritesTo(&SIUL2->GPDO[LOCK]), 2u);
#endif
}

static void read_channel_returns_the_pad_level(void)
{
    EXPECT_EQ(Dio_ReadChannel(SW), STD_HIGH);
    Vmcu_SetSwitch(SW, 1);
    EXPECT_EQ(Dio_ReadChannel(SW), STD_LOW);
    EXPECT_EQ(Dio_ReadChannel(SENSE), STD_LOW);
    Vmcu_SetSwitch(SENSE, 1);
    EXPECT_EQ(Dio_ReadChannel(SENSE), STD_HIGH);
    Dio_WriteChannel(LOCK, STD_HIGH);
    EXPECT_EQ(Dio_ReadChannel(LOCK), STD_HIGH);   /* an output reads back its pad */
    EXPECT_NO_DET();
}

static void write_to_an_input_changes_only_the_latch(void)
{
    Dio_WriteChannel(SENSE, STD_HIGH);
    EXPECT_EQ(Dio_ReadChannel(SENSE), STD_LOW);
#if defined(VMCU_AURIX)
    EXPECT_EQ((P00->OUT >> 8) & 1u, 1u);
#else
    EXPECT_EQ(SIUL2->GPDO[SENSE], 1u);
#endif
}

static void flip_toggles_and_returns_the_new_level(void)
{
    EXPECT_EQ(Dio_FlipChannel(LOCK), STD_HIGH);
    EXPECT_EQ(Vmcu_PinState(LOCK), 1);
    EXPECT_EQ(Dio_FlipChannel(LOCK), STD_LOW);
    EXPECT_EQ(Vmcu_PinState(LOCK), 0);
}

static void open_drain_pulls_low_or_releases(void)
{
    Dio_WriteChannel(AUX, STD_LOW);
    EXPECT_EQ(Vmcu_PinState(AUX), 0);
    EXPECT_EQ(Vmcu_LedOn(AUX), 1);   /* active-low LED */
    Dio_WriteChannel(AUX, STD_HIGH);
    EXPECT_EQ(Vmcu_PinState(AUX), -1);
    EXPECT_EQ(Vmcu_LedOn(AUX), 0);
}

static void write_and_read_a_whole_port(void)
{
    Dio_WritePort(BUS, 0x000Au);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus0), 0);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus1), 1);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus2), 0);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus3), 1);
    EXPECT_EQ(Dio_ReadPort(BUS) & 0x000Fu, 0x000Au);   /* the other 12 pins are unused and float */
    EXPECT_NO_DET();
}

static void channel_groups_use_mask_and_offset(void)
{
    Dio_WriteChannel(DioConf_DioChannel_Bus0, STD_HIGH);
    Dio_WriteChannelGroup(DioConf_DioChannelGroup_Upper2, 0x3u);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus0), 1);   /* outside the group: unchanged */
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus1), 0);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus2), 1);
    EXPECT_EQ(Vmcu_PinState(DioConf_DioChannel_Bus3), 1);
    EXPECT_EQ(Dio_ReadChannelGroup(DioConf_DioChannelGroup_Upper2), 0x3u);
    EXPECT_EQ(Dio_ReadChannelGroup(DioConf_DioChannelGroup_Nibble), 0xDu);
    Dio_WriteChannelGroup(DioConf_DioChannelGroup_Upper2, 0x1u);
    EXPECT_EQ(Dio_ReadChannelGroup(DioConf_DioChannelGroup_Nibble), 0x5u);
    EXPECT_NO_DET();
}

static void invalid_ids_report_det(void)
{
    static const Dio_ChannelGroupType notConfigured = { 0x3u, 0u, 2u };
    EXPECT_EQ(Dio_ReadChannel(9u), STD_LOW);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_READ_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
    Dio_WriteChannel(9u, STD_HIGH);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_WRITE_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
    (void)Dio_FlipChannel(9u);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_FLIP_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
    EXPECT_EQ(Dio_ReadPort(5u), 0u);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_READ_PORT, DIO_E_PARAM_INVALID_PORT_ID);
    Dio_WritePort(5u, 0xFFFFu);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_WRITE_PORT, DIO_E_PARAM_INVALID_PORT_ID);
    EXPECT_EQ(Dio_ReadChannelGroup(NULL_PTR), 0u);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_READ_CHANNEL_GROUP, DIO_E_PARAM_INVALID_GROUP);
    Dio_WriteChannelGroup(&notConfigured, 0x3u);
    EXPECT_DET(DIO_MODULE_ID, DIO_SID_WRITE_CHANNEL_GROUP, DIO_E_PARAM_INVALID_GROUP);
    EXPECT_EQ(DetSpy_Count(), 7u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(2, write_channel_drives_the_pad),
    TLIB_CASE(2, write_is_one_atomic_register_write),
    TLIB_CASE(2, read_channel_returns_the_pad_level),
    TLIB_CASE(2, write_to_an_input_changes_only_the_latch),
    TLIB_CASE(2, flip_toggles_and_returns_the_new_level),
    TLIB_CASE(2, open_drain_pulls_low_or_releases),
    TLIB_CASE(2, write_and_read_a_whole_port),
    TLIB_CASE(2, channel_groups_use_mask_and_offset),
    TLIB_CASE(2, invalid_ids_report_det),
};

const Tlib_Suite Suite_Dio = { "Dio", setup, s_cases, TLIB_COUNT(s_cases) };
```

`tests/test_mcu.c`:

```c id=t4-tests-test-mcu-c create=tests/test_mcu.c
/* test_mcu.c - step 3: MCU driver (clock part) */
#include "lab_test.h"

#define MAIN McuConf_McuClockSettingConfig_Main
#define SLOW McuConf_McuClockSettingConfig_Slow

#if defined(VMCU_AURIX)
#define RESET_SYS_HZ  100000000u   /* back-up clock */
#define MAIN_SYS_HZ   300000000u
#define SLOW_SYS_HZ   200000000u
#define TIMER_HZ      100000000u
#else
#define RESET_SYS_HZ  16000000u    /* IRC */
#define MAIN_SYS_HZ   160000000u
#define SLOW_SYS_HZ   80000000u
#define TIMER_HZ      40000000u
#endif

static void setup(void) { Lab_Fresh(); }

static void lock(void)
{
    Vmcu_RunFor(60000u);   /* the PLL locks 50 us after it is programmed */
}

static void init_null_reports_param_config(void)
{
    Mcu_Init(NULL_PTR);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_INIT, MCU_E_PARAM_CONFIG);
}

static void apis_before_init_report_uninit(void)
{
    EXPECT_EQ(Mcu_InitClock(MAIN), E_NOT_OK);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_INIT_CLOCK, MCU_E_UNINIT);
    EXPECT_EQ(Mcu_GetPllStatus(), MCU_PLL_STATUS_UNDEFINED);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_GET_PLL_STATUS, MCU_E_UNINIT);
    EXPECT_EQ(Mcu_DistributePllClock(), E_NOT_OK);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_UNINIT);
}

static void unknown_clock_setting_reports_param_clock(void)
{
    Mcu_Init(&Mcu_Config);
    EXPECT_EQ(Mcu_InitClock(2u), E_NOT_OK);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_INIT_CLOCK, MCU_E_PARAM_CLOCK);
}

static void init_clock_programs_the_pll_dividers(void)
{
    Mcu_Init(&Mcu_Config);
    EXPECT_EQ(Mcu_InitClock(MAIN), E_OK);
#if defined(VMCU_AURIX)
    EXPECT_EQ((SCU->SYSPLLCON0 >> SCU_SYSPLLCON0_NDIV_SHIFT) & SCU_SYSPLLCON0_NDIV_MASK, 29u);
    EXPECT_EQ((SCU->SYSPLLCON0 >> SCU_SYSPLLCON0_PDIV_SHIFT) & SCU_SYSPLLCON0_PDIV_MASK, 0u);
    EXPECT_EQ(SCU->SYSPLLCON0 & SCU_SYSPLLCON0_PLLPWD, SCU_SYSPLLCON0_PLLPWD);
    EXPECT_EQ((SCU->SYSPLLCON1 >> SCU_SYSPLLCON1_K2DIV_SHIFT) & SCU_SYSPLLCON1_K2DIV_MASK, 1u);
#else
    EXPECT_EQ((PLLDIG->PLL0DV >> PLLDIG_PLL0DV_PREDIV_SHIFT) & PLLDIG_PLL0DV_PREDIV_MASK, 1u);
    EXPECT_EQ((PLLDIG->PLL0DV >> PLLDIG_PLL0DV_MFD_SHIFT) & PLLDIG_PLL0DV_MFD_MASK, 16u);
    EXPECT_EQ((PLLDIG->PLL0DV >> PLLDIG_PLL0DV_RFDPHI_SHIFT) & PLLDIG_PLL0DV_RFDPHI_MASK, 4u);
#endif
    EXPECT_NO_DET();
}

static void pll_status_follows_the_lock_bit(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(MAIN);
    EXPECT_EQ(Mcu_GetPllStatus(), MCU_PLL_UNLOCKED);
    lock();
    EXPECT_EQ(Mcu_GetPllStatus(), MCU_PLL_LOCKED);
}

static void distribute_before_lock_is_refused(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(MAIN);
    EXPECT_EQ(Mcu_DistributePllClock(), E_NOT_OK);
    EXPECT_DET(MCU_MODULE_ID, MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_PLL_NOT_LOCKED);
    EXPECT_EQ(Vmcu_SysClockHz(), RESET_SYS_HZ);
}

static void distribute_switches_system_and_timer_clock(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(MAIN);
    lock();
    EXPECT_EQ(Mcu_DistributePllClock(), E_OK);
    EXPECT_EQ(Vmcu_SysClockHz(), MAIN_SYS_HZ);
    EXPECT_EQ(Vmcu_TimerClockHz(), TIMER_HZ);
#if defined(VMCU_SPC58)
    EXPECT_EQ(MC_ME->GS & MC_ME_GS_S_MTRANS, 0u);   /* returned only after the mode transition */
#endif
    EXPECT_NO_DET();
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void second_setting_gives_its_own_frequency(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(SLOW);
    lock();
    EXPECT_EQ(Mcu_DistributePllClock(), E_OK);
    EXPECT_EQ(Vmcu_SysClockHz(), SLOW_SYS_HZ);
    EXPECT_EQ(Vmcu_TimerClockHz(), TIMER_HZ);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(3, init_null_reports_param_config),
    TLIB_CASE(3, apis_before_init_report_uninit),
    TLIB_CASE(3, unknown_clock_setting_reports_param_clock),
    TLIB_CASE(3, init_clock_programs_the_pll_dividers),
    TLIB_CASE(3, pll_status_follows_the_lock_bit),
    TLIB_CASE(3, distribute_before_lock_is_refused),
    TLIB_CASE(3, distribute_switches_system_and_timer_clock),
    TLIB_CASE(3, second_setting_gives_its_own_frequency),
};

const Tlib_Suite Suite_Mcu = { "Mcu", setup, s_cases, TLIB_COUNT(s_cases) };
```

`tests/test_gpt.c`:

```c id=t4-tests-test-gpt-c create=tests/test_gpt.c
/* test_gpt.c - step 4: GPT driver.
 * The timer clock is set up through registers here, so these tests do not depend on your Mcu driver. */
#include "lab_test.h"

#define ONESHOT GptConf_GptChannelConfiguration_OneShot   /* one-shot, max 1000000 ticks, notification */
#define NONOTIF GptConf_GptChannelConfiguration_NoNotif   /* continuous, no notification configured */
#define CONT    GptConf_GptChannelConfiguration_Cont      /* continuous, notification */
#define TICKS_PER_US (GptConf_TickFrequency_Cont / 1000000u)
#define US(n)   ((Gpt_ValueType)((n) * TICKS_PER_US))

static uint32_t s_oneShotCount, s_contCount;
static uint64_t s_contAt[16];

void Test_GptNotifyOneShot(void) { s_oneShotCount++; }

void Test_GptNotifyCont(void)
{
    if (s_contCount < 16u) s_contAt[s_contCount] = Vmcu_Now();
    s_contCount++;
}

static void setup(void)
{
    Lab_Fresh();
    s_oneShotCount = 0u;
    s_contCount = 0u;
#if defined(VMCU_SPC58)
    /* fPER = 40 MHz: PLL 160 MHz, divider 4, mode change to PLL_PHI */
    VMCU_WRITE32(PLLDIG->PLL0DV, (1u << PLLDIG_PLL0DV_PREDIV_SHIFT) | (16u << PLLDIG_PLL0DV_MFD_SHIFT) | (4u << PLLDIG_PLL0DV_RFDPHI_SHIFT));
    Vmcu_RunFor(VMCU_PLL_LOCK_NS);
    VMCU_WRITE32(MC_CGM->SC_DC0, MC_CGM_DC_DE | (3u << MC_CGM_DC_DIV_SHIFT));
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    VMCU_WRITE32(MC_ME->MCTL, (MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT) | MC_ME_MCTL_KEY);
    VMCU_WRITE32(MC_ME->MCTL, (MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT) | MC_ME_MCTL_INVKEY);
    Vmcu_RunFor(VMCU_MTRANS_NS);
#endif
    /* AURIX: fSTM is already 100 MHz after reset (back-up clock, STMDIV = 1) */
}

static void timer_clock_matches_the_configuration(void)
{
    EXPECT_EQ(Vmcu_TimerClockHz(), GptConf_TickFrequency_Cont);
}

static void init_null_reports_init_failed(void)
{
    Gpt_Init(NULL_PTR);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_INIT, GPT_E_INIT_FAILED);
}

static void init_twice_reports_already_initialized(void)
{
    Gpt_Init(&Gpt_Config);
    EXPECT_NO_DET();
    Gpt_Init(&Gpt_Config);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_INIT, GPT_E_ALREADY_INITIALIZED);
}

static void apis_before_init_report_uninit(void)
{
    Gpt_StartTimer(CONT, 100u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_UNINIT);
    Gpt_StopTimer(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_STOP_TIMER, GPT_E_UNINIT);
    (void)Gpt_GetTimeElapsed(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_GET_TIME_ELAPSED, GPT_E_UNINIT);
    (void)Gpt_GetTimeRemaining(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_GET_TIME_REMAINING, GPT_E_UNINIT);
    Gpt_EnableNotification(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_ENABLE_NOTIFICATION, GPT_E_UNINIT);
    Gpt_DisableNotification(CONT);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_DISABLE_NOTIFICATION, GPT_E_UNINIT);
    EXPECT_EQ(DetSpy_Count(), 6u);
}

static void unknown_channel_reports_param_channel(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(4u, 100u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_PARAM_CHANNEL);
    (void)Gpt_GetTimeElapsed(4u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_GET_TIME_ELAPSED, GPT_E_PARAM_CHANNEL);
    Gpt_EnableNotification(4u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_ENABLE_NOTIFICATION, GPT_E_PARAM_CHANNEL);
}

static void zero_or_too_large_value_reports_param_value(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(ONESHOT, 0u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_PARAM_VALUE);
    DetSpy_Reset();
    Gpt_StartTimer(ONESHOT, 1000001u);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_PARAM_VALUE);
    DetSpy_Reset();
    Gpt_StartTimer(ONESHOT, 1000000u);
    EXPECT_NO_DET();
}

static void starting_a_running_channel_reports_busy(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(CONT, US(100u));
    Gpt_StartTimer(CONT, US(100u));
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_START_TIMER, GPT_E_BUSY);
}

static void continuous_channel_notifies_every_period_exactly(void)
{
    uint64_t t0, t1;
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(CONT);
    t0 = Vmcu_Now();
    Gpt_StartTimer(CONT, US(1000u));
    t1 = Vmcu_Now();
    Vmcu_RunFor(10500000u);   /* 10.5 ms */
    EXPECT_EQ(s_contCount, 10u);
    /* the first period starts while Gpt_StartTimer runs (allow one timer tick of rounding) */
    EXPECT_TRUE(s_contAt[0] + 1000u / TICKS_PER_US >= t0 + 1000000u);
    EXPECT_TRUE(s_contAt[0] <= t1 + 1000000u);
    /* later periods do not drift: re-arming must not depend on interrupt latency */
    EXPECT_EQ(s_contAt[1] - s_contAt[0], 1000000u);
    EXPECT_EQ(s_contAt[9] - s_contAt[0], 9u * 1000000u);
    EXPECT_NO_DET();
}

static void one_shot_channel_notifies_once_then_expires(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(ONESHOT);
    Gpt_StartTimer(ONESHOT, US(100u));
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(s_oneShotCount, 1u);
    EXPECT_EQ(Gpt_GetTimeElapsed(ONESHOT), US(100u));
    EXPECT_EQ(Gpt_GetTimeRemaining(ONESHOT), 0u);
    Gpt_StartTimer(ONESHOT, US(100u));   /* an expired channel can start again */
    EXPECT_NO_DET();
}

static void notification_is_off_until_enabled(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(CONT, US(1000u));
    Vmcu_RunFor(2500000u);
    EXPECT_EQ(s_contCount, 0u);
    Gpt_EnableNotification(CONT);
    Vmcu_RunFor(1000000u);
    EXPECT_EQ(s_contCount, 1u);
    Gpt_DisableNotification(CONT);
    Vmcu_RunFor(3000000u);
    EXPECT_EQ(s_contCount, 1u);
}

static void enable_without_a_notification_function_is_refused(void)
{
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(NONOTIF);
    EXPECT_DET(GPT_MODULE_ID, GPT_SID_ENABLE_NOTIFICATION, GPT_E_PARAM_CHANNEL);
}

static void elapsed_and_remaining_while_running(void)
{
    Gpt_ValueType e;
    Gpt_Init(&Gpt_Config);
    Gpt_StartTimer(NONOTIF, US(1000u));
    Vmcu_RunFor(400000u);
    e = Gpt_GetTimeElapsed(NONOTIF);
    EXPECT_NEAR(e, US(400u), 10u);   /* slack: the register accesses inside the driver take time too */
    EXPECT_NEAR(Gpt_GetTimeRemaining(NONOTIF), US(1000u) - e, 10u);
    Vmcu_RunFor(1000000u);   /* one full period later: elapsed restarts every period */
    EXPECT_NEAR(Gpt_GetTimeElapsed(NONOTIF), e, 10u);
}

static void stop_freezes_elapsed_and_silences_the_channel(void)
{
    Gpt_ValueType e;
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(CONT);
    Gpt_StartTimer(CONT, US(1000u));
    Vmcu_RunFor(300000u);
    Gpt_StopTimer(CONT);
    e = Gpt_GetTimeElapsed(CONT);
    EXPECT_NEAR(e, US(300u), 10u);
    Vmcu_RunFor(5000000u);
    EXPECT_EQ(s_contCount, 0u);
    EXPECT_EQ(Gpt_GetTimeElapsed(CONT), e);
    EXPECT_EQ(Gpt_GetTimeRemaining(CONT), US(1000u) - e);
    Gpt_StartTimer(CONT, US(1000u));   /* stopped, not busy */
    EXPECT_NO_DET();
}

static void never_started_channel_reads_zero(void)
{
    Gpt_Init(&Gpt_Config);
    EXPECT_EQ(Gpt_GetTimeElapsed(CONT), 0u);
    EXPECT_EQ(Gpt_GetTimeRemaining(CONT), 0u);
    EXPECT_NO_DET();
}

static void init_routes_the_interrupts(void)
{
    Gpt_Init(&Gpt_Config);
#if defined(VMCU_AURIX)
    EXPECT_EQ(SRC->STMSR[1][1] & SRC_SRE, SRC_SRE);   /* Cont runs on STM1 compare 1 */
    EXPECT_EQ((STM1->CMCON >> STM_CMCON_MSIZE_SHIFT(1u)) & STM_CMCON_FIELD_MASK, 31u);
#else
    EXPECT_EQ(PIT->MCR & PIT_MCR_MDIS, 0u);
    EXPECT_TRUE((INTC->PSR[3] & INTC_PSR_PRIN_MASK) > 0u);   /* Cont runs on PIT channel 3 */
#endif
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(4, timer_clock_matches_the_configuration),
    TLIB_CASE(4, init_null_reports_init_failed),
    TLIB_CASE(4, init_twice_reports_already_initialized),
    TLIB_CASE(4, apis_before_init_report_uninit),
    TLIB_CASE(4, unknown_channel_reports_param_channel),
    TLIB_CASE(4, zero_or_too_large_value_reports_param_value),
    TLIB_CASE(4, starting_a_running_channel_reports_busy),
    TLIB_CASE(4, continuous_channel_notifies_every_period_exactly),
    TLIB_CASE(4, one_shot_channel_notifies_once_then_expires),
    TLIB_CASE(4, notification_is_off_until_enabled),
    TLIB_CASE(4, enable_without_a_notification_function_is_refused),
    TLIB_CASE(4, elapsed_and_remaining_while_running),
    TLIB_CASE(4, stop_freezes_elapsed_and_silences_the_channel),
    TLIB_CASE(4, never_started_channel_reads_zero),
    TLIB_CASE(4, init_routes_the_interrupts),
};

const Tlib_Suite Suite_Gpt = { "Gpt", setup, s_cases, TLIB_COUNT(s_cases) };
```

`tests/test_app.c`:

```c id=t4-tests-test-app-c create=tests/test_app.c
/* test_app.c - step 5: the door-lock application on top of your drivers (same test in both flavours) */
#include "lab_test.h"
#include "App.h"

#define LED DioConf_DioChannel_LockLed
#define SW  DioConf_DioChannel_DoorSwitch

static void setup(void)
{
    Lab_Fresh();
    App_Init();   /* ends a few tens of microseconds after t = 0: the 10 ms ticks fall just after each 10 ms mark */
}

static void press(uint64_t atMs, uint64_t releaseMs)
{
    Lab_RunToMs(atMs);
    Vmcu_SetSwitch(SW, 1);
    Lab_RunToMs(releaseMs);
    Vmcu_SetSwitch(SW, 0);
}

static void starts_locked_with_the_led_on(void)
{
    Lab_RunToMs(50u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(1000u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
}

static void a_press_unlocks_after_three_samples_then_blinks(void)
{
    Lab_RunToMs(105u);
    Vmcu_SetSwitch(SW, 1);   /* samples at 110, 120, 130 ms read low */
    Lab_RunToMs(129u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(131u);
    EXPECT_EQ(Vmcu_LedOn(LED), 0);
    Lab_RunToMs(200u);
    Vmcu_SetSwitch(SW, 0);
    Lab_RunToMs(629u);
    EXPECT_EQ(Vmcu_LedOn(LED), 0);
    Lab_RunToMs(631u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(1129u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(1131u);
    EXPECT_EQ(Vmcu_LedOn(LED), 0);
}

static void a_short_glitch_is_ignored(void)
{
    press(105u, 122u);   /* only the samples at 110 and 120 ms see it */
    Lab_RunToMs(700u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
}

static void a_second_press_locks_again(void)
{
    press(105u, 200u);
    press(705u, 800u);   /* accepted at 730 ms */
    Lab_RunToMs(731u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
    Lab_RunToMs(1800u);
    EXPECT_EQ(Vmcu_LedOn(LED), 1);
}

static void runs_without_det_reports_or_warnings(void)
{
    press(105u, 200u);
    Lab_RunToMs(2000u);
    EXPECT_NO_DET();
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(5, starts_locked_with_the_led_on),
    TLIB_CASE(5, a_press_unlocks_after_three_samples_then_blinks),
    TLIB_CASE(5, a_short_glitch_is_ignored),
    TLIB_CASE(5, a_second_press_locks_again),
    TLIB_CASE(5, runs_without_det_reports_or_warnings),
};

const Tlib_Suite Suite_App = { "App", setup, s_cases, TLIB_COUNT(s_cases) };
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t4-tools-build-py t4-tests-lab-test-h t4-tests-test-port-c t4-tests-test-dio-c \
  t4-tests-test-mcu-c t4-tests-test-gpt-c t4-tests-test-app-c
```

- [ ] **Step 2: Run the tests to see them fail**

```bash
python tools/build.py test --flavor aurix
```

Expected: `clang: error: no such file or directory: '...app\App.c'` (and `DoorLock.c`), then `compile failed`: neither the app nor any driver exists yet.

- [ ] **Step 3: Write the learner skeletons and the application**

Skeletons compile without warnings, return safe defaults and never crash the runner; each TODO names the exercise step.

`mcal/src/Port.c`:

```c id=t4-mcal-src-port-c create=mcal/src/Port.c
/* Port.c - Port driver, generic part. YOUR CODE (exercise step 1).
 * This part checks parameters, reports DET errors and keeps state. It never touches registers:
 * it calls Port_Hw_InitPin / Port_Hw_Apply in <flavour>/Port_Hw.c (see mcal/include/Mcal_Hw.h).
 * Report errors with Det_ReportError(PORT_MODULE_ID, PORT_INSTANCE_ID, <PORT_SID_...>, <PORT_E_...>).
 * Reference: SWS Port Driver R4.4, chapter 8 (API) and 7.x (errors). */
#include "Mcal_Hw.h"
#include "Det.h"

/* TODO step 1: state. You need the configuration pointer (NULL_PTR = not initialised) and,
 * per configured pin, its current direction and mode. */

void Port_Lab_Reset(void)
{
    /* TODO step 1: forget the configuration pointer, so that every API reports PORT_E_UNINIT again */
}

void Port_Init(const Port_ConfigType *ConfigPtr)
{
    /* TODO step 1:
     * - ConfigPtr == NULL_PTR: report PORT_E_INIT_FAILED and return
     * - for every pin of ConfigPtr->Pins: Port_Hw_InitPin(pin), remember its Direction and Mode
     * - store ConfigPtr (the driver is now initialised) */
    (void)ConfigPtr;
}

void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction)
{
    /* TODO step 1, checks in this order:
     * - not initialised: PORT_E_UNINIT
     * - Pin not in the configuration: PORT_E_PARAM_PIN
     * - the pin's DirectionChangeable is FALSE: PORT_E_DIRECTION_UNCHANGEABLE
     * then remember the direction and call Port_Hw_Apply(pin, Direction, <its current mode>) */
    (void)Pin;
    (void)Direction;
}

void Port_RefreshPortDirection(void)
{
    /* TODO step 1:
     * - not initialised: PORT_E_UNINIT
     * - for every pin whose DirectionChangeable is FALSE: apply its configured Direction again
     *   (pins that may change direction are left alone) */
}

void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode)
{
    /* TODO step 1, checks in this order:
     * - not initialised: PORT_E_UNINIT
     * - Pin not in the configuration: PORT_E_PARAM_PIN
     * - ModeChangeable is FALSE: PORT_E_MODE_UNCHANGEABLE
     * - bit Mode of AllowedModes is 0: PORT_E_PARAM_INVALID_MODE
     * then remember the mode and call Port_Hw_Apply(pin, <its current direction>, Mode) */
    (void)Pin;
    (void)Mode;
}
```

`mcal/src/aurix/Port_Hw.c`:

```c id=t4-mcal-src-aurix-port-hw-c create=mcal/src/aurix/Port_Hw.c
/* aurix/Port_Hw.c - Port driver, AURIX part. YOUR CODE (exercise step 1; step 6 if you start on SPC58).
 * Registers (vmcu/aurix/regs.h): Pn_OMR sets/clears output latch bits, Pn_IOCR0/4/8/12 hold a
 * 5-bit PCx code per pin. Use Vmcu_AurixPort(VMCU_PIN_PORT(pin)) to find the port and
 * VMCU_PIN_INDEX(pin) for the pin number inside it. Access registers ONLY with VMCU_READ32,
 * VMCU_WRITE32 and VMCU_MODIFY32. */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Port_Hw_InitPin(const Port_PinConfigType *pin)
{
    /* TODO step 1:
     * 1. write the initial level through OMR: PORT_OMR_PS(i) for STD_HIGH, PORT_OMR_PCL(i) for STD_LOW
     *    (first, so the pin does not glitch when it becomes an output)
     * 2. write pin->InitReg (the PCx code the generator computed) into the pin's IOCR field:
     *    register IOCR[PORT_IOCR_INDEX(i)], mask PORT_IOCR_PC_MASK(i), shift PORT_IOCR_PC_SHIFT(i) */
    (void)pin;
}

void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode)
{
    /* TODO step 1: compute the PCx code and write it into the pin's IOCR field
     * - output: PORT_PC_OUTPUT | (PORT_PC_OPENDRAIN if pin->OpenDrain) | mode (0 = GPIO, 1..7 = ALTn)
     * - input:  PORT_PC_INPUT_PULLUP / _PULLDOWN / _NOPULL from pin->Pull */
    (void)pin;
    (void)dir;
    (void)mode;
}
```

`mcal/src/spc58/Port_Hw.c`:

```c id=t4-mcal-src-spc58-port-hw-c create=mcal/src/spc58/Port_Hw.c
/* spc58/Port_Hw.c - Port driver, SPC58 part. YOUR CODE (exercise step 1; step 6 if you start on AURIX).
 * Registers (vmcu/spc58/regs.h): SIUL2_MSCR[pin] configures the pad (OBE, ODE, IBE, PUS, PUE, SSS),
 * SIUL2_GPDO[pin] is the output level (one byte per pin). The lab pin ID is the MSCR index.
 * Access registers ONLY with VMCU_WRITE32/VMCU_READ32 (MSCR) and VMCU_WRITE8/VMCU_READ8 (GPDO). */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Port_Hw_InitPin(const Port_PinConfigType *pin)
{
    /* TODO step 1:
     * 1. write the initial level to SIUL2->GPDO[pin->Pin] (1 for STD_HIGH, 0 for STD_LOW)
     *    (first, so the pin does not glitch when its output buffer turns on)
     * 2. write pin->InitReg (the MSCR value the generator computed) to SIUL2->MSCR[pin->Pin] */
    (void)pin;
}

void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode)
{
    /* TODO step 1: build the MSCR value and write it
     * - always SIUL2_MSCR_IBE (so Dio can read the pad back)
     * - pull: UP = PUE | PUS, DOWN = PUE, NONE = neither
     * - output: add SIUL2_MSCR_OBE, the mode in SSS (0 = GPIO), and SIUL2_MSCR_ODE if pin->OpenDrain */
    (void)pin;
    (void)dir;
    (void)mode;
}
```

`mcal/src/Dio.c`:

```c id=t4-mcal-src-dio-c create=mcal/src/Dio.c
/* Dio.c - DIO driver, generic part. YOUR CODE (exercise step 2).
 * Checks the IDs against the generated lists in Dio_Lcfg.c (Dio_ConfiguredChannels,
 * Dio_ConfiguredPorts, Dio_ChannelGroups) and calls the Dio_Hw_* functions in <flavour>/Dio_Hw.c.
 * Report errors with Det_ReportError(DIO_MODULE_ID, DIO_INSTANCE_ID, <DIO_SID_...>, <DIO_E_...>).
 * Reference: SWS DIO Driver R4.4, chapter 8. */
#include "Mcal_Hw.h"
#include "Det.h"

Dio_LevelType Dio_ReadChannel(Dio_ChannelType ChannelId)
{
    /* TODO step 2: unknown channel -> DIO_E_PARAM_INVALID_CHANNEL_ID, return STD_LOW;
     * otherwise return Dio_Hw_ReadChannel(ChannelId) */
    (void)ChannelId;
    return STD_LOW;
}

void Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level)
{
    /* TODO step 2: unknown channel -> DIO_E_PARAM_INVALID_CHANNEL_ID; otherwise Dio_Hw_WriteChannel */
    (void)ChannelId;
    (void)Level;
}

Dio_PortLevelType Dio_ReadPort(Dio_PortType PortId)
{
    /* TODO step 2: unknown port -> DIO_E_PARAM_INVALID_PORT_ID, return 0; otherwise Dio_Hw_ReadPort */
    (void)PortId;
    return 0u;
}

void Dio_WritePort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    /* TODO step 2: unknown port -> DIO_E_PARAM_INVALID_PORT_ID; otherwise write all 16 pins
     * (Dio_Hw_WritePortMasked with mask 0xFFFF) */
    (void)PortId;
    (void)Level;
}

Dio_PortLevelType Dio_ReadChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr)
{
    /* TODO step 2: NULL_PTR or not one of &Dio_ChannelGroups[i] -> DIO_E_PARAM_INVALID_GROUP, return 0;
     * otherwise (port level & mask) >> offset */
    (void)ChannelGroupIdPtr;
    return 0u;
}

void Dio_WriteChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr, Dio_PortLevelType Level)
{
    /* TODO step 2: same check as Dio_ReadChannelGroup; then write (Level << offset) into the
     * pins of mask only (Dio_Hw_WritePortMasked) */
    (void)ChannelGroupIdPtr;
    (void)Level;
}

Dio_LevelType Dio_FlipChannel(Dio_ChannelType ChannelId)
{
    /* TODO step 2: unknown channel -> DIO_E_PARAM_INVALID_CHANNEL_ID, return STD_LOW;
     * otherwise return Dio_Hw_FlipChannel(ChannelId) (the level after the flip) */
    (void)ChannelId;
    return STD_LOW;
}
```

`mcal/src/aurix/Dio_Hw.c`:

```c id=t4-mcal-src-aurix-dio-hw-c create=mcal/src/aurix/Dio_Hw.c
/* aurix/Dio_Hw.c - DIO driver, AURIX part. YOUR CODE (exercise step 2; step 6 if you start on SPC58).
 * Pn_IN holds the pad levels. Pn_OMR changes output latch bits in ONE write: bit i sets pin i,
 * bit i+16 clears it, both bits toggle it. Never read-modify-write Pn_OUT: an interrupt between the
 * read and the write could lose another pin's change (a test checks this).
 * Channel = lab pin ID: port VMCU_PIN_PORT(ch), pin VMCU_PIN_INDEX(ch); port registers: Vmcu_AurixPort(port). */
#include "Mcal_Hw.h"
#include "vmcu.h"

Dio_LevelType Dio_Hw_ReadChannel(Dio_ChannelType ch)
{
    /* TODO step 2: bit VMCU_PIN_INDEX(ch) of the port's IN register */
    (void)ch;
    return STD_LOW;
}

void Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level)
{
    /* TODO step 2: one OMR write, PORT_OMR_PS(i) or PORT_OMR_PCL(i) */
    (void)ch;
    (void)level;
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_ChannelType ch)
{
    /* TODO step 2: one OMR write with both PS and PCL bits, then return the pad level */
    (void)ch;
    return STD_LOW;
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType port)
{
    /* TODO step 2: the low 16 bits of IN */
    (void)port;
    return 0u;
}

void Dio_Hw_WritePortMasked(Dio_PortType port, Dio_PortLevelType level, Dio_PortLevelType mask)
{
    /* TODO step 2: one OMR write: set bits = level & mask, clear bits = ~level & mask (shifted by 16) */
    (void)port;
    (void)level;
    (void)mask;
}
```

`mcal/src/spc58/Dio_Hw.c`:

```c id=t4-mcal-src-spc58-dio-hw-c create=mcal/src/spc58/Dio_Hw.c
/* spc58/Dio_Hw.c - DIO driver, SPC58 part. YOUR CODE (exercise step 2; step 6 if you start on AURIX).
 * SIUL2_GPDO[pin] (output) and SIUL2_GPDI[pin] (pad level) are one byte per pin, data in bit 0,
 * so a single-pin write is atomic by design. GPDI reads 0 unless the pin's MSCR.IBE = 1.
 * Channel = lab pin ID = GPDO/GPDI index; port p holds pins p*16 .. p*16+15.
 * Use VMCU_READ8 / VMCU_WRITE8 for these byte registers. */
#include "Mcal_Hw.h"
#include "vmcu.h"

Dio_LevelType Dio_Hw_ReadChannel(Dio_ChannelType ch)
{
    /* TODO step 2: bit 0 of SIUL2->GPDI[ch] */
    (void)ch;
    return STD_LOW;
}

void Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level)
{
    /* TODO step 2: write 1 or 0 to SIUL2->GPDO[ch] */
    (void)ch;
    (void)level;
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_ChannelType ch)
{
    /* TODO step 2: write the inverse of GPDO[ch], then return the pad level from GPDI[ch] */
    (void)ch;
    return STD_LOW;
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType port)
{
    /* TODO step 2: build a 16-bit value from GPDI[port*16 + i], i = 0..15 */
    (void)port;
    return 0u;
}

void Dio_Hw_WritePortMasked(Dio_PortType port, Dio_PortLevelType level, Dio_PortLevelType mask)
{
    /* TODO step 2: for every bit i set in mask, write bit i of level to GPDO[port*16 + i] */
    (void)port;
    (void)level;
    (void)mask;
}
```

`mcal/src/Mcu.c`:

```c id=t4-mcal-src-mcu-c create=mcal/src/Mcu.c
/* Mcu.c - MCU driver, generic part. YOUR CODE (exercise step 3).
 * Calls Mcu_Hw_StartPll / Mcu_Hw_PllLocked / Mcu_Hw_SwitchToPll in <flavour>/Mcu_Hw.c.
 * Report errors with Det_ReportError(MCU_MODULE_ID, MCU_INSTANCE_ID, <MCU_SID_...>, <MCU_E_...>).
 * Reference: SWS MCU Driver R4.4, chapter 8. */
#include "Mcal_Hw.h"
#include "Det.h"

/* TODO step 3: state: the configuration pointer, and the clock setting passed to Mcu_InitClock */

void Mcu_Lab_Reset(void)
{
    /* TODO step 3: forget the configuration and the clock setting */
}

void Mcu_Init(const Mcu_ConfigType *ConfigPtr)
{
    /* TODO step 3: NULL_PTR -> MCU_E_PARAM_CONFIG; otherwise store it */
    (void)ConfigPtr;
}

Std_ReturnType Mcu_InitClock(Mcu_ClockType ClockSetting)
{
    /* TODO step 3: not initialised -> MCU_E_UNINIT; ClockSetting >= ClockSettingCount -> MCU_E_PARAM_CLOCK
     * (both return E_NOT_OK); otherwise remember the setting, Mcu_Hw_StartPll(setting), return E_OK */
    (void)ClockSetting;
    return E_NOT_OK;
}

Mcu_PllStatusType Mcu_GetPllStatus(void)
{
    /* TODO step 3: not initialised -> MCU_E_UNINIT and MCU_PLL_STATUS_UNDEFINED;
     * otherwise MCU_PLL_LOCKED or MCU_PLL_UNLOCKED from Mcu_Hw_PllLocked() */
    return MCU_PLL_STATUS_UNDEFINED;
}

Std_ReturnType Mcu_DistributePllClock(void)
{
    /* TODO step 3: not initialised -> MCU_E_UNINIT; no Mcu_InitClock yet or PLL not locked ->
     * MCU_E_PLL_NOT_LOCKED (both return E_NOT_OK and change nothing);
     * otherwise Mcu_Hw_SwitchToPll(setting) and return E_OK */
    return E_NOT_OK;
}
```

`mcal/src/aurix/Mcu_Hw.c`:

```c id=t4-mcal-src-aurix-mcu-hw-c create=mcal/src/aurix/Mcu_Hw.c
/* aurix/Mcu_Hw.c - MCU driver, AURIX part. YOUR CODE (exercise step 3; step 6 if you start on SPC58).
 * SCU registers (vmcu/aurix/regs.h, lab layout bit positions):
 *   SYSPLLCON0: NDIV, PDIV, PLLPWD    SYSPLLCON1: K2DIV    SYSPLLSTAT: PLOCK    CCUCON0: STMDIV, CLKSEL
 *   fPLL = 20 MHz * (NDIV+1) / ((PDIV+1) * (K2DIV+1)); PLOCK is set 50 us after SYSPLLCON0 is written. */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs)
{
    /* TODO step 3: write K2DIV (cs->K2div) to SYSPLLCON1, then NDIV, PDIV and PLLPWD to SYSPLLCON0 */
    (void)cs;
}

boolean Mcu_Hw_PllLocked(void)
{
    /* TODO step 3: TRUE when SYSPLLSTAT.PLOCK is 1 */
    return FALSE;
}

void Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs)
{
    /* TODO step 3: one CCUCON0 write: CLKSEL = 1 (PLL0) and STMDIV = cs->StmDiv */
    (void)cs;
}
```

`mcal/src/spc58/Mcu_Hw.c`:

```c id=t4-mcal-src-spc58-mcu-hw-c create=mcal/src/spc58/Mcu_Hw.c
/* spc58/Mcu_Hw.c - MCU driver, SPC58 part. YOUR CODE (exercise step 3; step 6 if you start on AURIX).
 * Registers (vmcu/spc58/regs.h, lab layout bit positions):
 *   PLLDIG_PLL0DV: PREDIV, MFD, RFDPHI; fPHI = 40 MHz * MFD / (PREDIV * RFDPHI); PLL0SR.LOCK after 50 us
 *   MC_CGM_SC_DC0: DE, DIV (divide by DIV + 1) -> fPER, the PIT clock
 *   MC_ME: DRUN_MC.SYSCLK selects the clock; a mode change applies it:
 *          MCTL = DRUN | key 0x5AF0, then MCTL = DRUN | key 0xA50F; GS.S_MTRANS is 1 while it runs (10 us) */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs)
{
    /* TODO step 3: write PREDIV, MFD and RFDPHI (cs->Prediv, cs->Mfd, cs->Rfdphi) to PLLDIG->PLL0DV */
    (void)cs;
}

boolean Mcu_Hw_PllLocked(void)
{
    /* TODO step 3: TRUE when PLLDIG_PLL0SR.LOCK is 1 */
    return FALSE;
}

void Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs)
{
    /* TODO step 3:
     * 1. MC_CGM->SC_DC0 = DE | (cs->PerDiv - 1) in DIV
     * 2. MC_ME->DRUN_MC = MC_ME_SYSCLK_PLL_PHI
     * 3. the two MCTL writes (target mode DRUN, key then inverted key)
     * 4. wait while MC_ME->GS has S_MTRANS set (every register read advances virtual time) */
    (void)cs;
}
```

`mcal/src/Gpt.c`:

```c id=t4-mcal-src-gpt-c create=mcal/src/Gpt.c
/* Gpt.c - GPT driver, generic part. YOUR CODE (exercise step 4).
 * Keeps per-channel state and calls the Gpt_Hw_* functions in <flavour>/Gpt_Hw.c.
 * Report errors with Det_ReportError(GPT_MODULE_ID, GPT_INSTANCE_ID, <GPT_SID_...>, <GPT_E_...>).
 * Reference: SWS GPT Driver R4.4, chapter 7 (channel states) and chapter 8. */
#include "Mcal_Hw.h"
#include "Det.h"
#include "vmcu.h"   /* lab: only for the dashboard's gpt event (Vmcu_Emitf, Vmcu_Now) */

/* TODO step 4: state. The configuration pointer, and per channel (up to 4):
 * - its state: initialised (never started), running, stopped or expired (one-shot only)
 * - the target value passed to Gpt_StartTimer
 * - the elapsed time captured when it was stopped
 * - whether its notification is enabled */

void Gpt_Lab_Reset(void)
{
    /* TODO step 4: forget the configuration */
}

void Gpt_Init(const Gpt_ConfigType *ConfigPtr)
{
    /* TODO step 4: already initialised -> GPT_E_ALREADY_INITIALIZED; NULL_PTR -> GPT_E_INIT_FAILED;
     * otherwise every channel: initialised state, notification off; Gpt_Hw_Init(ConfigPtr); store it */
    (void)ConfigPtr;
}

void Gpt_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value)
{
    /* TODO step 4: GPT_E_UNINIT; Channel >= ChannelCount -> GPT_E_PARAM_CHANNEL; running -> GPT_E_BUSY;
     * Value == 0 or above TickValueMax -> GPT_E_PARAM_VALUE; then state running, Gpt_Hw_Start */
    (void)Channel;
    (void)Value;
}

void Gpt_StopTimer(Gpt_ChannelType Channel)
{
    /* TODO step 4: UNINIT / PARAM_CHANNEL checks; not running -> no error, no action;
     * otherwise capture Gpt_Hw_Elapsed, Gpt_Hw_Stop, state stopped */
    (void)Channel;
}

Gpt_ValueType Gpt_GetTimeElapsed(Gpt_ChannelType Channel)
{
    /* TODO step 4: UNINIT / PARAM_CHANNEL checks (return 0); running: Gpt_Hw_Elapsed;
     * stopped: the captured value; expired: the target; never started: 0 */
    (void)Channel;
    return 0u;
}

Gpt_ValueType Gpt_GetTimeRemaining(Gpt_ChannelType Channel)
{
    /* TODO step 4: UNINIT / PARAM_CHANNEL checks (return 0); running: target - elapsed;
     * stopped: target - captured; expired or never started: 0 */
    (void)Channel;
    return 0u;
}

void Gpt_EnableNotification(Gpt_ChannelType Channel)
{
    /* TODO step 4: UNINIT / PARAM_CHANNEL checks; no Notification configured -> GPT_E_PARAM_CHANNEL;
     * otherwise enable */
    (void)Channel;
}

void Gpt_DisableNotification(Gpt_ChannelType Channel)
{
    /* TODO step 4: same checks as Gpt_EnableNotification, then disable */
    (void)Channel;
}

void Gpt_Lab_Isr(uint8 hwChannel)
{
    /* TODO step 4: called from the Hw part's interrupt service routine. For the running channel that
     * uses hwChannel: Gpt_Hw_Expired(channel, target); a one-shot channel becomes expired; if its
     * notification is enabled, emit the dashboard event and call it:
     *   Vmcu_Emitf("{\"type\":\"gpt\",\"t\":%llu,\"channel\":%u,\"kind\":\"notification\"}",
     *              (unsigned long long)Vmcu_Now(), (unsigned)channelIndex);
     *   cfg->Notification(); */
    (void)hwChannel;
}
```

`mcal/src/aurix/Gpt_Hw.c`:

```c id=t4-mcal-src-aurix-gpt-hw-c create=mcal/src/aurix/Gpt_Hw.c
/* aurix/Gpt_Hw.c - GPT driver, AURIX part. YOUR CODE (exercise step 4; step 6 if you start on SPC58).
 * Hardware channel h = STM(h / 2) compare (h % 2): 0 STM0_CMP0, 1 STM0_CMP1, 2 STM1_CMP0, 3 STM1_CMP1.
 * The STM counts up for ever (TIM0). A channel is a compare value CMPx plus an interrupt:
 *   CMCON: MSIZEx must be 31 and MSTARTx 0 (compare all 32 bits)
 *   ICR: CMPxEN enables the compare interrupt, CMPxIR is its flag; ISCR: CMPxIRR clears the flag
 *   SRC->STMSR[stm][cmp]: SRE must be 1 for the interrupt to reach the CPU
 * A compare matches ONCE: a continuous channel moves CMPx forward by one period in its interrupt.
 * Install one ISR per used hardware channel with Irq_Install(IRQ_STM0_SR0 + h, isr); each ISR
 * calls Gpt_Lab_Isr(h). */
#include "Mcal_Hw.h"
#include "vmcu.h"

/* TODO step 4: per hardware channel, the TIM0 value at which the current period started */

void Gpt_Hw_Init(const Gpt_ConfigType *cfg)
{
    /* TODO step 4: for every configured channel: CMCON fields, CMPxEN off, SRE on, Irq_Install */
    (void)cfg;
}

void Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    /* TODO step 4: start = TIM0; CMPx = start + value; clear CMPxIR (ISCR); set CMPxEN */
    (void)ch;
    (void)value;
}

void Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch)
{
    /* TODO step 4: clear CMPxEN */
    (void)ch;
}

Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch)
{
    /* TODO step 4: TIM0 - start (unsigned subtraction handles the wrap) */
    (void)ch;
    return 0u;
}

void Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    /* TODO step 4: clear CMPxIR. Continuous: start += value, CMPx = start + value (add to the old
     * start, not to TIM0, or every period gets longer by the interrupt latency). One-shot: clear CMPxEN. */
    (void)ch;
    (void)value;
}
```

`mcal/src/spc58/Gpt_Hw.c`:

```c id=t4-mcal-src-spc58-gpt-hw-c create=mcal/src/spc58/Gpt_Hw.c
/* spc58/Gpt_Hw.c - GPT driver, SPC58 part. YOUR CODE (exercise step 4; step 6 if you start on AURIX).
 * Hardware channel h = PIT channel h. PIT_MCR.MDIS = 1 after reset (module off).
 *   LDVAL: the period is LDVAL + 1 ticks. CVAL counts down from LDVAL and reloads by itself.
 *   TCTRL: TEN starts the channel, TIE enables its interrupt. TFLG.TIF: write 1 to clear.
 *   INTC->PSR[h]: priority; 0 means the interrupt never reaches the CPU.
 * Install one ISR per used hardware channel with Irq_Install(IRQ_PIT_CH0 + h, isr); each ISR
 * calls Gpt_Lab_Isr(h). */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Gpt_Hw_Init(const Gpt_ConfigType *cfg)
{
    /* TODO step 4: MCR = 0; for every configured channel: TCTRL = 0, PSR = 1, Irq_Install */
    (void)cfg;
}

void Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    /* TODO step 4: LDVAL = value - 1; clear TIF; TCTRL = TEN | TIE */
    (void)ch;
    (void)value;
}

void Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch)
{
    /* TODO step 4: TCTRL = 0 */
    (void)ch;
}

Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch)
{
    /* TODO step 4: LDVAL - CVAL */
    (void)ch;
    return 0u;
}

void Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    /* TODO step 4: clear TIF; a one-shot channel also clears TEN. Continuous needs nothing more:
     * the PIT reloads LDVAL by itself. */
    (void)ch;
    (void)value;
}
```

`app/App.h`:

```c id=t4-app-app-h create=app/App.h
/* App.h - door-lock application: start-up and the 10 ms Gpt notification */
#ifndef APP_H
#define APP_H

void App_Init(void);                  /* clocks, Port, Gpt; starts the 10 ms task */
void App_Gpt10msNotification(void);   /* configured as GptNotification of channel Task10ms */

#endif /* APP_H */
```

`app/App.c`:

```c id=t4-app-app-c create=app/App.c
/* App.c - start-up sequence of the door-lock application.
 * Uses only MCAL APIs and generated configuration symbols: the same file runs on both chips. */
#include "App.h"
#include "DoorLock.h"
#include "Mcu.h"
#include "Port.h"
#include "Gpt.h"

void App_Init(void)
{
    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(McuConf_McuClockSettingConfig_Main);
    while (Mcu_GetPllStatus() == MCU_PLL_UNLOCKED) {
        /* the PLL needs about 50 us to lock */
    }
    (void)Mcu_DistributePllClock();
    Port_Init(&Port_Config);
    DoorLock_Init();
    Gpt_Init(&Gpt_Config);
    Gpt_EnableNotification(GptConf_GptChannelConfiguration_Task10ms);
    Gpt_StartTimer(GptConf_GptChannelConfiguration_Task10ms, GptConf_TickFrequency_Task10ms / 100u);   /* 10 ms */
}

void App_Gpt10msNotification(void)
{
    DoorLock_MainFunction();
}
```

`app/DoorLock.h`:

```c id=t4-app-doorlock-h create=app/DoorLock.h
/* DoorLock.h - debounced door switch toggles the lock; the lock LED shows the state */
#ifndef DOORLOCK_H
#define DOORLOCK_H

void DoorLock_Init(void);           /* locked, LED on */
void DoorLock_MainFunction(void);   /* call every 10 ms */

#endif /* DOORLOCK_H */
```

`app/DoorLock.c`:

```c id=t4-app-doorlock-c create=app/DoorLock.c
/* DoorLock.c - 10 ms task.
 * The door switch is active low (pull-up, switch to GND). A new switch level is accepted after
 * 3 equal samples in a row (30 ms). Each accepted press toggles the lock.
 * Locked: LED on. Unlocked: LED off, then toggles every 500 ms. */
#include "DoorLock.h"
#include "Dio.h"

#define DEBOUNCE_SAMPLES 3u
#define BLINK_TICKS      50u   /* 50 x 10 ms = 500 ms */

static Dio_LevelType s_stable;   /* debounced switch level */
static uint8         s_count;    /* samples in a row that differ from s_stable */
static boolean       s_locked;
static uint8         s_blink;

void DoorLock_Init(void)
{
    s_stable = STD_HIGH;   /* released */
    s_count = 0u;
    s_locked = TRUE;
    s_blink = 0u;
    Dio_WriteChannel(DioConf_DioChannel_LockLed, STD_HIGH);
}

void DoorLock_MainFunction(void)
{
    Dio_LevelType level;
    /* blink first, so the tick that unlocks does not count towards the first 500 ms */
    if (!s_locked && ++s_blink >= BLINK_TICKS) {
        s_blink = 0u;
        (void)Dio_FlipChannel(DioConf_DioChannel_LockLed);
    }
    level = Dio_ReadChannel(DioConf_DioChannel_DoorSwitch);
    if (level == s_stable) {
        s_count = 0u;
    } else if (++s_count >= DEBOUNCE_SAMPLES) {
        s_stable = level;
        s_count = 0u;
        if (level == STD_LOW) {   /* pressed */
            s_locked = s_locked ? FALSE : TRUE;
            s_blink = 0u;
            Dio_WriteChannel(DioConf_DioChannel_LockLed, s_locked ? STD_HIGH : STD_LOW);
        }
    }
}
```

`app/main.c`:

```c id=t4-app-main-c create=app/main.c
/* main.c - runs the door-lock application on the virtual MCU.
 * Flags: --events (JSON event stream on stdout), --pace <x> (real-time factor), --max-ms <n> */
#include "App.h"
#include "Board_Cfg.h"
#include "vmcu.h"

int main(int argc, char **argv)
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_Start(argc, argv);
    App_Init();
    while (Vmcu_Running()) {
        Vmcu_WaitForInterrupt();   /* stand-in for the OS idle loop */
    }
    return Vmcu_Finish();
}
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t4-mcal-src-port-c t4-mcal-src-aurix-port-hw-c t4-mcal-src-spc58-port-hw-c t4-mcal-src-dio-c \
  t4-mcal-src-aurix-dio-hw-c t4-mcal-src-spc58-dio-hw-c t4-mcal-src-mcu-c t4-mcal-src-aurix-mcu-hw-c \
  t4-mcal-src-spc58-mcu-hw-c t4-mcal-src-gpt-c t4-mcal-src-aurix-gpt-hw-c t4-mcal-src-spc58-gpt-hw-c \
  t4-app-app-h t4-app-app-c t4-app-doorlock-h t4-app-doorlock-c \
  t4-app-main-c
```

- [ ] **Step 4: Run the tests against the skeletons**

```bash
python tools/build.py test --flavor aurix
python tools/build.py test --flavor spc58
python tools/build.py test --flavor aurix --step 0
```

Expected (no compiler warnings, no crash, `FAIL` lines for the unimplemented steps):

```text
Step 0 · Vmcu: 18/18 passed
Step 1 · Port: 0/12 passed
Step 2 · Dio: 0/9 passed
Step 3 · Mcu: 0/8 passed
Step 4 · Gpt: 2/15 passed
Step 5 · App: 1/5 passed
PASS  [1] Src   drivers_use_vmcu_macros_for_registers
PASS  [5] Src   app_has_no_chip_specific_symbols
Step 7 · Gen: 17/17 passed
RESULT (aurix): 40/86 passed
```

SPC58: the same with `Vmcu: 17/17` and `RESULT (spc58): 39/85 passed`. With `--step 0`: `RESULT (aurix): 18/18 passed` and exit code 0.

- [ ] **Step 5: Check that the source checks catch violations**

```bash
python -c "import sys; sys.path.insert(0, 'tools'); import build, re; t = build.strip_vmcu_calls(build.strip_comments('a = VMCU_READ32(p->IN); p->OUT = 1; /* p->OMR */')); print(re.findall(r'->\\s*(%s)\\b' % build.REG_FIELDS, t)); print(re.findall(build.FLAVOR_SYMBOLS, 'Dio_WriteChannel(x); P00->OUT; SIUL2_MSCR_OBE; STM0'))"
```

Expected: `['OUT']` then `['P00', 'SIUL2_MSCR_OBE', 'STM0']`.

- [ ] **Step 6: Commit**

```bash
rtk git add tools/build.py tests/lab_test.h tests/test_port.c tests/test_dio.c tests/test_mcu.c tests/test_gpt.c tests/test_app.c mcal/src app
rtk git commit -m "feat(mcal-lab): build.py, bo test theo buoc, khung driver cho hoc vien, ung dung khoa cua" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 5: Reference drivers (Port, Dio, Mcu, Gpt) for both chips

**Files:**
- Create: `mcal/reference/Port.c`, `Dio.c`, `Mcu.c`, `Gpt.c`; `mcal/reference/aurix/{Port,Dio,Mcu,Gpt}_Hw.c`; `mcal/reference/spc58/{Port,Dio,Mcu,Gpt}_Hw.c`

**Interfaces:**
- Consumes: `Mcal_Hw.h` and the API headers (Task 3), `vmcu.h` and both register sheets (Tasks 1–2), the tests (Task 4).
- Produces: a complete implementation that the dashboard (Task 6) runs with `--ref`.

- [ ] **Step 1: Run the reference build to see it fail**

```bash
python tools/build.py test --flavor aurix --ref
```

Expected: link errors for every driver symbol (`mcal/reference` is empty), ending with `compile failed`.

- [ ] **Step 2: Write the reference drivers**

`mcal/reference/Port.c`:

```c id=t5-mcal-reference-port-c create=mcal/reference/Port.c
/* Port.c - Port driver, generic part (reference). Registers are touched only in <flavour>/Port_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

#define PORT_LAB_MAX_PINS 64u

static const Port_ConfigType *s_cfg;
static Port_PinDirectionType  s_dir[PORT_LAB_MAX_PINS];
static Port_PinModeType       s_mode[PORT_LAB_MAX_PINS];

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(PORT_MODULE_ID, PORT_INSTANCE_ID, sid, err);
}

/* index of Pin in the configuration, or -1 */
static sint32 find_pin(Port_PinType Pin)
{
    uint16 i;
    for (i = 0u; i < s_cfg->PinCount; i++) {
        if (s_cfg->Pins[i].Pin == Pin) return (sint32)i;
    }
    return -1;
}

void Port_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
}

void Port_Init(const Port_ConfigType *ConfigPtr)
{
    uint16 i;
    if (ConfigPtr == NULL_PTR || ConfigPtr->PinCount > PORT_LAB_MAX_PINS) {
        report(PORT_SID_INIT, PORT_E_INIT_FAILED);
        return;
    }
    for (i = 0u; i < ConfigPtr->PinCount; i++) {
        const Port_PinConfigType *pin = &ConfigPtr->Pins[i];
        Port_Hw_InitPin(pin);
        s_dir[i] = pin->Direction;
        s_mode[i] = pin->Mode;
    }
    s_cfg = ConfigPtr;
}

void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction)
{
    sint32 idx;
    if (s_cfg == NULL_PTR) { report(PORT_SID_SET_PIN_DIRECTION, PORT_E_UNINIT); return; }
    idx = find_pin(Pin);
    if (idx < 0) { report(PORT_SID_SET_PIN_DIRECTION, PORT_E_PARAM_PIN); return; }
    if (!s_cfg->Pins[idx].DirectionChangeable) { report(PORT_SID_SET_PIN_DIRECTION, PORT_E_DIRECTION_UNCHANGEABLE); return; }
    s_dir[idx] = Direction;
    Port_Hw_Apply(&s_cfg->Pins[idx], Direction, s_mode[idx]);
}

void Port_RefreshPortDirection(void)
{
    uint16 i;
    if (s_cfg == NULL_PTR) { report(PORT_SID_REFRESH_PORT_DIRECTION, PORT_E_UNINIT); return; }
    for (i = 0u; i < s_cfg->PinCount; i++) {
        const Port_PinConfigType *pin = &s_cfg->Pins[i];
        if (pin->DirectionChangeable) continue;   /* SWS_Port_00061: only pins whose direction is fixed */
        s_dir[i] = pin->Direction;
        Port_Hw_Apply(pin, pin->Direction, s_mode[i]);
    }
}

void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode)
{
    sint32 idx;
    if (s_cfg == NULL_PTR) { report(PORT_SID_SET_PIN_MODE, PORT_E_UNINIT); return; }
    idx = find_pin(Pin);
    if (idx < 0) { report(PORT_SID_SET_PIN_MODE, PORT_E_PARAM_PIN); return; }
    if (!s_cfg->Pins[idx].ModeChangeable) { report(PORT_SID_SET_PIN_MODE, PORT_E_MODE_UNCHANGEABLE); return; }
    if (Mode > 15u || (s_cfg->Pins[idx].AllowedModes & (1u << Mode)) == 0u) {
        report(PORT_SID_SET_PIN_MODE, PORT_E_PARAM_INVALID_MODE);
        return;
    }
    s_mode[idx] = Mode;
    Port_Hw_Apply(&s_cfg->Pins[idx], s_dir[idx], Mode);
}
```

`mcal/reference/aurix/Port_Hw.c`:

```c id=t5-mcal-reference-aurix-port-hw-c create=mcal/reference/aurix/Port_Hw.c
/* aurix/Port_Hw.c - Port driver, AURIX part (reference): Pn_OMR for the level, Pn_IOCRx.PCy for the pad */
#include "Mcal_Hw.h"
#include "vmcu.h"

static void write_pc(uint16 pinId, uint32 pc)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(pinId));
    uint8 idx = VMCU_PIN_INDEX(pinId);
    VMCU_MODIFY32(port->IOCR[PORT_IOCR_INDEX(idx)], PORT_IOCR_PC_MASK(idx), pc << PORT_IOCR_PC_SHIFT(idx));
}

void Port_Hw_InitPin(const Port_PinConfigType *pin)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(pin->Pin));
    uint8 idx = VMCU_PIN_INDEX(pin->Pin);
    /* the level first: the pin must not glitch when its output driver turns on */
    VMCU_WRITE32(port->OMR, pin->Level == STD_HIGH ? PORT_OMR_PS(idx) : PORT_OMR_PCL(idx));
    write_pc(pin->Pin, pin->InitReg);
}

void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode)
{
    uint32 pc;
    if (dir == PORT_PIN_OUT) {
        pc = PORT_PC_OUTPUT | (pin->OpenDrain ? PORT_PC_OPENDRAIN : 0u) | ((uint32)mode & PORT_PC_ALT_MASK);
    } else {
        pc = pin->Pull == PORT_PULL_UP ? PORT_PC_INPUT_PULLUP
           : pin->Pull == PORT_PULL_DOWN ? PORT_PC_INPUT_PULLDOWN : PORT_PC_INPUT_NOPULL;
    }
    write_pc(pin->Pin, pc);
}
```

`mcal/reference/spc58/Port_Hw.c`:

```c id=t5-mcal-reference-spc58-port-hw-c create=mcal/reference/spc58/Port_Hw.c
/* spc58/Port_Hw.c - Port driver, SPC58 part (reference): SIUL2_GPDO for the level, SIUL2_MSCR for the pad */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Port_Hw_InitPin(const Port_PinConfigType *pin)
{
    /* the level first: the pin must not glitch when its output buffer turns on */
    VMCU_WRITE8(SIUL2->GPDO[pin->Pin], pin->Level == STD_HIGH ? 1u : 0u);
    VMCU_WRITE32(SIUL2->MSCR[pin->Pin], pin->InitReg);
}

void Port_Hw_Apply(const Port_PinConfigType *pin, Port_PinDirectionType dir, Port_PinModeType mode)
{
    uint32 mscr = SIUL2_MSCR_IBE;   /* keep the input buffer on so the pad can be read back */
    if (pin->Pull == PORT_PULL_UP) mscr |= SIUL2_MSCR_PUE | SIUL2_MSCR_PUS;
    else if (pin->Pull == PORT_PULL_DOWN) mscr |= SIUL2_MSCR_PUE;
    if (dir == PORT_PIN_OUT) {
        mscr |= SIUL2_MSCR_OBE | ((uint32)mode & SIUL2_MSCR_SSS_MASK) << SIUL2_MSCR_SSS_SHIFT;
        if (pin->OpenDrain) mscr |= SIUL2_MSCR_ODE;
    }
    VMCU_WRITE32(SIUL2->MSCR[pin->Pin], mscr);
}
```

`mcal/reference/Dio.c`:

```c id=t5-mcal-reference-dio-c create=mcal/reference/Dio.c
/* Dio.c - DIO driver, generic part (reference). Registers are touched only in <flavour>/Dio_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(DIO_MODULE_ID, DIO_INSTANCE_ID, sid, err);
}

static boolean channel_ok(Dio_ChannelType ch)
{
    uint16 i;
    for (i = 0u; i < Dio_ConfiguredChannelCount; i++) if (Dio_ConfiguredChannels[i] == ch) return TRUE;
    return FALSE;
}

static boolean port_ok(Dio_PortType port)
{
    uint8 i;
    for (i = 0u; i < Dio_ConfiguredPortCount; i++) if (Dio_ConfiguredPorts[i] == port) return TRUE;
    return FALSE;
}

static boolean group_ok(const Dio_ChannelGroupType *g)
{
    uint8 i;
    if (g == NULL_PTR) return FALSE;
    for (i = 0u; i < Dio_ChannelGroupCount; i++) if (&Dio_ChannelGroups[i] == g) return TRUE;
    return FALSE;
}

Dio_LevelType Dio_ReadChannel(Dio_ChannelType ChannelId)
{
    if (!channel_ok(ChannelId)) { report(DIO_SID_READ_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID); return STD_LOW; }
    return Dio_Hw_ReadChannel(ChannelId);
}

void Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level)
{
    if (!channel_ok(ChannelId)) { report(DIO_SID_WRITE_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID); return; }
    Dio_Hw_WriteChannel(ChannelId, Level == STD_HIGH ? STD_HIGH : STD_LOW);
}

Dio_PortLevelType Dio_ReadPort(Dio_PortType PortId)
{
    if (!port_ok(PortId)) { report(DIO_SID_READ_PORT, DIO_E_PARAM_INVALID_PORT_ID); return 0u; }
    return Dio_Hw_ReadPort(PortId);
}

void Dio_WritePort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    if (!port_ok(PortId)) { report(DIO_SID_WRITE_PORT, DIO_E_PARAM_INVALID_PORT_ID); return; }
    Dio_Hw_WritePortMasked(PortId, Level, 0xFFFFu);
}

Dio_PortLevelType Dio_ReadChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr)
{
    if (!group_ok(ChannelGroupIdPtr)) { report(DIO_SID_READ_CHANNEL_GROUP, DIO_E_PARAM_INVALID_GROUP); return 0u; }
    return (Dio_PortLevelType)((Dio_Hw_ReadPort(ChannelGroupIdPtr->port) & ChannelGroupIdPtr->mask) >> ChannelGroupIdPtr->offset);
}

void Dio_WriteChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr, Dio_PortLevelType Level)
{
    if (!group_ok(ChannelGroupIdPtr)) { report(DIO_SID_WRITE_CHANNEL_GROUP, DIO_E_PARAM_INVALID_GROUP); return; }
    Dio_Hw_WritePortMasked(ChannelGroupIdPtr->port, (Dio_PortLevelType)(Level << ChannelGroupIdPtr->offset),
                           ChannelGroupIdPtr->mask);
}

Dio_LevelType Dio_FlipChannel(Dio_ChannelType ChannelId)
{
    if (!channel_ok(ChannelId)) { report(DIO_SID_FLIP_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID); return STD_LOW; }
    return Dio_Hw_FlipChannel(ChannelId);
}
```

`mcal/reference/aurix/Dio_Hw.c`:

```c id=t5-mcal-reference-aurix-dio-hw-c create=mcal/reference/aurix/Dio_Hw.c
/* aurix/Dio_Hw.c - DIO driver, AURIX part (reference).
 * Writes use Pn_OMR: one atomic write per change, no read-modify-write of Pn_OUT
 * (an interrupt between the read and the write would lose another pin's change). */
#include "Mcal_Hw.h"
#include "vmcu.h"

Dio_LevelType Dio_Hw_ReadChannel(Dio_ChannelType ch)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(ch));
    return (Dio_LevelType)((VMCU_READ32(port->IN) >> VMCU_PIN_INDEX(ch)) & 1u);
}

void Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(ch));
    uint8 idx = VMCU_PIN_INDEX(ch);
    VMCU_WRITE32(port->OMR, level == STD_HIGH ? PORT_OMR_PS(idx) : PORT_OMR_PCL(idx));
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_ChannelType ch)
{
    Vmcu_PortRegs *port = Vmcu_AurixPort(VMCU_PIN_PORT(ch));
    uint8 idx = VMCU_PIN_INDEX(ch);
    VMCU_WRITE32(port->OMR, PORT_OMR_PS(idx) | PORT_OMR_PCL(idx));   /* both bits set: toggle */
    return (Dio_LevelType)((VMCU_READ32(port->IN) >> idx) & 1u);
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType portId)
{
    return (Dio_PortLevelType)(VMCU_READ32(Vmcu_AurixPort(portId)->IN) & 0xFFFFu);
}

void Dio_Hw_WritePortMasked(Dio_PortType portId, Dio_PortLevelType level, Dio_PortLevelType mask)
{
    uint32 set = (uint32)(level & mask), clr = (uint32)(~level & mask);
    VMCU_WRITE32(Vmcu_AurixPort(portId)->OMR, set | (clr << 16));
}
```

`mcal/reference/spc58/Dio_Hw.c`:

```c id=t5-mcal-reference-spc58-dio-hw-c create=mcal/reference/spc58/Dio_Hw.c
/* spc58/Dio_Hw.c - DIO driver, SPC58 part (reference).
 * SIUL2 has one GPDO/GPDI byte per pin, so single-pin writes are atomic by design.
 * GPDI reads the pad only when MSCR.IBE = 1; the generator sets IBE on every DIO pin. */
#include "Mcal_Hw.h"
#include "vmcu.h"

Dio_LevelType Dio_Hw_ReadChannel(Dio_ChannelType ch)
{
    return (Dio_LevelType)(VMCU_READ8(SIUL2->GPDI[ch]) & 1u);
}

void Dio_Hw_WriteChannel(Dio_ChannelType ch, Dio_LevelType level)
{
    VMCU_WRITE8(SIUL2->GPDO[ch], level == STD_HIGH ? 1u : 0u);
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_ChannelType ch)
{
    VMCU_WRITE8(SIUL2->GPDO[ch], (VMCU_READ8(SIUL2->GPDO[ch]) & 1u) ^ 1u);
    return (Dio_LevelType)(VMCU_READ8(SIUL2->GPDI[ch]) & 1u);
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType port)
{
    Dio_PortLevelType v = 0u;
    uint8 i;
    for (i = 0u; i < 16u; i++) {
        if (VMCU_READ8(SIUL2->GPDI[port * 16u + i]) & 1u) v |= (Dio_PortLevelType)(1u << i);
    }
    return v;
}

void Dio_Hw_WritePortMasked(Dio_PortType port, Dio_PortLevelType level, Dio_PortLevelType mask)
{
    uint8 i;
    for (i = 0u; i < 16u; i++) {
        if (mask & (1u << i)) VMCU_WRITE8(SIUL2->GPDO[port * 16u + i], (level >> i) & 1u);
    }
}
```

`mcal/reference/Mcu.c`:

```c id=t5-mcal-reference-mcu-c create=mcal/reference/Mcu.c
/* Mcu.c - MCU driver, generic part (reference). Registers are touched only in <flavour>/Mcu_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"

static const Mcu_ConfigType             *s_cfg;
static const Mcu_ClockSettingConfigType *s_clock;   /* setting passed to Mcu_InitClock */

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(MCU_MODULE_ID, MCU_INSTANCE_ID, sid, err);
}

void Mcu_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
    s_clock = NULL_PTR;
}

void Mcu_Init(const Mcu_ConfigType *ConfigPtr)
{
    if (ConfigPtr == NULL_PTR) { report(MCU_SID_INIT, MCU_E_PARAM_CONFIG); return; }
    s_cfg = ConfigPtr;
    s_clock = NULL_PTR;
}

Std_ReturnType Mcu_InitClock(Mcu_ClockType ClockSetting)
{
    if (s_cfg == NULL_PTR) { report(MCU_SID_INIT_CLOCK, MCU_E_UNINIT); return E_NOT_OK; }
    if (ClockSetting >= s_cfg->ClockSettingCount) { report(MCU_SID_INIT_CLOCK, MCU_E_PARAM_CLOCK); return E_NOT_OK; }
    s_clock = &s_cfg->ClockSettings[ClockSetting];
    Mcu_Hw_StartPll(s_clock);
    return E_OK;
}

Mcu_PllStatusType Mcu_GetPllStatus(void)
{
    if (s_cfg == NULL_PTR) { report(MCU_SID_GET_PLL_STATUS, MCU_E_UNINIT); return MCU_PLL_STATUS_UNDEFINED; }
    return Mcu_Hw_PllLocked() ? MCU_PLL_LOCKED : MCU_PLL_UNLOCKED;
}

Std_ReturnType Mcu_DistributePllClock(void)
{
    if (s_cfg == NULL_PTR) { report(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_UNINIT); return E_NOT_OK; }
    if (s_clock == NULL_PTR || !Mcu_Hw_PllLocked()) {
        report(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_PLL_NOT_LOCKED);
        return E_NOT_OK;
    }
    Mcu_Hw_SwitchToPll(s_clock);
    return E_OK;
}
```

`mcal/reference/aurix/Mcu_Hw.c`:

```c id=t5-mcal-reference-aurix-mcu-hw-c create=mcal/reference/aurix/Mcu_Hw.c
/* aurix/Mcu_Hw.c - MCU driver, AURIX part (reference): SCU SYSPLLCONx, SYSPLLSTAT, CCUCON0 */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs)
{
    VMCU_WRITE32(SCU->SYSPLLCON1, (uint32)cs->K2div << SCU_SYSPLLCON1_K2DIV_SHIFT);
    /* writing SYSPLLCON0 restarts the PLL: PLOCK goes to 0 and returns 50 us later */
    VMCU_WRITE32(SCU->SYSPLLCON0, ((uint32)cs->Ndiv << SCU_SYSPLLCON0_NDIV_SHIFT) |
                                  ((uint32)cs->Pdiv << SCU_SYSPLLCON0_PDIV_SHIFT) | SCU_SYSPLLCON0_PLLPWD);
}

boolean Mcu_Hw_PllLocked(void)
{
    return (VMCU_READ32(SCU->SYSPLLSTAT) & SCU_SYSPLLSTAT_PLOCK) != 0u ? TRUE : FALSE;
}

void Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs)
{
    /* one write selects PLL0 as fSOURCE and sets the STM divider */
    VMCU_WRITE32(SCU->CCUCON0, (1u << SCU_CCUCON0_CLKSEL_SHIFT) | ((uint32)cs->StmDiv << SCU_CCUCON0_STMDIV_SHIFT));
}
```

`mcal/reference/spc58/Mcu_Hw.c`:

```c id=t5-mcal-reference-spc58-mcu-hw-c create=mcal/reference/spc58/Mcu_Hw.c
/* spc58/Mcu_Hw.c - MCU driver, SPC58 part (reference): PLLDIG, MC_CGM divider, MC_ME mode change */
#include "Mcal_Hw.h"
#include "vmcu.h"

void Mcu_Hw_StartPll(const Mcu_ClockSettingConfigType *cs)
{
    VMCU_WRITE32(PLLDIG->PLL0DV, ((uint32)cs->Prediv << PLLDIG_PLL0DV_PREDIV_SHIFT) |
                                 ((uint32)cs->Mfd << PLLDIG_PLL0DV_MFD_SHIFT) |
                                 ((uint32)cs->Rfdphi << PLLDIG_PLL0DV_RFDPHI_SHIFT));
}

boolean Mcu_Hw_PllLocked(void)
{
    return (VMCU_READ32(PLLDIG->PLL0SR) & PLLDIG_PLL0SR_LOCK) != 0u ? TRUE : FALSE;
}

void Mcu_Hw_SwitchToPll(const Mcu_ClockSettingConfigType *cs)
{
    const uint32 drun = MC_ME_MODE_DRUN << MC_ME_MCTL_TARGET_MODE_SHIFT;
    VMCU_WRITE32(MC_CGM->SC_DC0, MC_CGM_DC_DE | ((uint32)(cs->PerDiv - 1u) << MC_CGM_DC_DIV_SHIFT));
    VMCU_WRITE32(MC_ME->DRUN_MC, MC_ME_SYSCLK_PLL_PHI);
    /* a mode change (DRUN -> DRUN) applies the new DRUN configuration: key, then inverted key */
    VMCU_WRITE32(MC_ME->MCTL, drun | MC_ME_MCTL_KEY);
    VMCU_WRITE32(MC_ME->MCTL, drun | MC_ME_MCTL_INVKEY);
    while ((VMCU_READ32(MC_ME->GS) & MC_ME_GS_S_MTRANS) != 0u) {
        /* the transition takes 10 us; every register read advances virtual time */
    }
}
```

`mcal/reference/Gpt.c`:

```c id=t5-mcal-reference-gpt-c create=mcal/reference/Gpt.c
/* Gpt.c - GPT driver, generic part (reference). Registers are touched only in <flavour>/Gpt_Hw.c. */
#include "Mcal_Hw.h"
#include "Det.h"
#include "vmcu.h"   /* lab: only for the dashboard's gpt event (Vmcu_Emitf, Vmcu_Now) */

#define GPT_LAB_MAX_CHANNELS 4u

typedef enum { CH_INITIALIZED, CH_RUNNING, CH_STOPPED, CH_EXPIRED } Gpt_ChStateType;

typedef struct {
    Gpt_ChStateType state;
    Gpt_ValueType   target;          /* value passed to Gpt_StartTimer */
    Gpt_ValueType   stoppedElapsed;  /* elapsed time captured by Gpt_StopTimer */
    boolean         notify;          /* notification enabled */
} Gpt_ChRuntimeType;

static const Gpt_ConfigType *s_cfg;
static Gpt_ChRuntimeType     s_ch[GPT_LAB_MAX_CHANNELS];

static void report(uint8 sid, uint8 err)
{
    (void)Det_ReportError(GPT_MODULE_ID, GPT_INSTANCE_ID, sid, err);
}

/* common checks: initialised and a valid channel */
static boolean check(uint8 sid, Gpt_ChannelType ch)
{
    if (s_cfg == NULL_PTR) { report(sid, GPT_E_UNINIT); return FALSE; }
    if (ch >= s_cfg->ChannelCount) { report(sid, GPT_E_PARAM_CHANNEL); return FALSE; }
    return TRUE;
}

void Gpt_Lab_Reset(void)
{
    s_cfg = NULL_PTR;
}

void Gpt_Init(const Gpt_ConfigType *ConfigPtr)
{
    uint8 i;
    if (s_cfg != NULL_PTR) { report(GPT_SID_INIT, GPT_E_ALREADY_INITIALIZED); return; }
    if (ConfigPtr == NULL_PTR || ConfigPtr->ChannelCount > GPT_LAB_MAX_CHANNELS) {
        report(GPT_SID_INIT, GPT_E_INIT_FAILED);
        return;
    }
    for (i = 0u; i < GPT_LAB_MAX_CHANNELS; i++) {
        s_ch[i].state = CH_INITIALIZED;
        s_ch[i].target = 0u;
        s_ch[i].stoppedElapsed = 0u;
        s_ch[i].notify = FALSE;
    }
    Gpt_Hw_Init(ConfigPtr);
    s_cfg = ConfigPtr;
}

void Gpt_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value)
{
    if (!check(GPT_SID_START_TIMER, Channel)) return;
    if (s_ch[Channel].state == CH_RUNNING) { report(GPT_SID_START_TIMER, GPT_E_BUSY); return; }
    if (Value == 0u || Value > s_cfg->Channels[Channel].TickValueMax) {
        report(GPT_SID_START_TIMER, GPT_E_PARAM_VALUE);
        return;
    }
    s_ch[Channel].target = Value;
    s_ch[Channel].state = CH_RUNNING;
    Gpt_Hw_Start(&s_cfg->Channels[Channel], Value);
}

void Gpt_StopTimer(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_STOP_TIMER, Channel)) return;
    if (s_ch[Channel].state != CH_RUNNING) return;   /* SWS_Gpt_00099: no error, no action */
    s_ch[Channel].stoppedElapsed = Gpt_Hw_Elapsed(&s_cfg->Channels[Channel]);
    Gpt_Hw_Stop(&s_cfg->Channels[Channel]);
    s_ch[Channel].state = CH_STOPPED;
}

Gpt_ValueType Gpt_GetTimeElapsed(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_GET_TIME_ELAPSED, Channel)) return 0u;
    switch (s_ch[Channel].state) {
    case CH_RUNNING: return Gpt_Hw_Elapsed(&s_cfg->Channels[Channel]);
    case CH_STOPPED: return s_ch[Channel].stoppedElapsed;
    case CH_EXPIRED: return s_ch[Channel].target;
    default:         return 0u;
    }
}

Gpt_ValueType Gpt_GetTimeRemaining(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_GET_TIME_REMAINING, Channel)) return 0u;
    switch (s_ch[Channel].state) {
    case CH_RUNNING: return s_ch[Channel].target - Gpt_Hw_Elapsed(&s_cfg->Channels[Channel]);
    case CH_STOPPED: return s_ch[Channel].target - s_ch[Channel].stoppedElapsed;
    default:         return 0u;
    }
}

void Gpt_EnableNotification(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_ENABLE_NOTIFICATION, Channel)) return;
    if (s_cfg->Channels[Channel].Notification == NULL_PTR) {
        report(GPT_SID_ENABLE_NOTIFICATION, GPT_E_PARAM_CHANNEL);
        return;
    }
    s_ch[Channel].notify = TRUE;
}

void Gpt_DisableNotification(Gpt_ChannelType Channel)
{
    if (!check(GPT_SID_DISABLE_NOTIFICATION, Channel)) return;
    if (s_cfg->Channels[Channel].Notification == NULL_PTR) {
        report(GPT_SID_DISABLE_NOTIFICATION, GPT_E_PARAM_CHANNEL);
        return;
    }
    s_ch[Channel].notify = FALSE;
}

/* called from the Hw part's interrupt service routines */
void Gpt_Lab_Isr(uint8 hwChannel)
{
    uint8 i;
    if (s_cfg == NULL_PTR) return;
    for (i = 0u; i < s_cfg->ChannelCount; i++) {
        const Gpt_ChannelConfigType *ch = &s_cfg->Channels[i];
        if (ch->HwChannel != hwChannel || s_ch[i].state != CH_RUNNING) continue;
        Gpt_Hw_Expired(ch, s_ch[i].target);
        if (ch->Mode == GPT_CH_MODE_ONESHOT) s_ch[i].state = CH_EXPIRED;
        if (s_ch[i].notify && ch->Notification != NULL_PTR) {
            Vmcu_Emitf("{\"type\":\"gpt\",\"t\":%llu,\"channel\":%u,\"kind\":\"notification\"}",
                       (unsigned long long)Vmcu_Now(), (unsigned)i);
            ch->Notification();
        }
    }
}
```

`mcal/reference/aurix/Gpt_Hw.c`:

```c id=t5-mcal-reference-aurix-gpt-hw-c create=mcal/reference/aurix/Gpt_Hw.c
/* aurix/Gpt_Hw.c - GPT driver, AURIX part (reference): STM compare registers.
 * Hardware channel h uses STM(h / 2), compare (h % 2). The STM counts up and never stops;
 * a channel is a compare value plus an interrupt enable. A compare matches once, so a
 * continuous channel moves CMPx forward by one period in its interrupt. */
#include "Mcal_Hw.h"
#include "vmcu.h"

static uint32 s_start[4];   /* TIM0 value at the start of the current period */

#define STM_OF(hw) (&Vmcu_AurixStm[(hw) / 2u])
#define CMP_OF(hw) ((hw) % 2u)

static void isr0(void) { Gpt_Lab_Isr(0u); }
static void isr1(void) { Gpt_Lab_Isr(1u); }
static void isr2(void) { Gpt_Lab_Isr(2u); }
static void isr3(void) { Gpt_Lab_Isr(3u); }
static const Vmcu_IsrType s_isr[4] = { isr0, isr1, isr2, isr3 };

void Gpt_Hw_Init(const Gpt_ConfigType *cfg)
{
    uint8 i;
    for (i = 0u; i < cfg->ChannelCount; i++) {
        uint8 hw = cfg->Channels[i].HwChannel;
        uint32 c = CMP_OF(hw);
        Vmcu_StmRegs *stm = STM_OF(hw);
        /* compare all 32 bits of TIM0: MSIZEx = 31, MSTARTx = 0 */
        VMCU_MODIFY32(stm->CMCON, (STM_CMCON_FIELD_MASK << STM_CMCON_MSIZE_SHIFT(c)) | (STM_CMCON_FIELD_MASK << STM_CMCON_MSTART_SHIFT(c)),
                      31u << STM_CMCON_MSIZE_SHIFT(c));
        VMCU_MODIFY32(stm->ICR, STM_ICR_CMPEN(c), 0u);
        VMCU_WRITE32(SRC->STMSR[hw / 2u][c], SRC_SRE);
        Irq_Install((Irq_SourceType)(IRQ_STM0_SR0 + hw), s_isr[hw]);
    }
}

void Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    uint8 hw = ch->HwChannel;
    uint32 c = CMP_OF(hw);
    Vmcu_StmRegs *stm = STM_OF(hw);
    s_start[hw] = VMCU_READ32(stm->TIM0);
    VMCU_WRITE32(stm->CMP[c], s_start[hw] + value);
    VMCU_WRITE32(stm->ISCR, STM_ISCR_CMPIRR(c));      /* drop a stale request flag */
    VMCU_MODIFY32(stm->ICR, 0u, STM_ICR_CMPEN(c));
}

void Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch)
{
    VMCU_MODIFY32(STM_OF(ch->HwChannel)->ICR, STM_ICR_CMPEN(CMP_OF(ch->HwChannel)), 0u);
}

Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch)
{
    return VMCU_READ32(STM_OF(ch->HwChannel)->TIM0) - s_start[ch->HwChannel];
}

void Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    uint8 hw = ch->HwChannel;
    uint32 c = CMP_OF(hw);
    Vmcu_StmRegs *stm = STM_OF(hw);
    VMCU_WRITE32(stm->ISCR, STM_ISCR_CMPIRR(c));
    if (ch->Mode == GPT_CH_MODE_CONTINUOUS) {
        s_start[hw] += value;                             /* the period started at the match, not now */
        VMCU_WRITE32(stm->CMP[c], s_start[hw] + value);
    } else {
        VMCU_MODIFY32(stm->ICR, STM_ICR_CMPEN(c), 0u);
    }
}
```

`mcal/reference/spc58/Gpt_Hw.c`:

```c id=t5-mcal-reference-spc58-gpt-hw-c create=mcal/reference/spc58/Gpt_Hw.c
/* spc58/Gpt_Hw.c - GPT driver, SPC58 part (reference): PIT channels.
 * Hardware channel h is PIT channel h. The PIT counts down from LDVAL and reloads by itself,
 * so a continuous channel needs nothing in its interrupt; a one-shot channel clears TEN. */
#include "Mcal_Hw.h"
#include "vmcu.h"

static void isr0(void) { Gpt_Lab_Isr(0u); }
static void isr1(void) { Gpt_Lab_Isr(1u); }
static void isr2(void) { Gpt_Lab_Isr(2u); }
static void isr3(void) { Gpt_Lab_Isr(3u); }
static const Vmcu_IsrType s_isr[4] = { isr0, isr1, isr2, isr3 };

void Gpt_Hw_Init(const Gpt_ConfigType *cfg)
{
    uint8 i;
    VMCU_WRITE32(PIT->MCR, 0u);   /* MDIS = 0: module clock on */
    for (i = 0u; i < cfg->ChannelCount; i++) {
        uint8 hw = cfg->Channels[i].HwChannel;
        VMCU_WRITE32(PIT->CH[hw].TCTRL, 0u);
        VMCU_WRITE32(INTC->PSR[hw], 1u);   /* priority > 0 enables the source */
        Irq_Install((Irq_SourceType)(IRQ_PIT_CH0 + hw), s_isr[hw]);
    }
}

void Gpt_Hw_Start(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    uint8 hw = ch->HwChannel;
    VMCU_WRITE32(PIT->CH[hw].LDVAL, value - 1u);   /* period = LDVAL + 1 ticks */
    VMCU_WRITE32(PIT->CH[hw].TFLG, PIT_TFLG_TIF);   /* drop a stale flag */
    VMCU_WRITE32(PIT->CH[hw].TCTRL, PIT_TCTRL_TEN | PIT_TCTRL_TIE);
}

void Gpt_Hw_Stop(const Gpt_ChannelConfigType *ch)
{
    VMCU_WRITE32(PIT->CH[ch->HwChannel].TCTRL, 0u);
}

Gpt_ValueType Gpt_Hw_Elapsed(const Gpt_ChannelConfigType *ch)
{
    uint8 hw = ch->HwChannel;
    return VMCU_READ32(PIT->CH[hw].LDVAL) - VMCU_READ32(PIT->CH[hw].CVAL);
}

void Gpt_Hw_Expired(const Gpt_ChannelConfigType *ch, Gpt_ValueType value)
{
    uint8 hw = ch->HwChannel;
    (void)value;
    VMCU_WRITE32(PIT->CH[hw].TFLG, PIT_TFLG_TIF);   /* write 1 to clear */
    if (ch->Mode == GPT_CH_MODE_ONESHOT) VMCU_WRITE32(PIT->CH[hw].TCTRL, 0u);
}
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t5-mcal-reference-port-c t5-mcal-reference-aurix-port-hw-c t5-mcal-reference-spc58-port-hw-c t5-mcal-reference-dio-c \
  t5-mcal-reference-aurix-dio-hw-c t5-mcal-reference-spc58-dio-hw-c t5-mcal-reference-mcu-c t5-mcal-reference-aurix-mcu-hw-c \
  t5-mcal-reference-spc58-mcu-hw-c t5-mcal-reference-gpt-c t5-mcal-reference-aurix-gpt-hw-c t5-mcal-reference-spc58-gpt-hw-c
```

- [ ] **Step 3: Run every test with the reference drivers, in both flavours**

```bash
python tools/build.py test --flavor aurix --ref
python tools/build.py test --flavor spc58 --ref
```

Expected (built with `-Werror`, so no warnings):

```text
Step 0 · Vmcu: 18/18 passed
Step 1 · Port: 12/12 passed
Step 2 · Dio: 9/9 passed
Step 3 · Mcu: 8/8 passed
Step 4 · Gpt: 15/15 passed
Step 5 · App: 5/5 passed
PASS  [1] Src   drivers_use_vmcu_macros_for_registers
PASS  [5] Src   app_has_no_chip_specific_symbols
Step 7 · Gen: 17/17 passed
RESULT (aurix, reference): 86/86 passed
```

SPC58: `Vmcu: 17/17` and `RESULT (spc58, reference): 85/85 passed`.

- [ ] **Step 4: Run the door-lock app from the command line**

```bash
python tools/build.py run --flavor aurix --ref
python tools/build.py run --flavor spc58 --ref
```

Expected for each: `ran 2000 ms of virtual time: 199 Gpt notifications, ... pin changes, 0 DET reports, 0 warnings`, then the dashboard hint.

- [ ] **Step 5: Commit**

```bash
rtk git add mcal/reference
rtk git commit -m "feat(mcal-lab): driver tham chieu Port/Dio/Mcu/Gpt cho AURIX va SPC58" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 6: Live dashboard

**Files:**
- Create: `tests/test_dashboard.mjs`, `tools/dashboard.mjs`, `tools/dashboard.html`

**Interfaces:**
- Consumes: `python tools/build.py app --flavor F [--ref]`; the program flags `--events --pace 1`; the event types `meta, clock, pin, reg, irq, gpt, det, warn, switch, time, end`; the stdin commands `switch, speed, pause, resume, quit` (all from Task 1's `vmcu.c` and Task 5's drivers).
- Produces: `node tools/dashboard.mjs [--flavor F] [--ref] [--port N|0] [--no-build]` serving `GET /` (the page), `GET /events` (SSE: a snapshot — meta, clock, latest reg per register, latest pin and switch states, `history` of the last 500 events — then live events; plus `exit` and `restart`), `POST /cmd` (204 for `switch|speed|pause|resume|quit|restart`, 400 otherwise). Prints `MCAL lab dashboard (...): http://127.0.0.1:<port>/`.

- [ ] **Step 1: Write the smoke test**

`tests/test_dashboard.mjs`:

```js id=t6-tests-test-dashboard-mjs create=tests/test_dashboard.mjs
#!/usr/bin/env node
// test_dashboard.mjs - smoke test of tools/dashboard.mjs with the reference drivers.
//   node tests/test_dashboard.mjs [--flavor aurix|spc58]
// Builds the app with --ref, starts the bridge on a free port, and checks the page, the event
// stream, a switch command, an unknown command and a restart.
import { spawn, spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = dirname(dirname(fileURLToPath(import.meta.url)));
const i = process.argv.indexOf('--flavor');
const flavor = i > 0 ? process.argv[i + 1] : 'aurix';
const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');
let failed = 0, passed = 0;
const check = (name, ok, detail = '') => {
  if (ok) { passed++; console.log(`PASS  dashboard ${name}`); } else { failed++; console.log(`FAIL  dashboard ${name} ${detail}`); }
};

const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', '--flavor', flavor, '--ref'], { cwd: ROOT, encoding: 'utf-8' });
if (b.status !== 0) { console.log(b.stdout, b.stderr); process.exit(1); }

const bridge = spawn(process.execPath, [join(ROOT, 'tools', 'dashboard.mjs'), '--flavor', flavor, '--port', '0', '--no-build'],
                     { cwd: ROOT, stdio: ['ignore', 'pipe', 'inherit'] });
const timer = setTimeout(() => { console.log('FAIL  dashboard timed out'); bridge.kill(); process.exit(1); }, 20000);

const url = await new Promise((resolve) => {
  let out = '';
  bridge.stdout.on('data', (d) => { out += d; const m = /http:\/\/127\.0\.0\.1:\d+\//.exec(out); if (m) resolve(m[0]); });
});
check('listens on 127.0.0.1', url.startsWith('http://127.0.0.1:'));

const page = await fetch(url);
check('serves the page', page.status === 200 && (await page.text()).includes('MCAL lab dashboard'));

// read the event stream until a predicate matches
const stream = (await fetch(url + 'events')).body.getReader();
const decoder = new TextDecoder();
let buf = '';
async function waitFor(pred) {
  for (;;) {
    let n;
    while ((n = buf.indexOf('\n\n')) >= 0) {
      const chunk = buf.slice(0, n); buf = buf.slice(n + 2);
      if (chunk.startsWith('data: ')) { const ev = JSON.parse(chunk.slice(6)); if (pred(ev)) return ev; }
    }
    const { value, done } = await stream.read();
    if (done) return null;
    buf += decoder.decode(value, { stream: true });
  }
}

const meta = await waitFor((e) => e.type === 'meta');
check('sends the register and pin metadata', meta && meta.flavor === flavor && meta.periphs.length > 0 && meta.pins.length > 0);
const gpt = await waitFor((e) => e.type === 'gpt');
check('relays Gpt notifications (paced at x1)', gpt && gpt.t >= 10e6);

const sw = meta.board.find((x) => x.kind === 'switch');
const r1 = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'switch', pin: sw.pin, closed: true }) });
const swEv = await waitFor((e) => e.type === 'switch');
check('switch command reaches the program', r1.status === 204 && swEv && swEv.pin === sw.pin && swEv.closed === true);

const r2 = await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'format-disk' }) });
check('unknown command is refused', r2.status === 400);

await fetch(url + 'cmd', { method: 'POST', body: JSON.stringify({ cmd: 'restart' }) });
const again = await waitFor((e) => e.type === 'restart');
const meta2 = again && await waitFor((e) => e.type === 'meta');
check('restart runs the program again', !!meta2);

clearTimeout(timer);
stream.cancel();
bridge.kill();
console.log(`RESULT dashboard (${flavor}): ${passed}/${passed + failed} passed`);
process.exit(failed ? 1 : 0);
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t6-tests-test-dashboard-mjs
```

- [ ] **Step 2: Run it to see it fail**

```bash
node tests/test_dashboard.mjs --flavor aurix
```

Expected: the bridge cannot start (`Cannot find module ... tools/dashboard.mjs`), and the test ends with `FAIL  dashboard timed out` after 20 s.

- [ ] **Step 3: Write the bridge and the page**

`tools/dashboard.mjs`:

```js id=t6-tools-dashboard-mjs create=tools/dashboard.mjs
#!/usr/bin/env node
// dashboard.mjs - local bridge between the virtual-MCU program and the browser dashboard.
//
//   node tools/dashboard.mjs [--flavor aurix|spc58] [--ref] [--port 8090] [--no-build]
//
// Builds build/<flavor>/app.exe (python tools/build.py app), runs it with --events --pace 1,
// serves tools/dashboard.html on 127.0.0.1 only, relays the program's JSON events to the page
// with Server-Sent Events (GET /events) and the page's commands to the program's stdin (POST /cmd).
// Node 22, no npm packages.
import http from 'node:http';
import { spawn, spawnSync } from 'node:child_process';
import { readFileSync, existsSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createInterface } from 'node:readline';

const ROOT = dirname(dirname(fileURLToPath(import.meta.url)));
const args = process.argv.slice(2);
const opt = (name, dflt) => { const i = args.indexOf(name); return i >= 0 && i + 1 < args.length ? args[i + 1] : dflt; };
const flavor = opt('--flavor', 'aurix');
const port = Number(opt('--port', '8090'));
const ref = args.includes('--ref');
const exe = join(ROOT, 'build', flavor, process.platform === 'win32' ? 'app.exe' : 'app');
const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');

if (!['aurix', 'spc58'].includes(flavor)) { console.error('--flavor must be aurix or spc58'); process.exit(2); }

if (!args.includes('--no-build')) {
  const b = spawnSync(python, [join(ROOT, 'tools', 'build.py'), 'app', '--flavor', flavor, ...(ref ? ['--ref'] : [])],
                      { cwd: ROOT, stdio: 'inherit' });
  if (b.status !== 0) { console.error('build failed'); process.exit(1); }
}
if (!existsSync(exe)) { console.error(`missing ${exe}: run without --no-build`); process.exit(1); }

// ---------------------------------------------------------------- program state kept for late-joining pages
const RECENT = 500;
let state;
function resetState() {
  state = { meta: null, clock: null, time: null, regs: new Map(), pins: new Map(), switches: new Map(), recent: [], ended: null };
}

function remember(ev) {
  switch (ev.type) {
    case 'meta': state.meta = ev; break;
    case 'clock': state.clock = ev; break;
    case 'time': state.time = ev; break;
    case 'pin': state.pins.set(ev.pin, ev); break;
    case 'switch': state.switches.set(ev.pin, ev); break;
    case 'end': case 'exit': state.ended = ev; break;
    default: break;
  }
  if (ev.type === 'reg') state.regs.set(`${ev.periph}.${ev.reg}`, ev);
  if (['reg', 'irq', 'gpt', 'det', 'warn', 'switch'].includes(ev.type)) {
    state.recent.push(ev);
    if (state.recent.length > RECENT) state.recent.shift();
  }
}

function snapshot() {
  const out = [];
  if (state.meta) out.push(state.meta);
  if (state.clock) out.push(state.clock);
  out.push(...state.regs.values(), ...state.pins.values(), ...state.switches.values());
  out.push({ type: 'history', events: state.recent });
  if (state.time) out.push(state.time);
  if (state.ended) out.push(state.ended);
  return out;
}

// ---------------------------------------------------------------- the program
const clients = new Set();
let child = null;

function broadcast(ev) {
  const data = `data: ${JSON.stringify(ev)}\n\n`;
  for (const res of clients) res.write(data);
}

function start() {
  resetState();
  child = spawn(exe, ['--events', '--pace', '1'], { cwd: ROOT, stdio: ['pipe', 'pipe', 'inherit'] });
  const me = child;
  createInterface({ input: child.stdout }).on('line', (line) => {
    let ev;
    try { ev = JSON.parse(line); } catch { ev = { type: 'warn', t: 0, text: `program output: ${line}` }; }
    remember(ev);
    broadcast(ev);
  });
  child.on('exit', (code) => {
    if (me !== child) return;   // an old program killed by restart
    const ev = { type: 'exit', code };
    remember(ev);
    broadcast(ev);
  });
}

function send(cmd) {
  if (child && child.exitCode === null && child.stdin.writable) child.stdin.write(JSON.stringify(cmd) + '\n');
}

function restart() {
  const old = child;
  child = null;
  if (old && old.exitCode === null) { old.stdin.end(); old.kill(); }
  broadcast({ type: 'restart' });
  start();
}

// ---------------------------------------------------------------- HTTP
const page = () => readFileSync(join(ROOT, 'tools', 'dashboard.html'));
const server = http.createServer((req, res) => {
  if (req.method === 'GET' && (req.url === '/' || req.url === '/index.html')) {
    res.writeHead(200, { 'content-type': 'text/html; charset=utf-8', 'cache-control': 'no-store' });
    res.end(page());
  } else if (req.method === 'GET' && req.url === '/events') {
    res.writeHead(200, { 'content-type': 'text/event-stream', 'cache-control': 'no-store', connection: 'keep-alive' });
    for (const ev of snapshot()) res.write(`data: ${JSON.stringify(ev)}\n\n`);
    clients.add(res);
    req.on('close', () => clients.delete(res));
  } else if (req.method === 'POST' && req.url === '/cmd') {
    let body = '';
    req.on('data', (c) => { body += c; if (body.length > 4096) req.destroy(); });
    req.on('end', () => {
      let cmd;
      try { cmd = JSON.parse(body); } catch { res.writeHead(400).end('bad json'); return; }
      if (cmd.cmd === 'restart') restart();
      else if (['switch', 'speed', 'pause', 'resume', 'quit'].includes(cmd.cmd)) send(cmd);
      else { res.writeHead(400).end('unknown command'); return; }
      res.writeHead(204).end();
    });
  } else {
    res.writeHead(404).end();
  }
});

start();
server.listen(port, '127.0.0.1', () => {
  console.log(`MCAL lab dashboard (${flavor}${ref ? ', reference drivers' : ''}): http://127.0.0.1:${server.address().port}/`);
});

function shutdown() {
  if (child && child.exitCode === null) child.kill();
  for (const res of clients) res.end();
  server.close();
  process.exit(0);
}
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
```

`tools/dashboard.html`:

```html id=t6-tools-dashboard-html create=tools/dashboard.html
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>MCAL lab dashboard</title>
<style>
  :root {
    --bg: #f6f7f9; --panel: #ffffff; --ink: #1d2330; --muted: #6b7385; --line: #dde1e8;
    --high: #e8a33d; --low: #3b4252; --float: #c9ced8; --accent: #2f6fd6; --led: #3ccf6e; --bad: #c8423b; --warn: #b7791f;
    font: 14px/1.4 system-ui, -apple-system, "Segoe UI", sans-serif;
  }
  * { box-sizing: border-box; }
  body { margin: 0; background: var(--bg); color: var(--ink); }
  header { display: flex; align-items: center; gap: 16px; padding: 10px 18px; background: var(--panel); border-bottom: 1px solid var(--line); position: sticky; top: 0; z-index: 2; }
  header h1 { font-size: 16px; margin: 0; font-weight: 600; }
  #flavor { color: var(--accent); }
  #time { font-variant-numeric: tabular-nums; font-family: ui-monospace, Consolas, monospace; min-width: 130px; }
  #status { color: var(--muted); }
  .spacer { flex: 1; }
  button, select { font: inherit; padding: 4px 10px; border: 1px solid var(--line); border-radius: 6px; background: var(--panel); color: var(--ink); cursor: pointer; }
  button:hover { border-color: var(--accent); }
  main { display: grid; grid-template-columns: minmax(520px, 1fr) minmax(460px, 1fr); gap: 14px; padding: 14px 18px; }
  section { background: var(--panel); border: 1px solid var(--line); border-radius: 10px; padding: 12px 14px; min-width: 0; }
  section h2 { font-size: 13px; text-transform: uppercase; letter-spacing: .04em; color: var(--muted); margin: 0 0 10px; font-weight: 600; }
  .col { display: flex; flex-direction: column; gap: 14px; min-width: 0; }
  /* board */
  #board { display: flex; flex-wrap: wrap; gap: 14px; }
  .item { display: flex; align-items: center; gap: 10px; padding: 8px 12px; border: 1px solid var(--line); border-radius: 8px; }
  .item small { color: var(--muted); display: block; }
  .lamp { width: 26px; height: 26px; border-radius: 50%; background: #d5d9e0; border: 2px solid #b7bdc8; }
  .lamp.on { background: var(--led); border-color: #22a553; box-shadow: 0 0 12px var(--led); }
  .switch { min-width: 92px; }
  .switch.closed { background: var(--accent); color: #fff; border-color: var(--accent); }
  /* clock */
  #clock { display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px; }
  .stat b { display: block; font-size: 18px; font-variant-numeric: tabular-nums; }
  .stat span { color: var(--muted); font-size: 12px; }
  .locked { color: #22a553; } .unlocked { color: var(--bad); }
  /* pins */
  #pins { display: grid; grid-template-columns: 44px repeat(16, 1fr); gap: 3px; font-size: 11px; }
  .plabel { color: var(--muted); align-self: center; font-family: ui-monospace, Consolas, monospace; }
  .pin { position: relative; height: 30px; border-radius: 4px; background: var(--float); color: #fff; display: flex; align-items: center; justify-content: center;
         font-family: ui-monospace, Consolas, monospace; border: 2px solid transparent; }
  .pin.h { background: var(--high); } .pin.l { background: var(--low); }
  .pin.f { background: repeating-linear-gradient(45deg, #d9dde4 0 4px, #c4cad4 4px 8px); color: var(--muted); }
  .pin.out { border-color: #11151d; }
  .pin.board { outline: 2px solid var(--accent); outline-offset: 1px; }
  .pin .m { position: absolute; top: 0; right: 2px; font-size: 9px; }
  .legend { display: flex; gap: 14px; color: var(--muted); font-size: 12px; margin-top: 8px; flex-wrap: wrap; }
  .legend i { display: inline-block; width: 12px; height: 12px; border-radius: 3px; vertical-align: -2px; margin-right: 4px; }
  /* registers */
  #regs { width: 100%; border-collapse: collapse; font-family: ui-monospace, Consolas, monospace; font-size: 12px; }
  #regs th { text-align: left; color: var(--muted); font-weight: 500; border-bottom: 1px solid var(--line); padding: 4px 6px; }
  #regs td { border-bottom: 1px solid #eef0f4; padding: 4px 6px; vertical-align: top; }
  #regs .f { color: var(--muted); } #regs .f b { color: var(--ink); font-weight: 600; }
  #regs .who { color: var(--accent); white-space: nowrap; }
  #regs tr.flash td { animation: flash 1.2s ease-out; }
  @keyframes flash { from { background: #fff1c9; } to { background: transparent; } }
  .regwrap { max-height: 420px; overflow: auto; }
  .note { color: var(--muted); font-size: 12px; margin: 8px 0 0; }
  /* log */
  .filters { display: flex; gap: 12px; margin-bottom: 8px; flex-wrap: wrap; font-size: 13px; }
  #log { height: 360px; overflow: auto; font-family: ui-monospace, Consolas, monospace; font-size: 12px; }
  #log div { padding: 2px 0; border-bottom: 1px solid #f0f2f5; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  #log .t { color: var(--muted); display: inline-block; width: 92px; text-align: right; margin-right: 8px; }
  .k { display: inline-block; width: 52px; font-weight: 600; }
  .k-det { color: var(--bad); } .k-warn { color: var(--warn); } .k-gpt { color: #22a553; } .k-irq { color: #7b52c7; } .k-reg { color: var(--accent); } .k-switch { color: #0f8a8a; }
  @media (max-width: 1100px) { main { grid-template-columns: 1fr; } }
</style>
</head>
<body>
<header>
  <h1>MCAL lab · <span id="flavor">…</span></h1>
  <span id="time">t = 0.000 ms</span>
  <span id="status">connecting…</span>
  <span class="spacer"></span>
  <button id="pause">Pause</button>
  <label>Speed <select id="speed"><option value="1">×1</option><option value="10">×10</option><option value="100">×100</option></select></label>
  <button id="restart">Restart</button>
</header>
<main>
  <div class="col">
    <section><h2>Board</h2><div id="board"></div></section>
    <section><h2>Clock</h2><div id="clock">
      <div class="stat"><b id="sys">–</b><span>system clock</span></div>
      <div class="stat"><b id="tim">–</b><span id="timlabel">timer clock</span></div>
      <div class="stat"><b id="pll">–</b><span>PLL</span></div>
    </div></section>
    <section><h2>Pins</h2><div id="pins"></div>
      <div class="legend"><span><i style="background:var(--high)"></i>high</span><span><i style="background:var(--low)"></i>low</span>
        <span><i style="background:var(--float)"></i>floating</span><span><i style="border:2px solid #11151d"></i>output</span>
        <span><i style="outline:2px solid var(--accent)"></i>wired on the board</span><span>A<em>n</em> = alternate function n</span></div>
    </section>
  </div>
  <div class="col">
    <section><h2>Registers</h2>
      <select id="periph"></select>
      <div class="regwrap"><table id="regs"><thead><tr><th>register</th><th>value</th><th>fields</th><th>last write</th></tr></thead><tbody></tbody></table></div>
      <p class="note">Values change on register writes. Read-only status (pad levels, counters) shows in the pin map and clock panel.</p>
    </section>
    <section><h2>Events</h2>
      <div class="filters" id="filters"></div>
      <div id="log"></div>
    </section>
  </div>
</main>
<script>
const $ = (id) => document.getElementById(id);
const KINDS = ['gpt', 'irq', 'det', 'warn', 'switch', 'reg'];
const shown = new Set(['gpt', 'det', 'warn', 'switch']);
let meta = null, regs = new Map(), pins = new Map(), switches = new Map(), paused = false, ended = false;

const ms = (t) => (t / 1e6).toFixed(3);
const mhz = (hz) => hz ? (hz / 1e6).toFixed(hz % 1e6 ? 3 : 0) + ' MHz' : 'off';
const hex = (v) => '0x' + (v >>> 0).toString(16).toUpperCase().padStart(8, '0');
const post = (cmd) => fetch('/cmd', { method: 'POST', body: JSON.stringify(cmd) });

function splitPin(name) {
  const m = /^(P\d\d)\.(\d+)$/.exec(name) || /^(P[A-H])(\d+)$/.exec(name);
  return m ? [m[1], Number(m[2])] : [name, 0];
}

// ---------------------------------------------------------------- meta: build the static layout
function onMeta(ev) {
  meta = ev;
  $('flavor').textContent = ev.flavor === 'aurix' ? 'AURIX TC3xx-style' : 'SPC58-style';
  $('timlabel').textContent = ev.flavor === 'aurix' ? 'fSTM (Gpt timer)' : 'fPER (PIT clock)';
  document.title = `MCAL lab · ${ev.flavor}`;
  for (const p of ev.periphs) for (const r of p.regs) if (!regs.has(`${p.name}.${r.name}`)) regs.set(`${p.name}.${r.name}`, { new: r.value });
  // pins grouped by port
  const ports = new Map();
  for (const name of ev.pins) { const [port, i] = splitPin(name); if (!ports.has(port)) ports.set(port, []); ports.get(port)[i] = name; }
  const grid = $('pins');
  grid.innerHTML = '';
  for (const [port, list] of ports) {
    const l = document.createElement('div'); l.className = 'plabel'; l.textContent = port; grid.append(l);
    for (let i = 0; i < 16; i++) {
      const c = document.createElement('div'); c.className = 'pin f'; c.id = 'pin-' + list[i]; c.textContent = i;
      grid.append(c);
    }
  }
  // board
  const board = $('board');
  board.innerHTML = '';
  for (const b of ev.board) {
    const d = document.createElement('div'); d.className = 'item';
    if (b.kind === 'led') {
      d.innerHTML = `<div class="lamp" id="led-${b.pin}"></div><div>${b.name}<small>${b.pin} · LED, lights when ${b.arg ? 'high' : 'low'}</small></div>`;
    } else {
      switches.set(b.pin, b.closed === 1);
      d.innerHTML = `<button class="switch" id="sw-${b.pin}"></button><div>${b.name}<small>${b.pin} · switch to ${b.arg ? 'VDD' : 'GND'}</small></div>`;
      d.querySelector('button').onclick = () => post({ cmd: 'switch', pin: b.pin, closed: !switches.get(b.pin) });
    }
    board.append(d);
    const cell = $('pin-' + b.pin);
    if (cell) { cell.classList.add('board'); cell.title = b.name; }
  }
  for (const [pin] of switches) drawSwitch(pin);
  // register picker
  const sel = $('periph');
  const prev = sel.value;
  sel.innerHTML = ev.periphs.map((p) => `<option>${p.name}</option>`).join('');
  if (ev.periphs.some((p) => p.name === prev)) sel.value = prev;
  drawRegs();
  for (const p of pins.values()) drawPin(p);
}

// ---------------------------------------------------------------- live updates
function drawPin(ev) {
  const c = $('pin-' + ev.pin);
  if (!c) return;
  c.classList.remove('h', 'l', 'f', 'out');
  c.classList.add(ev.level === 1 ? 'h' : ev.level === 0 ? 'l' : 'f');
  if (ev.dir === 'out') c.classList.add('out');
  const [, i] = splitPin(ev.pin);
  c.innerHTML = i + (ev.mode ? `<span class="m">A${ev.mode}</span>` : '');
  const name = meta && meta.board.find((b) => b.pin === ev.pin);
  c.title = `${ev.pin}${name ? ' (' + name.name + ')' : ''}: ${ev.dir}, ${ev.level < 0 ? 'floating' : ev.level ? 'high' : 'low'}${ev.mode ? ', alternate ' + ev.mode : ''}`;
  const lamp = $('led-' + ev.pin);
  if (lamp) lamp.classList.toggle('on', ev.led === 1);
}

function drawSwitch(pin) {
  const b = $('sw-' + pin);
  if (!b) return;
  const closed = switches.get(pin);
  b.classList.toggle('closed', closed);
  b.textContent = closed ? 'closed' : 'open';
}

function decode(value, fields) {
  return fields.map(([n, lsb, w]) => {
    const v = w >= 32 ? value >>> 0 : (value >>> lsb) & ((1 << w) - 1);
    return `${n}=<b>${w > 4 ? '0x' + v.toString(16).toUpperCase() : v}</b>`;
  }).join(' ');
}

function regRow(p, r) {
  const st = regs.get(`${p}.${r.name}`) || { new: r.value };
  return `<tr id="reg-${p}-${r.name}"><td>${r.name}</td><td>${hex(st.new)}</td><td class="f">${decode(st.new >>> 0, r.fields)}</td>` +
         `<td class="who">${st.func ? `${st.func}:${st.line}<br><span class="f">${ms(st.t)} ms</span>` : ''}</td></tr>`;
}

function drawRegs() {
  if (!meta) return;
  const p = meta.periphs.find((x) => x.name === $('periph').value) || meta.periphs[0];
  document.querySelector('#regs tbody').innerHTML = p.regs.map((r) => regRow(p.name, r)).join('');
}

function onReg(ev) {
  regs.set(`${ev.periph}.${ev.reg}`, ev);
  if (!meta || $('periph').value !== ev.periph) return;
  const row = $(`reg-${ev.periph}-${ev.reg}`);
  const r = meta.periphs.find((x) => x.name === ev.periph).regs.find((x) => x.name === ev.reg);
  if (!row || !r) return;
  row.outerHTML = regRow(ev.periph, r);
  const fresh = $(`reg-${ev.periph}-${ev.reg}`);
  fresh.classList.add('flash');
}

function describe(ev) {
  switch (ev.type) {
    case 'gpt': return `channel ${ev.channel} notification`;
    case 'irq': return `interrupt ${meta ? meta.irqs[ev.source] : ev.source}`;
    case 'det': return `${ev.module} instance ${ev.instance}: ${ev.api} → ${ev.error}`;
    case 'warn': return ev.text;
    case 'switch': return `${ev.pin} ${ev.closed ? 'closed' : 'opened'}`;
    case 'reg': return `${ev.periph}.${ev.reg} = ${hex(ev.new)} (was ${hex(ev.old)}) by ${ev.func}:${ev.line}`;
    default: return '';
  }
}

function log(ev) {
  if (!shown.has(ev.type)) return;
  const d = document.createElement('div');
  d.innerHTML = `<span class="t">${ms(ev.t)} ms</span><span class="k k-${ev.type}">${ev.type}</span>`;
  d.append(describe(ev));
  d.title = describe(ev);
  const box = $('log');
  box.prepend(d);
  while (box.childElementCount > 400) box.lastChild.remove();
}
const eventHistory = [];

function setTime(t) { $('time').textContent = `t = ${ms(t)} ms`; }
function setStatus() { $('status').textContent = ended ? 'program ended' : paused ? 'paused' : 'running'; $('pause').textContent = paused ? 'Resume' : 'Pause'; }

function handle(ev) {
  if (ev.t !== undefined && ev.type !== 'history') setTime(ev.t);
  switch (ev.type) {
    case 'meta': onMeta(ev); break;
    case 'clock':
      $('sys').textContent = mhz(ev.sysHz); $('tim').textContent = mhz(ev.timerHz);
      $('pll').textContent = ev.pllLocked ? 'locked' : 'unlocked'; $('pll').className = ev.pllLocked ? 'locked' : 'unlocked';
      break;
    case 'pin': pins.set(ev.pin, ev); drawPin(ev); break;
    case 'switch': switches.set(ev.pin, ev.closed); drawSwitch(ev.pin); eventHistory.push(ev); log(ev); break;
    case 'reg': onReg(ev); eventHistory.push(ev); log(ev); break;
    case 'gpt': case 'irq': case 'det': case 'warn': eventHistory.push(ev); log(ev); break;
    case 'history': for (const h of ev.events) { eventHistory.push(h); log(h); } break;
    case 'end': case 'exit': ended = true; setStatus(); break;
    case 'restart':
      meta = null; regs = new Map(); pins = new Map(); switches = new Map(); eventHistory.length = 0;
      $('log').innerHTML = ''; ended = false; paused = false; $('speed').value = '1'; setStatus();
      break;
    default: break;
  }
  if (eventHistory.length > 2000) eventHistory.splice(0, eventHistory.length - 2000);
}

// ---------------------------------------------------------------- controls
for (const k of KINDS) {
  const l = document.createElement('label');
  l.innerHTML = `<input type="checkbox" ${shown.has(k) ? 'checked' : ''}> <span class="k-${k}">${k}</span>`;
  l.querySelector('input').onchange = (e) => {
    if (e.target.checked) shown.add(k); else shown.delete(k);
    $('log').innerHTML = '';
    for (const h of eventHistory) log(h);
  };
  $('filters').append(l);
}
$('periph').onchange = drawRegs;
$('pause').onclick = () => { paused = !paused; post({ cmd: paused ? 'pause' : 'resume' }); setStatus(); };
$('speed').onchange = (e) => post({ cmd: 'speed', x: Number(e.target.value) });
$('restart').onclick = () => post({ cmd: 'restart' });

const es = new EventSource('/events');
es.onopen = () => setStatus();
es.onmessage = (m) => handle(JSON.parse(m.data));
es.onerror = () => { $('status').textContent = 'disconnected: is tools/dashboard.mjs still running?'; };
</script>
</body>
</html>
```

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t6-tools-dashboard-mjs t6-tools-dashboard-html
```

- [ ] **Step 4: Run the smoke test in both flavours and check the page script**

```bash
node tests/test_dashboard.mjs --flavor aurix
node tests/test_dashboard.mjs --flavor spc58
python -c "import re; s = open('tools/dashboard.html', encoding='utf-8').read(); open('build/page.js', 'w', encoding='utf-8').write(re.search(r'<script>(.*)</script>', s, re.S).group(1))"
node --check build/page.js && echo syntax-ok
```

Expected: 7 `PASS  dashboard ...` lines and `RESULT dashboard (aurix): 7/7 passed`, the same for spc58, then `syntax-ok`.

- [ ] **Step 5: Look at it in a browser**

```bash
node tools/dashboard.mjs --flavor aurix --ref
```

Open `http://127.0.0.1:8090/`. Check: the LockLed lamp is on; clicking DoorSwitch shows `closed`, and about 30 ms later the lamp goes off and then blinks every 500 ms; pin P00.5 is drawn as an output; picking `SCU` in Registers shows `SYSPLLCON0` with `NDIV=0x1D` and `Mcu_Hw_StartPll:<line>`; the Events list shows `gpt channel 0 notification` lines; Pause, ×10 and Restart work. Stop with Ctrl+C. Repeat once with `--flavor spc58` (pick `MC_ME`: `GS` shows `S_SYSCLK=2`).

- [ ] **Step 6: Commit**

```bash
rtk git add tools/dashboard.mjs tools/dashboard.html tests/test_dashboard.mjs
rtk git commit -m "feat(mcal-lab): dashboard truc tiep (chan, thanh ghi, xung nhip, su kien) qua SSE" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```

---

### Task 7: README, workspace link and final verification

**Files:**
- Create: `README.md`
- Modify: `D:/Embedded/AUTOSAR/README.md` (folder map)

**Interfaces:**
- Consumes: every command and file from Tasks 1–6 (the README documents them).
- Produces: the learner guide.

- [ ] **Step 1: Write the README**

`README.md`:

````markdown id=t7-readme-md create=README.md
# MCAL Lab: virtual MCU + Mcu, Port, Dio, Gpt

Write AUTOSAR Classic MCAL drivers in C against a **virtual microcontroller** that runs on your PC. It has two switchable flavours, **AURIX TC3xx-style** and **SPC58-style**, so you can see the main idea of the MCAL: the application and the MCAL API stay the same while the registers underneath change.

Tests guide you step by step. A complete reference implementation is in `mcal/reference/`. A browser dashboard shows pins, registers, interrupts and DET reports live.

Design: [docs/2026-12-06-mcal-lab-design.md](docs/2026-12-06-mcal-lab-design.md).

## What you need

- **clang** (any recent version; on Windows the Visual Studio Build Tools headers are used)
- **Python 3** (standard library only)
- **Node 22** (no npm packages), for the dashboard only

## Quick start

```
cd AUTOSAR/06_mcal_lab
python tools/build.py test --flavor aurix --ref        # the reference drivers: everything passes
python tools/build.py test --flavor aurix --step 1     # your drivers, tests of steps 0..1
node tools/dashboard.mjs --flavor aurix --ref          # the door-lock app live in the browser
```

Use `--flavor spc58` for the ST flavour. `--ref` links `mcal/reference` instead of your code in `mcal/src`.

Test output is one line per test plus a summary per step:

```
PASS  [1] Port  init_configures_every_pad
FAIL  [1] Port  set_mode_selects_the_alternate_function: pad(FLEX) == PAD_ALT: got 16 (0x10), expected 21 (0x15) (test_port.c:121)
Step 1 · Port: 11/12 passed
RESULT (aurix): 30/31 passed
```

## Files

```
06_mcal_lab/
├── vmcu/                 the virtual MCU
│   ├── vmcu.h, vmcu.c    time, register access hooks, interrupts, pins and board, event stream
│   ├── aurix/            regs.h (register sheet), aurix.c (behaviour), meta.c (dashboard names)
│   └── spc58/            regs.h, spc58.c, meta.c
├── det/                  Det_ReportError -> dashboard + test spy
├── mcal/
│   ├── include/          Std_Types.h, Mcu.h, Port.h, Dio.h, Gpt.h, Mcal_Hw.h (provided)
│   ├── src/              YOUR drivers: skeletons with TODO comments
│   └── reference/        complete drivers, for comparison
├── config/<flavour>/     Mcal.arxml + board.json for the door-lock app (yours to edit)
├── app/                  App.c, DoorLock.c, main.c: the same source for both chips
├── tests/                C test suites, test_gen.py, test_dashboard.mjs, fixture configs
└── tools/                build.py, gen_config.py, dashboard.mjs, dashboard.html
```

Each driver has two parts, joined by `mcal/include/Mcal_Hw.h`:

- **Generic part** (`mcal/src/Port.c`, ...): parameter checks, DET reports, state. It never touches a register.
- **Chip part** (`mcal/src/aurix/Port_Hw.c`, `mcal/src/spc58/Port_Hw.c`, ...): the register accesses.

Porting to the other chip (step 6) means rewriting only the chip parts.

**Register access rule.** Drivers read and write registers only with `VMCU_READ32`, `VMCU_WRITE32`, `VMCU_MODIFY32`, `VMCU_READ8` and `VMCU_WRITE8`. Each access runs the peripheral model, costs 10 ns of virtual time, and is logged with the function and line that made it. A source check fails if a driver touches a register field directly. Infineon's production MCAL writes registers through access macros in the same way.

## Exercise path

| Step | Work | Files | Tests |
|---|---|---|---|
| 0 | Read the register sheet of your flavour (`vmcu/<flavour>/regs.h`, summary below). Run `--ref` and the dashboard to see the goal | – | Vmcu |
| 1 | `Port_Init`, `Port_SetPinDirection`, `Port_SetPinMode`, `Port_RefreshPortDirection` | `Port.c`, `<flavour>/Port_Hw.c` | Port, source check |
| 2 | All Dio APIs. On AURIX, write through `OMR`, never read-modify-write `OUT` | `Dio.c`, `<flavour>/Dio_Hw.c` | Dio |
| 3 | Mcu: PLL set-up, lock status, switch to the PLL | `Mcu.c`, `<flavour>/Mcu_Hw.c` | Mcu |
| 4 | Gpt: start/stop, ISR, continuous vs one-shot, elapsed/remaining | `Gpt.c`, `<flavour>/Gpt_Hw.c` | Gpt |
| 5 | Run the door-lock app: `python tools/build.py run` and the dashboard. Watch the debounce and the blink | – | App, app source check |
| 6 | Port your drivers to the **other** flavour without changing `app/` or the generic parts | the other `<flavour>/*_Hw.c` | all, with the other `--flavor` |
| 7 | Move the LED to another pin in `config/<flavour>/Mcal.arxml` and `board.json` only. Then break the configuration on purpose and read the generator's errors | `config/` | Gen |

Background notes for each step: [MCAL in the BSW layers](../01_classic_platform/02_bsw_layers.md#4-mcal--the-hardware-floor). The SWS chapters are named at the top of each skeleton file.

`--step N` runs the tests of steps 0..N. Without it, every step runs. Every test resets the virtual MCU and the drivers first, so one failing test does not affect the next.

## Register sheet: AURIX TC3xx-style

Lab pin ID = port × 16 + pin (P00.5 = 5, P20.8 = 328). Ports P00, P02, P10, P11, P13, P14, P15, P20, P21, P22, P23, P33, each with 16 pins.

| Register | Meaning |
|---|---|
| `Pn_OUT` | output latch, bit i = pin i |
| `Pn_OMR` | write bit i to set pin i, bit i+16 to clear it, both to toggle; reads 0 |
| `Pn_IOCR0/4/8/12` | 5-bit `PCx` per pin in bits [7:3], [15:11], [23:19], [31:27] |
| `PCx` codes | 0x00 input, 0x01 input pull-down, 0x02 input pull-up, 0x10+n output (ALTn, 0 = GPIO), +0x08 open-drain |
| `Pn_IN` | pad levels, read-only |
| `STMx_TIM0` | 32-bit up-counter at fSTM = fSOURCE / `CCUCON0.STMDIV` |
| `STMx_CMP0/1`, `CMCON` | compare values; `MSIZEx` must be 31 and `MSTARTx` 0 |
| `STMx_ICR`, `ISCR` | `CMPxEN` (bit 0 / 4), `CMPxIR` flag (bit 1 / 5); `ISCR` clears/sets the flags |
| `SRC_STMxSRy.SRE` | bit 10: the interrupt reaches the CPU |
| `SCU_SYSPLLCON0/1` | `NDIV`, `PDIV`, `PLLPWD` / `K2DIV`; fPLL = 20 MHz × (NDIV+1) / ((PDIV+1) × (K2DIV+1)); VCO 400–800 MHz |
| `SCU_SYSPLLSTAT.PLOCK` | 1 about 50 µs after a valid `SYSPLLCON0` write |
| `SCU_CCUCON0` | `CLKSEL` 0 = back-up 100 MHz, 1 = PLL; `STMDIV` 1..15 |

A compare matches once: a continuous Gpt channel must move `CMPx` forward by one period in its ISR.

## Register sheet: SPC58-style

Lab pin ID = MSCR index = port × 16 + pin (PA0 = 0, PB1 = 17). Ports PA..PH.

| Register | Meaning |
|---|---|
| `SIUL2_MSCR[n]` | `OBE` 25 output buffer, `ODE` 24 open-drain, `IBE` 19 input buffer, `PUS` 17 pull-up (else down), `PUE` 16 pull enable, `SSS` 3:0 source (0 = GPIO) |
| `SIUL2_GPDO[n]` | output level, one byte per pin |
| `SIUL2_GPDI[n]` | pad level, one byte per pin; reads 0 unless `IBE` = 1 |
| `PIT_MCR.MDIS` | 1 after reset: the PIT is off |
| `PIT_LDVALx`, `CVALx` | period = LDVAL + 1 ticks of fPER; CVAL counts down and reloads by itself |
| `PIT_TCTRLx`, `TFLGx` | `TEN` start, `TIE` interrupt; `TIF` flag, write 1 to clear |
| `INTC_PSR[x]` | priority; 0 = the interrupt never reaches the CPU |
| `PLLDIG_PLL0DV` | `PREDIV`, `MFD`, `RFDPHI`; fPHI = 40 MHz × MFD / (PREDIV × RFDPHI); VCO 600–1200 MHz |
| `PLLDIG_PLL0SR.LOCK` | 1 about 50 µs after a valid `PLL0DV` write |
| `MC_CGM_SC_DC0` | `DE`, `DIV`: fPER = fSYS / (DIV + 1) |
| `MC_ME_DRUN_MC.SYSCLK` | 0 = IRC 16 MHz, 2 = PLL_PHI; applied by a mode change |
| `MC_ME_MCTL` | mode change: target DRUN with key 0x5AF0, then with key 0xA50F |
| `MC_ME_GS` | `S_MTRANS` is 1 for 10 µs during the change; `S_SYSCLK` is the clock in use |

## Configuration

`tools/gen_config.py` reads EcuC values from `config/<flavour>/Mcal.arxml` and writes `build/<flavour>/gen/app/*.c|h`. Tests use the fixture in `tests/config/<flavour>/` instead, so editing your configuration never breaks a test.

| Module | Containers and parameters |
|---|---|
| Mcu | `McuModuleConfiguration/McuClockSettingConfig`: `McuClockSettingId`, lab `McuTargetFrequency` (Hz), lab `McuTimerClockDivider` |
| Port | `PortConfigSet/PortContainer/PortPin`: `PortPinId` (lab pin ID), `PortPinDirection`, `PortPinDirectionChangeable`, `PortPinInitialMode`, `PortPinMode` (repeatable), `PortPinModeChangeable`, `PortPinLevelValue`, lab `PortPinPull` (NONE, UP, DOWN), lab `PortPinOutputType` (PUSH_PULL, OPEN_DRAIN) |
| Dio | `DioConfig/DioPort`: `DioPortId`, then `DioChannel` (`DioChannelId` = pin inside the port) and `DioChannelGroup` (`DioPortMask`, `DioPortOffset`) |
| Gpt | `GptChannelConfigSet/GptChannelConfiguration`: `GptChannelId`, `GptChannelMode`, `GptChannelTickFrequency`, `GptChannelTickValueMax`, `GptNotification`, lab `GptHwChannel` (STM0_CMP0..STM1_CMP1 or PIT_CH0..PIT_CH3) |

Lab parameters use definition paths under `/Lab/EcucDefs/...`; standard ones use `/AUTOSAR/EcucDefs/...`. Modes are `PORT_PIN_MODE_DIO` and `PORT_PIN_MODE_ALT1`..`ALT15`. Lab pin capabilities: AURIX P00 and P33 pins have ALT1–ALT3, other ports ALT1–ALT7; SPC58 PA–PD have ALT1–ALT4, PE–PH ALT1–ALT2.

The generator computes the PLL dividers from the target frequency and encodes each pin's pad register value (`PCx` or `MSCR`). It stops with `ERROR <ARXML path>: <message>` for: duplicate pin, Dio or Gpt IDs; a pin that does not exist; an initial mode that is not in the mode list; an alternate mode the pin does not have; an output without a level; a Dio channel without a Port pin; a channel-group mask that is not one run of bits starting at the offset; a Gpt tick frequency different from the timer clock; a Gpt maximum above 32 bits; a Gpt mode other than CONTINUOUS or ONESHOT; an unknown Gpt hardware channel; a PLL frequency that cannot be reached within 0.5 %; and an empty notification name.

`board.json` is the lab wiring (not AUTOSAR): LEDs (`pin`, `activeHigh`) and switches (`pin`, `pullsTo` GND or VDD, `closed` at start). An open switch on a pin without a pull leaves it **floating**: reads are random and the dashboard warns.

## Dashboard

`node tools/dashboard.mjs --flavor aurix [--ref] [--port 8090]` builds the app, runs it in real time and serves the page at `http://127.0.0.1:8090/` (local only).

- **Board**: the LEDs light up; click a switch to close or open it.
- **Pins**: every pin's level (high, low, floating), direction and alternate function.
- **Registers**: pick a peripheral to see each register with decoded fields and the `function:line` of the last write.
- **Clock**: system clock, timer clock, PLL lock.
- **Events**: Gpt notifications, interrupts, DET reports, warnings, switch changes and register writes, with filters.
- **Controls**: pause, speed ×1/×10/×100, restart.

## Commands

| Command | What it does |
|---|---|
| `python tools/build.py test --flavor F [--ref] [--step N]` | generate the fixture config, build and run the C tests, the source checks and (step 7) `tests/test_gen.py` |
| `python tools/build.py run --flavor F [--ref] [--ms N]` | build the app and run N virtual ms (default 2000) without pacing; prints a summary |
| `python tools/build.py app --flavor F [--ref]` | build `build/F/app.exe` only |
| `python tools/build.py gen --flavor F` | run the generator only (both configurations) |
| `node tools/dashboard.mjs --flavor F [--ref]` | the live dashboard |
| `node tests/test_dashboard.mjs --flavor F` | smoke test of the dashboard bridge (builds with `--ref`) |
| `python tests/test_gen.py` | generator tests only |

The program itself, `build/F/app.exe`, takes `--events` (JSON event stream on stdout), `--pace x` (real-time factor) and `--max-ms n`.

## Simplifications

- Pins per port, pin capabilities, the bit positions marked *lab layout* in `regs.h`, and the clock formulas are simplified. Register names and the encodings above follow the manuals, and **the manual wins** wherever they differ. The SIUL2 `MSCR` bit positions were converted from the manual's PowerPC numbering; check them against the SPC58 reference manual before relying on them.
- No AURIX ENDINIT or safety-ENDINIT protection, no supervisor mode, no pad driver strength or hysteresis.
- Interrupts have no priorities and no nesting. They are dispatched only at register accesses and waits, so every run is deterministic.
- STM compares only against `TIM0`. PIT has no chaining and no freeze. On SPC58 the GPDO/GPDI registers are one byte per pin.
- No multicore, low-power modes, Gpt wake-up, `Gpt_SetMode`, `Mcu_SetMode`, RAM sections or reset reasons.
- Register addresses are not real.
- The floating-input warning is given only for pins wired to a board switch: reading a port register samples all 16 pins, and unused pins float on real chips too.

### Differences from the design document

- The program loop is `Vmcu_Start` / `Vmcu_Running` / `Vmcu_WaitForInterrupt` / `Vmcu_Finish` (in `app/main.c`) instead of `Vmcu_Run(mainLoop)`.
- Generated files go to `build/<flavour>/gen/app` and `build/<flavour>/gen/test`, not `config/gen`. The generator also writes `Dio_Lcfg.c` (the configured channel, port and group lists used for DET checks) and `Board_Cfg.c|h` from `board.json`.
- `GptHwChannel` is a lab parameter of `GptChannelConfiguration`. The Gpt tick frequency is checked against the timer clock of clock setting 0. `GptConf_TickFrequency_<Name>` is a lab symbol so the app can compute ticks for 10 ms on both chips.
- `Gpt_Init(NULL)` reports `GPT_E_INIT_FAILED` (0x0E) and `Port_Init(NULL)` reports `PORT_E_INIT_FAILED`.
- The event stream also has `meta` (register and pin names), `clock`, `switch` and `end` events.
- Each driver exposes `<Module>_Lab_Reset()` so the tests can start every case from an uninitialised driver.

## References (public)

- AUTOSAR Classic R4.4 SWS: Port Driver, DIO Driver, GPT Driver, MCU Driver, Default Error Tracer (autosar.org).
- Infineon AURIX TC3xx User Manual: Ports, STM and SCU/CCU chapters.
- ST SPC58 reference manual: SIUL2, PIT, PLLDIG, MC_ME and MC_CGM chapters.
````

```bash
python D:/Embedded/.superpowers/sdd/apply_block.py \
  D:/Embedded/AUTOSAR/06_mcal_lab/docs/2026-12-06-mcal-lab-plan.md D:/Embedded/AUTOSAR/06_mcal_lab \
  t7-readme-md
```

- [ ] **Step 2: Link the lab from the AUTOSAR workspace README**

In `D:/Embedded/AUTOSAR/README.md`, replace this line of the folder map:

```text
│   └── sample.arxml              tiny model to practice reading ARXML
```

with these two lines:

```text
│   └── sample.arxml              tiny model to practice reading ARXML
├── 06_mcal_lab/                  hands-on MCAL: write Mcu/Port/Dio/Gpt drivers for a virtual AURIX / SPC58 (see its README)
```

- [ ] **Step 3: Final verification from a clean build**

```bash
rm -rf build
python tools/build.py test --flavor aurix --ref
python tools/build.py test --flavor spc58 --ref
python tools/build.py test --flavor aurix
python tools/build.py test --flavor spc58
node tests/test_dashboard.mjs --flavor aurix
node tests/test_dashboard.mjs --flavor spc58
rtk git status
```

Expected: `RESULT (aurix, reference): 86/86 passed`, `RESULT (spc58, reference): 85/85 passed`, `RESULT (aurix): 40/86 passed`, `RESULT (spc58): 39/85 passed`, `RESULT dashboard (aurix): 7/7 passed`, `RESULT dashboard (spc58): 7/7 passed`; `git status` shows only `README.md` and `../README.md` as changes (`build/` is ignored).

- [ ] **Step 4: Commit**

```bash
rtk git add README.md ../README.md
rtk git commit -m "docs(mcal-lab): README huong dan bai tap, bang thanh ghi, lien ket tu AUTOSAR README" -m "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
```
