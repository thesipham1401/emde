/* vmcu.h - virtual microcontroller: flavour-independent API.
 * Drivers include this header and access registers only through the VMCU_* macros.
 * Build with -DVMCU_AURIX or -DVMCU_SPC58. */
#ifndef VMCU_H
#define VMCU_H

#include <stddef.h>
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

/* the CPU executes ns of code (integration lab, I1): unlike Vmcu_RunFor, which waits ns of wall time, the time spent in
 * interrupts and in preempting tasks does not count, so a preempted piece of code still takes its whole cost */
void     Vmcu_Compute(uint64_t ns);

/* ---------- interrupts (stand-in for the OS vector table) ---------- */
typedef void (*Vmcu_IsrType)(void);
void Irq_Install(Irq_SourceType src, Vmcu_IsrType isr);

/* Integration lab (I1), used by the OS (os/Os.c); a reset of the virtual MCU switches both off again.
 * Nesting off (default): one ISR at a time, a request waits until the running ISR returns.
 * Nesting on: a request is taken while its priority is above the running ISR's, so ISRs nest by priority.
 * The gate: enter(src, prio) runs before the installed handler and returns 1 to run it, 0 to drop the request; leave(src)
 * runs after the handler, once the CPU is back at the interrupted priority level (the OS switches tasks there). */
typedef int  (*Vmcu_IsrEnterType)(Irq_SourceType src, uint8_t prio);
typedef void (*Vmcu_IsrLeaveType)(Irq_SourceType src);
void    Vmcu_SetIrqNesting(int on);
void    Vmcu_SetIsrGate(Vmcu_IsrEnterType enter, Vmcu_IsrLeaveType leave);
int     Vmcu_IsrDepth(void);              /* ISRs running (nested ones counted), 0 at task or idle level */
uint8_t Vmcu_IrqSourcePriority(Irq_SourceType src);   /* the priority the source's request is dispatched with (AURIX: SRC SRPN) */
/* the CPU's interrupt mask (integration lab I2, the OS's interrupt locks and ISR resources): a request whose priority is below the
 * level waits pending (0: nothing masked, VMCU_IRQ_MASK_ALL: everything). Lowering it takes the waiting requests at once.
 * A fresh MCU has 0. */
#define VMCU_IRQ_MASK_ALL 256u
void     Vmcu_SetIrqMask(uint16_t level);
uint16_t Vmcu_IrqMask(void);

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

/* ---------- SPI bench: the chips on the SPI bus and how the board wires them (generated Bench_Cfg.c) ---------- */
#define VMCU_SPI_CS_LINES 16u        /* BACON.CS is 4 bits; the wire line is the SLSO number */
#define VMCU_PIN_NONE     0xFFFFu    /* an unused cs[] entry (a 0 initializer would be P00.0) */
#define VMCU_CS_NONE      0xFFu      /* a device that is not on the wire (Vmcu_ChipBoard.cs) */

typedef struct {
    uint16_t sclk, mosi, miso;           /* pin IDs of the SPI unit's signals on this board */
    uint16_t cs[VMCU_SPI_CS_LINES];      /* pin of each chip-select line; VMCU_PIN_NONE = line not wired */
    uint8_t  sclkAlt, mosiAlt;           /* alternate function that connects the pin to the SPI unit */
    uint8_t  csAlt[VMCU_SPI_CS_LINES];
    uint8_t  misoSelect;                 /* AURIX PISEL.MRIS value that selects the MISO pin */
    uint8_t  misoBoardPull;              /* VMCU_PULL_*: resistor on the board's MISO net */
    uint32_t clockHz;                    /* SPI module clock in Hz, fixed by the MCU variant (lab); 0 = the chip's own clock */
    uint8_t  fifoDepth;                  /* TX and RX FIFO entries */
    uint8_t  module;                     /* the SPI module on the wire: AURIX QSPIn (0..3) */
} Vmcu_SpiBenchMcu;

/* the chips beside the bench (real board, vmcu/board.c): nets between MCU pins and the L9966 side pins, and the
 * sensors on the L9966 IO pins; the chips sit on the SPI wire lines in cs[]. */
#define VMCU_NET_L9966_RST  0u   /* MCU pin -> RST of the chips in the mask; 10 kOhm pull-down on the board */
#define VMCU_NET_L9966_SYNC 1u   /* MCU pin -> SYNC of the chips in the mask; 10 kOhm pull-down on the board */
#define VMCU_NET_L9966_INT  2u   /* open-drain INT of the one chip in the mask -> MCU pin; 10 kOhm pull-up on the board */
#define VMCU_NET_TCAN_NINT  3u   /* open-drain nINT of the TCAN2451 -> MCU pin; 10 kOhm pull-up on the board; reads 1 with no TCAN */
#define VMCU_NET_TCAN_ESR0  4u   /* nRST of the TCAN2451 -> the ECU's ESR0: a falling nRST resets the ECU; no MCU pin (VMCU_PIN_NONE) */
typedef struct {
    uint16_t    pin;                     /* MCU pin ID */
    uint8_t     kind;                    /* VMCU_NET_* */
    uint8_t     chips;                   /* bit n: L9966 n */
    const char *name;                    /* e.g. "L9966_RST_AB" */
} Vmcu_BoardNet;

#define VMCU_SENSOR_SWITCH 0u   /* arg: 1 = closes to BAT, 0 = closes to GND; value: 1 = closed, 0 = open */
#define VMCU_SENSOR_NTC    1u   /* thermistor to GND: r25Ohm, betaK; value: deg C, -40..150 */
#define VMCU_SENSOR_POT    2u   /* potentiometer wiper: value: mV, 0..5000 */
typedef struct {
    const char *name;
    uint8_t     chip, io;                /* L9966 0..2, IO 1..15 */
    uint8_t     kind;                    /* VMCU_SENSOR_* */
    uint8_t     arg;
    int32_t     value;                   /* at reset */
    uint32_t    r25Ohm;                  /* NTC: resistance at 25 deg C; 0 for other kinds */
    uint16_t    betaK;                   /* NTC: B constant in K; 0 for other kinds */
} Vmcu_BoardSensor;

#define VMCU_L9966_MAX 3u
typedef struct {
    uint8_t                 l9966Count;
    uint8_t                 ctrlCfgHigh[VMCU_L9966_MAX];   /* CTRL_CFG strap of each L9966 (open reads high) */
    const Vmcu_BoardNet    *nets;
    uint8_t                 netCount;
    const Vmcu_BoardSensor *sensors;
    uint8_t                 sensorCount;
    uint8_t                 cs[3];                         /* wire line of the TCAN, the L9966 pair (0 and 1) and L9966 C; VMCU_CS_NONE = off the wire */
    uint8_t                 tcanWdJumper;                  /* lab aid, not a TCAN2451 feature: 1 = the board holds the TCAN watchdog off from power-up (a literal without this field: 0 = off) */
    uint8_t                 partner;                       /* 1 = a TJA1463 partner node is on the CAN bus and sends one wake-up pattern (0, or no field: none) */
    uint32_t                partnerWupMs;                  /* simulated time of that pattern in ms */
} Vmcu_ChipBoard;

int Board_SetSensor(const char *name, int32_t value);   /* changes a sensor at run time; 0 (no change) if there is no
                                                          such sensor or the value is outside its kind's range */
int Board_PartnerPattern(uint64_t dom1_ns, uint64_t rec_ns, uint64_t dom2_ns);   /* the partner node drives dominant, recessive, dominant from now (the dashboard's wup command); 1 sent, 0 if the board has no CAN bus, -1 if the bus has no room for the whole pattern (nothing sent) */
int Board_SensorRange(const char *name, int32_t *lo, int32_t *hi);   /* the values Board_SetSensor takes; 0 if no such sensor */

typedef struct {
    const char        *name;             /* variant set, e.g. "aurix-1" */
    Vmcu_SpiBenchMcu   mcu;
    const Vmcu_ChipBoard *chips;         /* NULL: no chips beside the bench */
} Vmcu_SpiBench;

void                 Vmcu_SetSpiBench(const Vmcu_SpiBench *bench);   /* call before Vmcu_Start/Vmcu_Reset; NULL = no SPI bus */
const Vmcu_SpiBench *Vmcu_GetSpiBench(void);

/* ---------- what the SPI wire measured (for the register snapshot, tools/snapshot) ---------- */
/* The last frame seen on one CS line, as the wire clocked it. A window is CS low: it opens at the first frame after CS
 * was high and ends at the frame that raises CS (cont = 0). All times are virtual ns.
 *   sclkHz      1e9 / (2 x half period); 0 if the SCLK pin is not in its SPI function (no edges)
 *   leadNs      CS fall to first edge of the last window opened
 *   trailNs     last edge to CS rise of the last window closed; valid only if trailValid
 *               (lead and trail are the times the unit applied to the frame (BACON), not timestamps taken on the wire)
 *   idleNs      CS high time between two windows on this line: the SHORTEST gap seen since reset, measured from the CS
 *               rise (end of the closing frame, or the moment another line took over) to the next CS fall;
 *               valid only if idleValid (at least two windows on the line)
 *   cpol, cpha  master format, SPI numbering (CPHA 0 = sample on the leading edge)
 *   bits        width of the last frame; windowBits: bits clocked in the last window so far
 * A line whose CS output never fell (not routed, not driven) has no frame: Vmcu_SpiLastFrame returns 0. */
typedef struct {
    uint32_t sclkHz, leadNs, trailNs, idleNs;
    uint32_t bits, windowBits, windows;
    uint8_t  cpol, cpha, lsbFirst, idleValid, trailValid;
    uint8_t  csInFunction;   /* the CS pin was in its SPI function: the unit drove CS. 0 = CS came from a GPIO (software CS),
                              * the window never closes and lead, trail and idle are NOT measured (trailValid and idleValid stay 0) */
} Vmcu_SpiFrameInfo;
int Vmcu_SpiLastFrame(uint8_t cs, Vmcu_SpiFrameInfo *out);   /* 1 and *out filled, or 0 if no frame was seen on cs */

/* The MCU's supply and reset. A reset or a power-off does not end the run: Vmcu_Running() turns 0 so the app's loop ends,
 * and Vmcu_Reboot() carries on (see there). While the MCU is off or held in reset its pads float, so the board's own pulls
 * decide the nets; the board, the SPI wire, the CAN bus and the chips keep running in simulated time. */
/* an external chip reset the ECU (SBC watchdog, nRST into ESR0): emits a "reset" event; a boot is pending */
void     Vmcu_ExternalReset(const char *source, const char *text);
uint32_t Vmcu_ResetCount(void);
/* an external chip switched the MCU supply off (SBC Sleep): emits a "power" event (state off) */
void     Vmcu_PowerOff(const char *source, const char *text);
uint32_t Vmcu_PowerOffCount(void);
/* the supply is back (VCC1 on): emits a "power" event (state on); a boot is pending. No effect while powered. */
void     Vmcu_PowerOn(const char *source, const char *text);
/* After the app's loop ended: if a reset or a power-on is pending, waits for the supply and for nRST to rise, resets the MCU
 * as at power-on (time, board, wire, bus and chips kept), counts the boot and emits a "boot" event; returns 1 (run the app
 * again) or 0 (the run is over: --max-ms, quit, or no event can ever happen again, e.g. the MCU is off and no wake is planned).
 *   do { App_Init(); while (Vmcu_Running()) Vmcu_WaitForInterrupt(); } while (Vmcu_Reboot());
 * The MCAL drivers' static data is the learner's code: app/main.c calls the drivers' *_Lab_Reset hooks before each App_Init. */
int      Vmcu_Reboot(void);
uint32_t Vmcu_BootCount(void);            /* 1 after Vmcu_Reset; +1 for each boot */
/* why this boot happened, with the bits of the AURIX SCU_RSTSTAT register */
#define VMCU_RSTSTAT_ESR0  0x00000001u     /* an external chip pulled the reset pin; the RAM kept its content */
#define VMCU_RSTSTAT_PORST 0x00010000u     /* power-on; the RAM content was lost */
uint32_t Vmcu_ResetStatus(void);
/* RAM that no start-up code clears: it keeps its content over a reset, and holds random values after a power-off and after
 * Vmcu_Reset / Vmcu_Start (det/DetLog). One block; NULL removes it. Its content does not depend on the other random values. */
void     Vmcu_NoInitRam(volatile void *start, size_t size);

/* ---------- lifecycle ---------- */
void Vmcu_Reset(void);                    /* everything: registers to reset values, time 0, counters, wire, bus and board; BootCount 1 */
void Vmcu_Start(int argc, char **argv);   /* --events  --pace <x>  --max-ms <n> */
int  Vmcu_Running(void);                  /* 0 when the run is over, the MCU is off or a reset is pending */
int  Vmcu_Finish(void);

/* ---------- clocks ---------- */
uint32_t Vmcu_SysClockHz(void);
uint32_t Vmcu_TimerClockHz(void);         /* fSTM (AURIX) or fPER (SPC58) */

/* ---------- diagnostics ---------- */
void        Vmcu_Warn(const char *fmt, ...);
uint32_t    Vmcu_WarnCount(void);
const char *Vmcu_LastWarn(void);
int         Vmcu_ApplyCommand(const char *line);   /* one command line of the dashboard bridge ({"cmd":...}), as read from stdin; 1 if the main loop should regain control */
int         Vmcu_EventsOn(void);                /* --events, or a test's event hook */
void        Vmcu_Emitf(const char *fmt, ...);   /* emits one JSON line when events are on */
void        Vmcu_SetEventHook(void (*hook)(const char *line));   /* tests: each emitted line goes to hook; NULL ends it */

/* ---------- bus load and ISR time, 10 ms windows of virtual time (vmcu/load.c) ---------- */
typedef struct {
    uint32_t windows;              /* complete 10 ms windows since Vmcu_LoadReset */
    uint32_t busPctMaxX100;        /* highest bus load of a window, in 1/100 % */
    uint32_t busPctAvgX100;
    uint32_t isrPctMaxX100;        /* all ISRs */
    uint32_t spiIsrPctMaxX100;     /* Spi and DMA ISRs only */
} Vmcu_LoadStats;
void Vmcu_LoadReset(void);                    /* windows restart at the current virtual time */
void Vmcu_LoadGet(Vmcu_LoadStats *out);
void Vmcu_LoadBusy(int cs, uint64_t startNs, uint64_t endNs);   /* spi_wire.c: one frame's CS-active interval */
/* core hooks (vmcu.c): time advanced to now (closes windows), an ISR is entered or returns */
void Vmcu_LoadAdvance(uint64_t now);
void Vmcu_LoadIsrEnter(int isSpi, uint64_t now);
void Vmcu_LoadIsrLeave(uint64_t now);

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
uint8_t  VmcuF_IrqPriority(Irq_SourceType src);   /* dispatch priority of a pending source: higher runs first, equal in source order
                                                     (AURIX: the source's SRC SRPN; SPC58: 0) */
int      VmcuF_IrqIsSpi(Irq_SourceType src);      /* 1 for the Spi and DMA interrupt sources (bus-load accounting; SPC58: 0) */
void     VmcuF_IrqTaken(Irq_SourceType src);      /* the CPU takes the source's request (AURIX: clears its SRC SRR; SPC58: nothing) */
void     VmcuF_EmitMeta(void);

/* core services for the flavour models */
void     Vmcu_RequestIrq(Irq_SourceType src);
void     Vmcu_ClearIrq(Irq_SourceType src);            /* drop a pending request of src (SRC CLRR) */
uint64_t Vmcu_TicksToNs(uint64_t ticks, uint32_t hz);  /* ceil(ticks * 1e9 / hz) */
uint64_t Vmcu_NsToTicks(uint64_t ns, uint32_t hz);     /* floor(ns * hz / 1e9) */
void     Vmcu_PinsChanged(void);                       /* re-evaluate pins, emit pin events */

#endif /* VMCU_H */
