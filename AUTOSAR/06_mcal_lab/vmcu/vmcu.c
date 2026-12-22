/* vmcu.c - virtual microcontroller core: time, register access, interrupts, pins, events */
#include "vmcu.h"
#include "spi_wire.h"
#include "board.h"
#include "can_bus.h"
#include "dev_tja1463.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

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
static int          s_inIsr;          /* ISRs running: 0 at task or idle level (nesting on: the depth) */
#define VMCU_ISR_NEST_MAX 16
static uint8_t      s_isrPrio[VMCU_ISR_NEST_MAX];   /* priority of each running ISR, innermost last */
static int          s_nesting;        /* Vmcu_SetIrqNesting */
static uint16_t     s_mask;           /* Vmcu_SetIrqMask: requests below this priority wait */
static Vmcu_IsrEnterType s_gateEnter;
static Vmcu_IsrLeaveType s_gateLeave;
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
static int          s_anchored;        /* paced mode: s_rbase/s_vbase hold a real/virtual time pair */
static uint64_t     s_rbase;           /* real ms at the anchor */
static uint64_t     s_vbase;           /* virtual ns at the anchor */
static uint64_t     s_lastFrame;       /* real ms of the last "time" event */
static uint64_t     s_maxNs;           /* 0 = no limit */
static const char  *s_lastFunc;        /* last register access: function and line */
static int          s_lastLine;
static int          s_stop;            /* the run is over: --max-ms, quit, or no event can ever happen again */
static int          s_powered = 1;     /* the MCU has its supply (VCC1) */
static int          s_reboot;          /* a reset or a power-on is pending: the app's loop ends, Vmcu_Reboot() starts the next boot */
static int          s_paused;
static const Vmcu_BoardItem *s_board;
static const Vmcu_SpiBench *s_bench;
static uint32_t     s_resetCount;
static uint32_t     s_resetStatus = VMCU_RSTSTAT_PORST;
static volatile unsigned char *s_noInit;       /* Vmcu_NoInitRam */
static size_t       s_noInitSize;
static uint32_t     s_noInitRng = 2463534242u; /* its own generator: the levels of floating pins (s_rng) stay the same with or without it */
static uint32_t     s_powerOffCount;
static uint32_t     s_bootCount;
static uint16_t     s_boardCount;
static RegLogEntry  s_log[REGLOG_SIZE];
static uint32_t     s_logCount;

/* ---------------------------------------------------------------- events */
static void (*s_hook)(const char *line);

int Vmcu_EventsOn(void) { return s_events || s_hook != NULL; }

void Vmcu_SetEventHook(void (*hook)(const char *line)) { s_hook = hook; }

void Vmcu_Emitf(const char *fmt, ...)
{
    va_list ap;
    if (s_hook != NULL) {
        static char line[1024];
        va_start(ap, fmt);
        vsnprintf(line, sizeof line, fmt, ap);
        va_end(ap);
        s_hook(line);
    }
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

/* a program that never ends (a wait loop on a register that never changes) is stopped when virtual time
 * runs past the --max-ms ceiling; the idle loop clamps to the ceiling itself, so only runaway code gets here */
static void stop_runaway(void)
{
    fflush(stdout);
    Vmcu_Warn("virtual time passed the --max-ms limit (%lu ms) while the program was still running; "
              "last register access: %s:%d - a wait loop that never ends?",
              (unsigned long)(s_maxNs / 1000000ull), s_lastFunc != NULL ? s_lastFunc : "(none)", s_lastLine);
    fprintf(stderr, "STOPPED: %s\n", s_lastWarn);
    Vmcu_Emitf("{\"type\":\"end\",\"t\":%llu,\"warnings\":%lu}", (unsigned long long)s_now, (unsigned long)s_warnCount);
    fflush(stderr);
    exit(3);
}

/* peripheral events (flavour models), chip events (SPI bench) and the chips beside it share one timeline */
/* scripted stimuli (--at <ms> <command>): a board or bench command applied when virtual time reaches it, the way the dashboard
 * applies one it reads (integration lab, I6: KL15 on and off, a partner wake-up, in a run that is not paced) */
#define MAX_STIMULI 32
static struct { uint64_t ns; char line[160]; int done; } s_stim[MAX_STIMULI];
static int s_stimCount;

static uint64_t next_stimulus(void)
{
    uint64_t t = UINT64_MAX;
    int i;
    for (i = 0; i < s_stimCount; i++) if (!s_stim[i].done && s_stim[i].ns < t) t = s_stim[i].ns;
    return t;
}

static uint64_t next_event(void)
{
    uint64_t a = VmcuF_NextEvent(), b = SpiWire_NextEvent(), c = Board_NextEvent(), d = CanBus_NextEvent(), e = next_stimulus();
    if (b < a) a = b;
    if (d < a) a = d;
    if (e < a) a = e;
    return c < a ? c : a;
}

int Vmcu_ApplyCommand(const char *line);   /* below, with the dashboard's commands */

static void apply_stimuli(uint64_t now)
{
    int i;
    for (i = 0; i < s_stimCount; i++) {
        if (s_stim[i].done || s_stim[i].ns > now) continue;
        s_stim[i].done = 1;
        Vmcu_Emitf("{\"type\":\"stimulus\",\"t\":%llu,\"cmd\":%s}", (unsigned long long)now, s_stim[i].line);
        (void)Vmcu_ApplyCommand(s_stim[i].line);
    }
}

static void advance_to(uint64_t t)
{
    uint64_t e;
    if (s_maxNs != 0u && t > s_maxNs + 1000000ull) stop_runaway();
    while ((e = next_event()) <= t) {
        if (e > s_now) s_now = e;
        apply_stimuli(s_now);
        VmcuF_ProcessEvent(s_now);
        CanBus_ProcessEvent(s_now);
        SpiWire_ProcessEvent(s_now);
        Board_ProcessEvent(s_now);
        Board_Emit();
        emit_clock();
    }
    if (t > s_now) s_now = t;
    Vmcu_LoadAdvance(s_now);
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

void Vmcu_ClearIrq(Irq_SourceType src)
{
    if ((int)src >= 0 && (int)src < IRQ_COUNT) s_pending[src] = 0u;
}

static int any_pending(void)
{
    int i;
    for (i = 0; i < IRQ_COUNT; i++) if (s_pending[i] && VmcuF_IrqPriority((Irq_SourceType)i) >= s_mask) return 1;
    return 0;
}

/* the pending source to run next: the highest priority, equal priorities in source order; -1 if none */
static int next_pending(uint8_t *prio)
{
    int i, best = -1;
    uint8_t bp = 0u;
    for (i = 0; i < IRQ_COUNT; i++) {
        uint8_t p;
        if (!s_pending[i]) continue;
        p = VmcuF_IrqPriority((Irq_SourceType)i);
        if (best < 0 || p > bp) { best = i; bp = p; }
    }
    *prio = bp;
    return best;
}

static void dispatch(void)
{
    int i, guard = 0;
    uint8_t prio;
    if (s_inIsr && !s_nesting) return;
    while (guard++ < 1000 && (i = next_pending(&prio)) >= 0) {
        int run = 1;
        if (s_inIsr > 0 && prio <= s_isrPrio[s_inIsr - 1]) return;   /* nesting on: only a higher priority interrupts an ISR */
        if (prio < s_mask) return;                                      /* masked (an interrupt lock): it waits */
        if (s_inIsr >= VMCU_ISR_NEST_MAX) return;
        s_pending[i] = 0u;
        VmcuF_IrqTaken((Irq_SourceType)i);
        Vmcu_Emitf("{\"type\":\"irq\",\"t\":%llu,\"source\":%d,\"prio\":%u}", (unsigned long long)s_now, i, (unsigned)prio);
        if (s_isr[i] == NULL) {
            Vmcu_Warn("interrupt %d requested but no ISR installed (Irq_Install)", i);
            continue;
        }
        s_isrPrio[s_inIsr] = prio;
        s_inIsr++;
        if (s_gateEnter != NULL) run = s_gateEnter((Irq_SourceType)i, prio);
        if (run) {
            Vmcu_LoadIsrEnter(VmcuF_IrqIsSpi((Irq_SourceType)i), s_now);
            s_isr[i]();
            Vmcu_LoadIsrLeave(s_now);
        }
        if (s_inIsr > 0) s_inIsr--;
        if (s_gateLeave != NULL) s_gateLeave((Irq_SourceType)i);
    }
}

void Vmcu_SetIrqNesting(int on) { s_nesting = on ? 1 : 0; }

void Vmcu_SetIsrGate(Vmcu_IsrEnterType enter, Vmcu_IsrLeaveType leave)
{
    s_gateEnter = enter;
    s_gateLeave = leave;
}

int Vmcu_IsrDepth(void) { return s_inIsr; }

void Vmcu_SetIrqMask(uint16_t level)
{
    uint16_t old = s_mask;
    s_mask = level;
    if (level < old && s_powered && !s_reboot) dispatch();   /* what waited behind the lock runs now */
}
uint16_t Vmcu_IrqMask(void) { return s_mask; }

uint8_t Vmcu_IrqSourcePriority(Irq_SourceType src) { return VmcuF_IrqPriority(src); }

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
static void before_access(const char *func, int line)
{
    s_lastFunc = func;
    s_lastLine = line;
    advance_to(s_now + VMCU_ACCESS_NS);
}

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
    before_access(func, line);
    check_known(reg, func, line);
    v = VmcuF_OnRead(reg, 4u);
    log_access(reg, 0u, v);
    dispatch();
    return v;
}

void Vmcu_Write32(volatile uint32_t *reg, uint32_t value, const char *func, int line)
{
    uint32_t oldv;
    before_access(func, line);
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
    before_access(func, line);
    check_known(reg, func, line);
    v = (uint8_t)VmcuF_OnRead(reg, 1u);
    log_access(reg, 0u, v);
    dispatch();
    return v;
}

void Vmcu_Write8(volatile uint8_t *reg, uint8_t value, const char *func, int line)
{
    uint8_t oldv;
    before_access(func, line);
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
    int down = !s_powered || s_reboot;   /* no supply or held in reset: the pads float, only the board's pulls act */
    if (pin >= VMCU_MAX_PIN || !VmcuF_PinInfo(pin, &c)) return 0;
    if (!down && c.isOutput && (!c.openDrain || c.outLevel == 0u)) {
        if (warn && board_switch_level(pin, &sw) && sw != (int)c.outLevel && !(s_floatWarned[pin] & 2u)) {
            char nm[16];
            VmcuF_PinName(pin, nm);
            s_floatWarned[pin] |= 2u;   /* bit 1: contention reported */
            Vmcu_Warn("contention on %s: output drives %d but a closed switch pulls to %d (output wins)", nm, c.outLevel, sw);
        }
        return c.outLevel;
    }
    if (board_switch_level(pin, &sw)) return sw;
    if (Board_PadLevel(pin, &sw)) return sw;   /* a chip net: the chip or the board's resistor sets it */
    if (down) return -1;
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
    if (!(s_floatWarned[pin] & 1u) && board_has_switch(pin) && s_powered && !s_reboot) {   /* an MCU without supply reads nothing */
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
    if (!VmcuF_PinInfo(pin, &c) || !c.isOutput || !s_powered || s_reboot) return 0;   /* off or in reset: no LED current */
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
    Board_PinsChanged();   /* the chips' input pins follow the MCU pins, events or not */
    Board_Emit();
    if (!Vmcu_EventsOn()) return;   /* the event hook sees pin events too (tests) */
    for (pin = 0u; pin < VMCU_MAX_PIN; pin++) {
        int st, dir;
        if (!VmcuF_PinInfo(pin, &c)) continue;
        st = pad_state(pin, 0);
        dir = c.isOutput && s_powered && !s_reboot ? 1 : 0;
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
/* the MCU alone, as at power-on: registers and the interrupt table. Time, the board, the SPI wire, the CAN bus and
 * the chips are not touched (they have their own supply). The MCAL drivers' static data is the learner's code:
 * app/main.c calls the drivers' *_Lab_Reset hooks before each App_Init. */
static void mcu_reset(void)
{
    s_inIsr = 0;
    s_nesting = 0;                                   /* a fresh MCU has no OS: one ISR at a time, no gate, no mask */
    s_mask = 0u;
    s_gateEnter = NULL;
    s_gateLeave = NULL;
    memset(s_pending, 0, sizeof s_pending);
    memset(s_isr, 0, sizeof s_isr);
    memset(s_floatWarned, 0, sizeof s_floatWarned);
    VmcuF_Reset();
}

/* the supply was gone: RAM that nobody clears holds random values */
static void lose_ram(void)
{
    size_t i;
    for (i = 0u; i < s_noInitSize; i++) {
        s_noInitRng ^= s_noInitRng << 13;
        s_noInitRng ^= s_noInitRng >> 17;
        s_noInitRng ^= s_noInitRng << 5;
        s_noInit[i] = (unsigned char)(s_noInitRng >> 24);
    }
}

void Vmcu_NoInitRam(volatile void *start, size_t size)
{
    s_noInit = start;
    s_noInitSize = (start != NULL) ? size : 0u;
}

uint32_t Vmcu_ResetStatus(void) { return s_resetStatus; }

/* everything: time 0, counters, the MCU, the wire, the bus and the board */
void Vmcu_Reset(void)
{
    uint16_t i;
    s_resetStatus = VMCU_RSTSTAT_PORST;
    lose_ram();
    s_now = 0u;
    memset(s_switchClosed, 0, sizeof s_switchClosed);
    memset(s_pinShown, -2, sizeof s_pinShown);
    memset(s_pinDirShown, -2, sizeof s_pinDirShown);
    s_rng = 12345u;
    s_warnCount = 0u;
    s_lastWarn[0] = '\0';
    s_logCount = 0u;
    s_shownSys = s_shownTimer = 0u;
    s_shownLock = -1;
    s_resetCount = 0u;
    s_powerOffCount = 0u;
    s_bootCount = 1u;                                /* the first boot */
    s_powered = 1;
    s_reboot = 0;
    s_stop = 0;
    mcu_reset();
    SpiBench_Reset();
    CanBus_Reset();                                  /* before Board_Reset: the board's chips listen on it */
    for (i = 0u; i < s_boardCount; i++) {
        if (s_board[i].kind == VMCU_BOARD_SWITCH && s_board[i].pin < VMCU_MAX_PIN)
            s_switchClosed[s_board[i].pin] = s_board[i].closedAtReset;
    }
    Board_Reset();                                   /* after the switches, so the chip inputs see their reset state */
    Vmcu_LoadReset();
}

void Vmcu_SetSpiBench(const Vmcu_SpiBench *bench) { s_bench = bench; }
const Vmcu_SpiBench *Vmcu_GetSpiBench(void) { return s_bench; }

/* ESR0 fell: the ECU is held in reset until nRST rises, then it boots again (Vmcu_Reboot) */
void Vmcu_ExternalReset(const char *source, const char *text)
{
    s_resetCount++;
    if (s_powered && !s_reboot) s_resetStatus = VMCU_RSTSTAT_ESR0;   /* a reset while the power-on boot still waits: still a power-on */
    s_reboot = 1;
    Vmcu_Warn("%s", text);
    Vmcu_Emitf("{\"type\":\"reset\",\"t\":%llu,\"source\":\"%s\",\"text\":\"%s\"}", (unsigned long long)s_now, source, text);
    Vmcu_PinsChanged();   /* the pads float while the ECU is in reset */
}

uint32_t Vmcu_ResetCount(void) { return s_resetCount; }

/* the MCU supply went off: no CPU time, the pads float; the app's loop ends and Vmcu_Reboot() waits for power */
void Vmcu_PowerOff(const char *source, const char *text)
{
    s_powerOffCount++;
    s_powered = 0;
    s_resetStatus = VMCU_RSTSTAT_PORST;
    lose_ram();
    Vmcu_Emitf("{\"type\":\"power\",\"t\":%llu,\"state\":\"off\",\"source\":\"%s\",\"text\":\"%s\"}",
               (unsigned long long)s_now, source, text);
    Vmcu_PinsChanged();
}

uint32_t Vmcu_PowerOffCount(void) { return s_powerOffCount; }

/* the MCU supply is back (VCC1 on): a boot is pending; it starts once nothing holds the ECU in reset (nRST high) */
void Vmcu_PowerOn(const char *source, const char *text)
{
    if (s_powered) return;
    s_powered = 1;
    s_reboot = 1;
    Vmcu_Emitf("{\"type\":\"power\",\"t\":%llu,\"state\":\"on\",\"source\":\"%s\",\"text\":\"%s\"}",
               (unsigned long long)s_now, source, text);
    Vmcu_PinsChanged();
}

uint32_t Vmcu_BootCount(void) { return s_bootCount; }

/* CPU time: only the time this code itself runs counts; interrupts (and tasks the OS runs from them) taken on the way do not */
void Vmcu_Compute(uint64_t ns)
{
    uint64_t left = ns;
    dispatch();
    while (left > 0u) {
        uint64_t next = next_event(), step = left;
        if (next <= s_now) {   /* an event due now: process it and take its interrupt before running on */
            advance_to(s_now);
            dispatch();
            continue;
        }
        if (next - s_now < step) step = next - s_now;
        advance_to(s_now + step);
        left -= step;
        dispatch();   /* may run ISRs and tasks: s_now moves on, left does not */
    }
}

void Vmcu_RunFor(uint64_t ns)
{
    uint64_t target = s_now + ns, next;
    dispatch();
    while ((next = next_event()) <= target) {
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

/* The phases of a "wup" test pattern: none of the three keys = the valid pattern (the caller's defaults stay), all three = a test pattern.
 * Each is an unsigned decimal integer in ns, 1..WUP_PHASE_MAX_NS, followed by nothing but , } or white space. strtoul alone takes a
 * leading '-' (wrapping it to a huge value), '+' and white space, so the first character must be a digit, and the end pointer and
 * errno are checked; atof would take 1.5, 1e3 and a negative. The 100 ms upper bound is far above every limit of the chips
 * (tWK_TIMEOUT 2 ms max, TCAN2451 6.8; tto(wake)bus 9 ms max, TJA1463 Table 9), so a test can still make a pattern that is too
 * long, but one command cannot hold the bus dominant for longer than a lab run is wide, and the phases cannot overflow when added.
 * Returns 1 with the phases, or 0 after a warning (then nothing is sent). */
#define WUP_PHASE_MAX_NS 100000000ul

/* 1 = key found and valid (*out set), 0 = key absent, -1 = present and bad */
static int wup_number(const char *line, const char *key, uint64_t *out)
{
    char pat[16], *end;
    const char *p;
    unsigned long v;
    snprintf(pat, sizeof pat, "\"%s\":", key);
    p = strstr(line, pat);
    if (p == NULL) return 0;
    p += strlen(pat);
    if (*p < '0' || *p > '9') return -1;
    errno = 0;
    v = strtoul(p, &end, 10);
    if (errno != 0 || (*end != ',' && *end != '}' && *end != ' ' && *end != '\t' && *end != '\0')) return -1;
    if (v < 1ul || v > WUP_PHASE_MAX_NS) return -1;
    *out = (uint64_t)v;
    return 1;
}

static int wup_phases(const char *line, uint64_t *d1, uint64_t *rc, uint64_t *d2)
{
    uint64_t v[3] = { *d1, *rc, *d2 };
    int r[3];
    r[0] = wup_number(line, "dom1", &v[0]);
    r[1] = wup_number(line, "rec", &v[1]);
    r[2] = wup_number(line, "dom2", &v[2]);
    if (r[0] == 0 && r[1] == 0 && r[2] == 0) return 1;      /* the valid pattern */
    if (r[0] != 1 || r[1] != 1 || r[2] != 1) {
        Vmcu_Warn("wup: dom1, rec and dom2 must all be given, each a whole number of ns from 1 to %lu; nothing sent", WUP_PHASE_MAX_NS);
        return 0;
    }
    *d1 = v[0]; *rc = v[1]; *d2 = v[2];
    return 1;
}

/* applies one command; returns 1 if the main loop should regain control */
int Vmcu_ApplyCommand(const char *line)
{
    char cmd[16], pin[16], name[32];
    if (json_str(line, "cmd", cmd, sizeof cmd) == NULL) return 0;
    if (strcmp(cmd, "sensor") == 0 && json_str(line, "name", name, sizeof name) != NULL) {
        const char *x = strstr(line, "\"value\":");
        int32_t v = x != NULL ? (int32_t)atol(x + 8) : 0, lo, hi;
        if (!Board_SensorRange(name, &lo, &hi)) Vmcu_Warn("sensor %s: the board has no such sensor", name);
        else if (x == NULL) Vmcu_Warn("sensor %s: the command has no value", name);
        else if (v < lo || v > hi) Vmcu_Warn("sensor %s: %ld is outside %ld..%ld", name, (long)v, (long)lo, (long)hi);
        else (void)Board_SetSensor(name, v);
        return 1;
    }
    if (strcmp(cmd, "switch") == 0 && json_str(line, "pin", pin, sizeof pin) != NULL) {
        int id = VmcuF_PinByName(pin);
        if (id >= 0) Vmcu_SetSwitch((uint16_t)id, strstr(line, "\"closed\":true") != NULL);
        return 1;
    }
    if (strcmp(cmd, "wup") == 0) {                   /* the partner ECU sends a wake-up pattern now: {"cmd":"wup"} is a valid one (TJA_WUP_*), */
        uint64_t d1 = TJA_WUP_DOM_NS, rc = TJA_WUP_REC_NS, d2 = TJA_WUP_DOM_NS;   /* {"cmd":"wup","dom1":N,"rec":N,"dom2":N} (ns) a test pattern */
        int sent;
        if (!wup_phases(line, &d1, &rc, &d2)) return 1;   /* refused with a warning */
        sent = Board_PartnerPattern(d1, rc, d2);
        if (sent == 0) Vmcu_Warn("wup: the board has no CAN bus");
        else if (sent < 0) Vmcu_Warn("wup: the CAN bus has no room for the whole pattern (%u planned edges are still waiting); nothing sent", CANBUS_MAX_PLANNED - CanBus_FreeSlots());
        else Vmcu_Emitf("{\"type\":\"partner\",\"t\":%llu,\"dom1\":%llu,\"rec\":%llu,\"dom2\":%llu}", (unsigned long long)s_now,
                        (unsigned long long)d1, (unsigned long long)rc, (unsigned long long)d2);
        return 1;
    }
    if (strcmp(cmd, "speed") == 0) {
        const char *x = strstr(line, "\"x\":");
        if (x != NULL) { double v = atof(x + 4); if (v > 0.0) s_pace = v; }
        return 0;
    }
    if (strcmp(cmd, "pause") == 0) { s_paused = 1; return 0; }
    if (strcmp(cmd, "resume") == 0) { s_paused = 0; return 0; }
    if (strcmp(cmd, "quit") == 0) { s_stop = 1; return 1; }
    return 0;
}

static void reanchor(void)
{
    s_rbase = real_ms();
    s_vbase = s_now;
    s_anchored = 1;
}

/* virtual time that corresponds to real time r at the current pace */
static uint64_t paced_now(uint64_t r)
{
    return s_vbase + (uint64_t)((double)(r - s_rbase) * 1e6 * s_pace);
}

/* waits in real time until virtual time reaches target (UINT64_MAX = wait for a command).
 * The real/virtual anchor lives across calls: the clock and Sleep() on Windows tick in about 15.6 ms
 * steps, and re-anchoring on every call would cost one step per wake-up (a 10 ms timer would then run
 * at 0.64x whatever the pace). With a lasting anchor the steps average out and higher paces catch up. */
static void paced_wait_until(uint64_t target)
{
    char line[512];
    if (!s_anchored) reanchor();
    while (!s_stop) {
        uint64_t r = real_ms(), v;
        while (read_command(line, sizeof line)) {
            double pace = s_pace;
            int paused = s_paused, regain;
            uint64_t vnow = s_paused ? s_now : paced_now(r);
            if (vnow > target) vnow = target;
            advance_to(vnow);
            regain = Vmcu_ApplyCommand(line);
            if (s_pace != pace || s_paused != paused) reanchor();   /* the new pace counts from now */
            if (regain) return;
        }
        if (s_paused) { sleep_ms(10u); reanchor(); continue; }
        v = paced_now(r);
        if (r - s_lastFrame >= 100u) {
            s_lastFrame = r;
            Vmcu_Emitf("{\"type\":\"time\",\"t\":%llu}", (unsigned long long)(v < target ? v : target));
        }
        if (v >= target) {
            advance_to(target);
            /* far behind real time (a slow host, a debugger stop): drop the backlog instead of racing through it */
            if (v - target > (uint64_t)(250e6 * s_pace)) reanchor();
            return;
        }
        sleep_ms(5u);
    }
}

void Vmcu_Start(int argc, char **argv)
{
    int i;
    s_events = 0;
    s_pace = 0.0;
    s_anchored = 0;
    s_lastFrame = 0u;
    s_maxNs = 0u;
    s_lastFunc = NULL;
    s_lastLine = 0;
    s_paused = 0;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--events") == 0) s_events = 1;
        else if (strcmp(argv[i], "--pace") == 0 && i + 1 < argc) s_pace = atof(argv[++i]);
        else if (strcmp(argv[i], "--max-ms") == 0 && i + 1 < argc) s_maxNs = (uint64_t)atof(argv[++i]) * 1000000ull;
        else if (strcmp(argv[i], "--at") == 0 && i + 2 < argc) {   /* --at <ms> '{"cmd":"switch","pin":"P00.8","closed":false}' */
            if (s_stimCount < MAX_STIMULI && strlen(argv[i + 2]) < sizeof s_stim[0].line) {
                s_stim[s_stimCount].ns = (uint64_t)(atof(argv[i + 1]) * 1e6);
                strcpy(s_stim[s_stimCount].line, argv[i + 2]);
                s_stim[s_stimCount].done = 0;
                s_stimCount++;
            } else {
                fprintf(stderr, "--at: at most %d commands of fewer than %u characters\n", MAX_STIMULI, (unsigned)sizeof s_stim[0].line);
            }
            i += 2;
        }
    }
    Vmcu_Reset();
    if (s_events) {
        VmcuF_EmitMeta();
        Board_EmitInfo();
        emit_clock();
        Vmcu_PinsChanged();
    }
}

/* the app's loop runs while the run goes on and the MCU is powered and not in reset */
int Vmcu_Running(void) { return !s_stop && s_powered && !s_reboot; }

/* one idle step: jumps to the next event (paced in dashboard mode); ends the run at --max-ms or when no event is left */
static void idle_step(void)
{
    uint64_t next = next_event();
    if (s_maxNs != 0u && next > s_maxNs) next = s_maxNs;
    if (s_pace > 0.0) {
        paced_wait_until(next);
    } else {
        if (next == UINT64_MAX) { s_stop = 1; return; }
        advance_to(next);
    }
    if (s_maxNs != 0u && s_now >= s_maxNs) s_stop = 1;
}

void Vmcu_WaitForInterrupt(void)
{
    if (any_pending()) { if (s_powered && !s_reboot) dispatch(); return; }
    idle_step();
    if (s_powered && !s_reboot) dispatch();          /* an MCU that just lost power or was reset runs no ISR */
}

/* The app's loop ended. If the MCU lost power or was reset, waits (the board, the wire, the bus and the chips keep
 * running in simulated time) until it has power and nRST is high, then boots it: registers as at power-on, time and
 * the board kept, boot counted; returns 1 and the app starts again. Returns 0 when the run is over (--max-ms, quit,
 * or nothing can ever wake the MCU). The boot is at nRST release, as on silicon: the reset input holds the MCU
 * until the SBC lets go of it (TCAN2451 Restart, 2 ms). */
int Vmcu_Reboot(void)
{
    if (s_stop || (s_powered && !s_reboot)) return 0;
    mcu_reset();                                     /* the registers are lost as soon as the app stopped */
    SpiWire_ReleaseAll(s_now);                       /* the chip selects float: no window stays open */
    while (!s_stop && (!s_powered || Board_ResetHeld())) idle_step();
    if (s_stop) return 0;
    mcu_reset();
    Vmcu_LoadReset();                                /* no load window spans a reset */
    s_reboot = 0;
    s_bootCount++;
    Vmcu_Emitf("{\"type\":\"boot\",\"t\":%llu,\"n\":%lu}", (unsigned long long)s_now, (unsigned long)s_bootCount);
    emit_clock();
    Vmcu_PinsChanged();
    return 1;
}

int Vmcu_Finish(void)
{
    Vmcu_LoadAdvance(s_now);                         /* the complete windows up to the end of the run */
    Vmcu_Emitf("{\"type\":\"end\",\"t\":%llu,\"warnings\":%lu}", (unsigned long long)s_now, (unsigned long)s_warnCount);
    return 0;
}
