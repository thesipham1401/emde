# M3a: SPI interrupt mode (AURIX)

Status: approved design (2026-12-11). First of four M3 slices (M3a interrupt mode, M3b DMA, M3c bus load and the
Comms app, M3d the dashboard SPI tab). Replaces `2026-12-08-spi-lab-design.md` §3.1 and the interrupt parts of §5.2,
§5.4 for the real board. SPC58 has no SPI (R3b-2): its interrupts keep source order and nothing else changes.

## 1. Goal

The learner drives the Spi asynchronously from interrupts instead of `Spi_MainFunction_Handling` polling, and learns
the three places an interrupt must be enabled (the peripheral, the service request node, the vector) and what
priority means when there is no nesting.

## 2. Interfaces (fixed: every task uses these names and values verbatim)

### 2.1 `vmcu/aurix/regs.h`

```c
/* ---------------- SRC: service request nodes (lab layout, see the MCU page "Interrupts") ---------------- */
typedef struct {
    volatile uint32_t STMSR[2][2];    /* [stm][compare]: SRC_STM0SR0, SRC_STM0SR1, SRC_STM1SR0, SRC_STM1SR1 */
    volatile uint32_t QSPISR[4][4];   /* [module][QSPI_SR_TX..QSPI_SR_ERR]: SRC_QSPInTX, RX, PT, ERR */
} Vmcu_SrcRegs;
#define SRC_SRPN_MASK   0xFFu         /* service request priority, 0..255; higher wins */
#define SRC_SRE         (1u << 10)    /* service request enable */
#define SRC_TOS_SHIFT   11u           /* type of service: 0 = CPU0 (lab: 1 is reserved for the DMA, M3b) */
#define SRC_TOS_MASK    0x3u
#define SRC_SRR         (1u << 24)    /* request pending (read-only; cleared when the CPU takes it or by CLRR) */
#define SRC_CLRR        (1u << 25)    /* write 1: clear SRR */
#define QSPI_SR_TX  0u                /* the TX FIFO became empty */
#define QSPI_SR_RX  1u                /* a frame's reply entered the RX FIFO */
#define QSPI_SR_PT  2u                /* a frame with BACON.LAST ended */
#define QSPI_SR_ERR 3u                /* an ERRORFLAGS bit was set */
```

`Vmcu_QspiRegs` gains, right after `GLOBALCON`:

```c
    volatile uint32_t GLOBALCON1;    /* lab layout: request enables */
```
```c
#define QSPI_GLOBALCON1_TXEN   (1u << 0)
#define QSPI_GLOBALCON1_RXEN   (1u << 1)
#define QSPI_GLOBALCON1_PT1EN  (1u << 2)
#define QSPI_GLOBALCON1_ERREN  (1u << 3)
```

`Irq_SourceType` keeps `IRQ_STM0_SR0..IRQ_STM1_SR1` (0..3) and adds, in this order, before `IRQ_COUNT`:
`IRQ_QSPI0_TX, IRQ_QSPI0_RX, IRQ_QSPI0_PT, IRQ_QSPI0_ERR, IRQ_QSPI1_TX, …, IRQ_QSPI3_ERR`, so
`IRQ_QSPI0_TX + 4 * module + QSPI_SR_x` names a source.

### 2.2 `mcal/include/Spi.h`

`Spi_ConfigType` gains a last field:

```c
    uint8                               IrqPriority;  /* lab SpiLabIrqPriority: SRPN of the unit's RX request (1..255) */
```

### 2.3 `mcal/include/Mcal_Hw.h` (inside `#ifdef VMCU_AURIX`, Spi part)

```c
void    Spi_Hw_SetInterruptMode(boolean on);   /* on: RX request enabled at the configured priority to CPU0 and the
                                                  ISR installed; off: the RX request disabled */
void    Spi_Lab_FrameIrq(void);                /* generic part, called by Spi_Hw's RX ISR when a frame's reply is in */
```

### 2.4 ARXML

`SpiDriver/SpiLabIrqPriority` (integer 1..255) in `config/aurix/Mcal.arxml`, the test fixture ARXMLs and every
generated reference configuration (`tools/refcfg.py`); value 10 in the shipped reference.

## 3. vmcu (task A)

- **Dispatch** (`vmcu/vmcu.c`): among the pending sources, the one with the highest priority runs first; equal
  priorities run in source order. Priority comes from a flavour hook `uint8_t VmcuF_IrqPriority(Irq_SourceType src)`:
  AURIX returns the source's SRC `SRPN`; SPC58 returns 0. Taking an interrupt clears its SRC `SRR` (AURIX). Still no
  nesting: a request raised during an ISR waits until it returns. The `irq` event gains `"prio"`.
- **SRC behaviour:** raising a request sets `SRR`. A request takes part in dispatch while `SRR` = 1, `SRE` = 1 and
  `TOS` = 0: a request raised while `SRE` = 0 stays in `SRR` and reaches the CPU as soon as `SRE` is set (as on
  silicon), so a driver that does not want an old request clears it with `CLRR` before setting `SRE`. `TOS` = 1..3: the request goes nowhere in M3a (one warning per source, "TOS
  selects no CPU0"). `CLRR` written 1 clears `SRR` and a pending request of that source. The existing STM SRC users
  write `SRE` only, so `SRPN` = 0, `TOS` = 0: unchanged behaviour.
- **QSPI requests** (`vmcu/aurix/qspi.c`): on the board's module, TX when the TX FIFO becomes empty, RX when a reply
  enters the RX FIFO, PT when a `BACON.LAST` frame ends, ERR when an ERRORFLAGS bit becomes set; each only if its
  `GLOBALCON1` enable is set. Raised at the frame's end, as the STATUS flags are.
- **meta.c**: the SRC QSPI nodes (SRPN, SRE, TOS, SRR fields) and GLOBALCON1, so the dashboard and the snapshot
  show them; the STM SRC entries gain SRPN, TOS, SRR.
- **Lab simplifications** (README): SRPN 0 is serviced (on silicon it never wins); no nesting; one CPU.
- **Tests** (`tests/test_vmcu_aurix.c`, `tests/test_qspi_aurix.c`): priority order, equal-priority source order, no
  nesting, SRR set and cleared, CLRR, SRE off, TOS ≠ 0 warning, each QSPI request kind with and without its enable;
  SPC58 dispatch unchanged.

## 4. Generator, step 8, pages, docs (task B)

- `mcal/include/Spi.h` field (§2.2). `tools/gen_config.py` reads `SpiLabIrqPriority` (required on AURIX, 1..255,
  `ERROR <path>: …` otherwise) and emits it; `config_layout.json` and its static asserts include the field.
- The ARXMLs and `tools/refcfg.py` (§2.4). The step 8 check (`spi_wiring_problems`) reports a missing parameter.
- MCU page (`tools/datasheet.py`): a section "Interrupts" with the SRC layout (§2.1), `GLOBALCON1`, the four QSPI
  requests and when they are raised, and the dispatch rule (highest SRPN first, no nesting, SRPN 0 serviced in the lab).
- README: exercise row 16 (interrupt mode), the lab simplifications, `SpiLabIrqPriority`.
- Tests: generator accepts and refuses the parameter; layout includes the field; the MCU page shows the section.

## 5. Spi interrupt mode and step 16 (task C, after A and B)

- `mcal/reference/Spi.c`:
  - `Spi_SetAsyncMode(SPI_INTERRUPT_MODE | SPI_POLLING_MODE)`: E_NOT_OK while a sequence is pending; otherwise
    calls `Spi_Hw_SetInterruptMode` and stores the mode.
  - Interrupt mode: `Spi_AsyncTransmit` starts the first frame; `Spi_Lab_FrameIrq` fetches the reply
    (`Spi_Hw_FrameDone`) and advances exactly as one polling step does (next frame, next job, notifications).
  - Hang timeout, both modes: a frame not done within max(1 ms, 10 × its duration from the configured baud rate)
    fails its job (`SPI_JOB_FAILED`) and sequence (`SPI_SEQ_FAILED`), calls the end notifications, and reports
    `Det_ReportRuntimeError(SPI_MODULE_ID, 0, 0x10 (Spi_MainFunction_Handling), SPI_E_HARDWARE_ERROR)`. Checked in
    `Spi_MainFunction_Handling`, which in interrupt mode only supervises (lab extension; the README says so).
    AUTOSAR reports `SPI_E_HARDWARE_ERROR` to the Dem as an extended production error; the lab has no Dem, so it
    reports it with `Det_ReportRuntimeError` and the lab value 0x5A (a lab stand-in, stated in Spi.h and the README).
    The unsent jobs of a failed sequence end `SPI_JOB_FAILED`. The timeout uses `Vmcu_Now` and the frame duration
    DataWidth / configured baud rate.
- `mcal/reference/aurix/Spi_Hw.c`: `Spi_Hw_SetInterruptMode` installs the RX ISR (`Irq_Install`) first, then clears
  a stale request (`CLRR`), sets the board module's `SRC_QSPInRX` (`SRPN` = `IrqPriority`, `SRE`, `TOS` 0) and
  `GLOBALCON1.RXEN`; the ISR which calls
  `Spi_Lab_FrameIrq`. Off: RXEN and SRE cleared. `Spi_Hw_DeInit` turns it off.
- The learner's `mcal/src` is not changed (the user's work in progress): the learner build links (no test calls the
  new hooks directly) and step 16 fails until the learner implements them.
- `tests/test_spi_irq_aurix.c`, step 16, on the board's TCAN2451 and L9966s:
  - an async sequence completes in interrupt mode with no `Spi_MainFunction_Handling` call; job and sequence
    notifications; received data equal to polling mode; one RX interrupt per frame;
  - each missing enable (RXEN, SRE, TOS ≠ 0, no ISR installed) ends in the hang timeout with the runtime error;
  - a Gpt ISR with a higher SRPN pending at the same time runs first; equal SRPN keeps source order; no nesting;
  - `Spi_SetAsyncMode` while pending returns E_NOT_OK; switching back to polling works.
- `app/main.c`'s boot loop and the `*_Lab_Reset` hooks stay valid (the Spi reset clears the mode).

## 6. Not in M3a

DMA (M3b); bus load, the Comms app, the checker's interrupt-routing rule and interrupt mode in the snapshot (M3c);
the dashboard SPI tab (M3d).

## 7. Done when

Ref aurix passes on aurix-1, aurix-2, aurix-fx-q1 and seed 6 with step 16; `build.py seeds` 20/20; spc58 unchanged
apart from new shared Python tests; dashboards and `build.py run` unchanged; the checker clean on the four boards.
