# M3b: SPI DMA mode (AURIX)

Status: approved design (2026-12-11). Second of four M3 slices (M3a interrupt mode, M3b DMA, M3c bus load and the
Comms app, M3d the dashboard SPI tab). Replaces the AURIX DMA parts of `2026-12-08-spi-lab-design.md` §5.2, §5.3 and
§7 for the real board. SPC58 has no SPI (R3b-2) and no DMA: nothing changes there.

## 1. Goal

The learner runs a whole Spi job by DMA, so the CPU takes one interrupt per job instead of one per frame, and learns:

- the two places a request is routed to the DMA: the request's `SRC.TOS` selects the DMA, and its `SRPN` is the
  number of the DMA channel it triggers;
- why the DMA needs the **global** address of a buffer, while `(uint32)&buf` gives the CPU's **local** alias;
- how a circular buffer keeps a register address fixed (`RXEXIT`) or alternates between two registers
  (`BACONENTRY`, `DATAENTRY`);
- why the job ends on the **RX** channel, never on TX-done: the TX channel finishes one frame before the last reply
  is in.

### 1.1 TC3xx facts this slice relies on

The TC3xx user manual is not in `D:/Embedded/datasheet` (only the TC36x and TC33x data sheets are). The facts below
come from the user manual as remembered, are **not verified against a document in the repo**, and every page that
states them says so: `TOS` = 1 selects the DMA and the request's `SRPN` selects the channel; with `RROAT` = 0 one
request performs one DMA move; a circular buffer of 2^CBL bytes wraps within an aligned 2^CBL window; `INCS`/`INCD`
= 1 means increment; QSPI0 is at `0xF0001C00` with the modules 0x100 apart; CPU0's DSPR is seen locally at
`0xD0000000` and globally at `0x70000000`. Register **positions** and the `INTCT`/`BLKM` encodings below are **lab
layout** and are labelled as such; the register and field **names** are TC3xx names.

## 2. Data flow

```
job start (CPU, Spi_AsyncTransmit or the end of the previous job):
  txTable[] = {BACON, d0} {BACON, d1} ... {BACON|LAST, dn-1}      staged by Spi_Hw in lab DMA RAM
  RX channel: SADR = &RXEXIT (circular 4 B), DADR = global(rxTable), 1 transfer per move, TREL = n, end interrupt
  TX channel: SADR = global(txTable), DADR = &BACONENTRY (circular 8 B), 2 transfers per move, TREL = n
  clear stale requests (CLRR on SRC_QSPInTX and SRC_QSPInRX, written together with the node's routing, i.e. read-modify-write: a bare CLRR write also zeroes SRPN/SRE/TOS), enable hardware requests (TSR.ECH) on both channels
  kick: TX channel CHCSR.SCH = 1  -> pair 0 moved -> frame 0 starts
each frame end (QSPI): RX request -> RX channel moves RXEXIT to rxTable[i]; TX request -> TX channel moves the next pair
RX channel TCOUNT = 0 -> ICH, SRC_DMACH<rx> -> CPU ISR -> rxTable copied to the channel buffers -> job end, next job
```

The TX request raised after the last frame finds the TX channel's transaction ended (`HTRE` = 0) and waits in `SRR`
(as M3a: a request that cannot be delivered stays pending); the next job clears it with `CLRR` (read-modify-write, keeping the routing) before enabling the
channel.

## 3. Interfaces (fixed: every task uses these names and values verbatim)

### 3.1 `vmcu/aurix/regs.h`

```c
/* ---------------- lab DMA RAM: 64 KB of CPU0 DSPR the DMA can reach (lab, see the MCU page "DMA") ---------------- */
#define VMCU_DMA_RAM_SIZE     0x10000u
#define VMCU_DMA_RAM_LOCAL    0xD0000000u   /* what (uint32)&x gives on CPU0 */
#define VMCU_DMA_RAM_GLOBAL   0x70000000u   /* the same RAM as every bus master (the DMA) sees it */
#define VMCU_QSPI_BASE(n)     (0xF0001C00u + 0x100u * (n))   /* lab: register n at base + 4 * its index in Vmcu_QspiRegs */

/* a named buffer in lab DMA RAM: the same name gives the same block for the whole run (allocated on the first call,
 * 8-byte aligned, contents zeroed by Vmcu_Reset); NULL and a warning when the RAM is full. On silicon this is a
 * linker section placement. */
void    *Vmcu_DmaBuf(const char *name, uint32_t bytes);
/* the 32-bit address the CPU sees for p: lab DMA RAM -> its LOCAL alias; a Vmcu_QspiRegs register -> its peripheral
 * address; anything else -> 0 */
uint32_t Vmcu_Addr(const volatile void *p);
```

```c
/* ---------------- DMA: 16 channels (lab layout; TC3xx names, see the MCU page "DMA") ---------------- */
typedef struct {
    volatile uint32_t SADR;    /* source address */
    volatile uint32_t DADR;    /* destination address */
    volatile uint32_t ADICR;   /* address and interrupt control */
    volatile uint32_t CHCFGR;  /* channel configuration; a write loads CHCSR.TCOUNT from TREL */
    volatile uint32_t CHCSR;   /* channel control and status */
    volatile uint32_t TSR;     /* transaction state: hardware request enable */
} Vmcu_DmaChRegs;
typedef struct {
    volatile uint32_t ERRSR;   /* bus error status (lab layout) */
    volatile uint32_t CLRE;    /* write 1: clear the ERRSR bit at the same position; reads 0 */
    Vmcu_DmaChRegs    CH[16];
} Vmcu_DmaRegs;
#define VMCU_DMA_CHANNELS 16u
extern Vmcu_DmaRegs Vmcu_AurixDma;
#define DMA (&Vmcu_AurixDma)

#define DMA_ADICR_SMF_SHIFT    0u     /* source offset = 4 << SMF bytes per transfer */
#define DMA_ADICR_xMF_MASK     0x7u
#define DMA_ADICR_INCS         (1u << 3)    /* 1: source address increments, 0: decrements */
#define DMA_ADICR_DMF_SHIFT    4u
#define DMA_ADICR_INCD         (1u << 7)
#define DMA_ADICR_CBLS_SHIFT   8u     /* source circular buffer: 2^CBLS bytes, used when SCBE = 1 */
#define DMA_ADICR_CBLD_SHIFT   12u
#define DMA_ADICR_CBL_MASK     0xFu
#define DMA_ADICR_SCBE         (1u << 20)
#define DMA_ADICR_DCBE         (1u << 21)
#define DMA_ADICR_INTCT_SHIFT  26u    /* lab: 2 = channel interrupt when TCOUNT reaches 0; other values: none */
#define DMA_ADICR_INTCT_MASK   0x3u
#define DMA_INTCT_END          2u
#define DMA_CHCFGR_TREL_SHIFT  0u     /* moves per transaction, 1..16383 */
#define DMA_CHCFGR_TREL_MASK   0x3FFFu
#define DMA_CHCFGR_BLKM_SHIFT  16u    /* lab: 0 = 1 transfer per move, 1 = 2 transfers per move; others warn, act as 0 */
#define DMA_CHCFGR_BLKM_MASK   0x7u
#define DMA_CHCFGR_RROAT       (1u << 19)   /* lab: must be 0 (one move per request); 1 warns and acts as 0 */
#define DMA_CHCFGR_CHDW_SHIFT  21u    /* lab: 2 = 32-bit transfers; others warn, act as 2 */
#define DMA_CHCFGR_CHDW_MASK   0x7u
#define DMA_CHDW_32            2u
#define DMA_CHCSR_TCOUNT_MASK  0x3FFFu      /* [13:0] moves left, read-only */
#define DMA_CHCSR_ICH          (1u << 18)   /* transaction ended (TCOUNT reached 0), read-only */
#define DMA_CHCSR_CICH         (1u << 26)   /* write 1: clear ICH */
#define DMA_CHCSR_SCH          (1u << 31)   /* write 1: software request, one move; reads 0 */
#define DMA_TSR_HTRE           (1u << 1)    /* hardware requests enabled, read-only */
#define DMA_TSR_ECH            (1u << 16)   /* write 1: set HTRE */
#define DMA_TSR_DCH            (1u << 17)   /* write 1: clear HTRE */
#define DMA_ERRSR_SER          (1u << 0)    /* source bus error */
#define DMA_ERRSR_DER          (1u << 1)    /* destination bus error */
#define DMA_ERRSR_ERRCH_SHIFT  8u           /* channel of the last error */
#define DMA_ERRSR_ERRCH_MASK   0xFu
#define SRC_TOS_DMA            1u           /* SRC.TOS value that routes a request to DMA channel SRPN */
```

`Vmcu_SrcRegs` gains, after `QSPISR`: `volatile uint32_t DMACH[16];   /* SRC_DMACHn: channel n's interrupt */`.
`Irq_SourceType` gains `IRQ_DMA_CH0 .. IRQ_DMA_CH15` after `IRQ_QSPI3_ERR`, before `IRQ_COUNT`
(`IRQ_DMA_CH0 + n` names channel n). The `SRC_TOS_SHIFT` comment becomes "0 = CPU0, 1 = DMA channel SRPN".

### 3.2 `mcal/include/Spi.h`

`Spi_ConfigType` gains, after `IrqPriority`:

```c
    boolean                             DmaEnable;     /* lab SpiLabDmaEnable: interrupt mode runs jobs by DMA */
    uint8                               DmaTxChannel;  /* lab SpiLabDmaTxChannel: 0..15 */
    uint8                               DmaRxChannel;  /* lab SpiLabDmaRxChannel: 0..15, not DmaTxChannel */
```

### 3.3 `mcal/include/Mcal_Hw.h` (inside `#ifdef VMCU_AURIX`, Spi part)

```c
#define SPI_LAB_DMA_MAX_FRAMES 64u   /* frames one job may have in DMA mode (the staging tables' size) */
void    Spi_Hw_SetDmaMode(boolean on);   /* on: the module's TX and RX requests routed to the configured DMA channels,
                                            the RX channel's end interrupt to CPU0 at IrqPriority, ISR installed;
                                            off: all of it disabled */
void    Spi_Hw_DmaBegin(void);           /* start staging a job: no frames */
void    Spi_Hw_DmaAddFrame(const Spi_ExternalDeviceConfigType *dev, const Spi_ChannelConfigType *ch,
                           Spi_DataBufferType data, boolean last);   /* append one {BACON, data} pair */
void    Spi_Hw_DmaStart(void);           /* program both channels for the staged frames, clear stale requests,
                                            enable them and kick the first pair */
Spi_DataBufferType Spi_Hw_DmaRx(uint16 i);   /* frame i's reply, valid after the job end */
void    Spi_Hw_DmaAbort(void);           /* both channels' hardware requests off (a failed job) */
void    Spi_Lab_JobDmaDone(void);        /* generic part, called by Spi_Hw's DMA ISR at the job end */
```

### 3.4 ARXML

`SpiDriver/SpiLabDmaEnable` (boolean), `SpiDriver/SpiLabDmaTxChannel` and `SpiDriver/SpiLabDmaRxChannel` (integers
0..15, different) in `config/aurix/Mcal.arxml`, the test fixture ARXMLs and every generated reference configuration
(`tools/refcfg.py`); all three required on AURIX. Shipped reference: enabled, TX 4, RX 5. The learner's
`config/aurix/Mcal.arxml` gets the same three values.

## 4. vmcu (task A)

- **Lab DMA RAM** (`vmcu/aurix/dma.c`, new): `Vmcu_DmaBuf` and `Vmcu_Addr` (§3.1). Allocation is by name for the
  whole process (tests re-init drivers many times); `Vmcu_Reset` zeroes the contents and keeps the blocks.
- **Address resolution** by the DMA: `VMCU_DMA_RAM_GLOBAL .. + SIZE` is lab RAM; a `VMCU_QSPI_BASE(n)` register
  address is that register, read and written through the same handlers as a CPU access (a `DATAENTRY` write pushes the
  TX FIFO, an `RXEXIT` read pops the RX FIFO). Anything else, the local alias included, is a bus error: the transfer
  is not done, `ERRSR.SER` (source) or `DER` (destination) and `ERRCH` are set, the channel's `HTRE` is cleared and
  its transaction stops, one `dma` event `{"kind":"error", "ch", "addr", "dir":"src"|"dst"}` is emitted, and a
  warning names the channel and the address ("0xD0000040 is CPU0's local alias: the DMA needs the global address
  0x70000040").
- **Moves:** a move is `BLKM`+1 transfers of 32 bits; after each transfer the address advances by `4 << xMF` (up or
  down per `INCx`) and, with `xCBE` = 1, only its low `CBLx` bits change (it wraps inside the aligned 2^CBLx window).
  A move decrements `TCOUNT`; at 0 the transaction ends: `ICH` set, `HTRE` cleared, one `dma` event
  `{"kind":"end", "ch"}`, and if `INTCT` = 2 the channel raises `SRC_DMACH<n>` (`Aurix_RaiseSrc`). A request (hardware
  or `SCH`) to a channel with `TCOUNT` = 0 does nothing and warns once per channel. A move takes no virtual time (lab).
- **Routing:** `Aurix_RaiseSrc` on a node with `TOS` = 1 and `SRE` = 1 hands the request to channel `SRPN` if
  `SRPN` < 16 and that channel's `HTRE` = 1: the DMA performs one move and `SRR` is cleared. Otherwise `SRR` stays set
  and the request is retried when the channel's `TSR.ECH` is written or the node is written with `SRE` = 1. `TOS` = 1
  with `SRPN` ≥ 16 warns once ("no DMA channel SRPN"). The M3a warning "TOS selects no CPU0" now applies to `TOS` 2..3
  only. Requests handed to the DMA from inside a peripheral's event (a QSPI frame end) run after that event's handler
  returns, highest channel number first, so the QSPI model is never re-entered.
- `Vmcu_Reset` zeroes every DMA register and the `DMACH` nodes.
- **meta.c**: the DMA channel registers (fields of §3.1), `ERRSR`, and the `SRC_DMACHn` nodes, so the dashboard
  and the snapshot show them.
- **Tests** (`tests/test_dma_aurix.c`, new; `tests/test_vmcu_aurix.c` for routing): `Vmcu_DmaBuf` same name same
  block, full RAM; `Vmcu_Addr` for RAM, a QSPI register and a stack variable; a RAM-to-RAM move by `SCH`; `INCS`=0
  decrement; `SMF`; source and destination circular buffers; `BLKM` 1; `TREL`/`TCOUNT`/`ICH`/`CICH`; end interrupt
  with and without `INTCT` = 2; `TCOUNT` = 0 request; routing with `TOS` = 1 to `HTRE` 1 and 0 (waits, then fires on
  `ECH`); `SRPN` ≥ 16; local alias and unmapped address bus errors in both directions with `ERRSR` and `CLRE`; a
  QSPI frame fed by a DMA pair and its reply moved by DMA; reset.

## 5. Generator, step 8, pages, docs (task B)

- `mcal/include/Spi.h` fields (§3.2), `SPI_LAB_DMA_MAX_FRAMES` is task C's (Mcal_Hw.h) but the generator uses the same
  value 64. `tools/gen_config.py` reads the three parameters (required on AURIX; `SpiLabDmaEnable` true/false;
  channels 0..15 and different; when enabled, every job's frame count — the sum of its channels' `SpiIbNBuffers` or
  `SpiEbMaxLength` — at most 64; `ERROR <path>: …` otherwise) and emits them; `config_layout.json` and its static
  asserts include the fields.
- The ARXMLs and `tools/refcfg.py` (§3.4). The step 8 check (`spi_wiring_problems`) reports a missing or invalid
  parameter.
- MCU page (`tools/datasheet.py`) §4 "DMA", replacing the reserved text: the lab DMA RAM and its two aliases, the
  register layout (§3.1, labelled lab layout with TC3xx names), the routing (`TOS` = 1, `SRPN` = channel), one move
  per request, the circular buffer, the end interrupt, bus errors, the QSPI register addresses, and the §1.1 notice.
  §5 "Interrupts" gains the `DMACH` nodes and the new meaning of `TOS` = 1.
- README: exercise row 17 (DMA mode: the routing, the global address, the circular buffers, ending on the RX channel,
  clearing stale requests), `SpiLabDmaEnable/TxChannel/RxChannel`, and the lab simplifications (16 channels, a move
  takes no time, lab register layout, `RROAT` = 0 only, 32-bit transfers only, no linked descriptors, no cache).
- Tests: generator accepts and refuses each parameter (range, TX = RX, too many frames); layout includes the fields;
  the MCU page shows §4.

## 6. Spi DMA mode and step 17 (task C, after A and B)

- `mcal/reference/Spi.c`:
  - With `DmaEnable`, `Spi_SetAsyncMode(SPI_INTERRUPT_MODE)` calls `Spi_Hw_SetDmaMode(TRUE)` instead of
    `Spi_Hw_SetInterruptMode(TRUE)`; polling mode turns it off. `Spi_SyncTransmit` and polling mode stay
    CPU-driven.
  - In DMA mode a job is staged (`Spi_Hw_DmaBegin`, one `Spi_Hw_DmaAddFrame` per frame, `LAST` on the job's final
    frame) and started (`Spi_Hw_DmaStart`); `Spi_Lab_JobDmaDone` copies the replies (`Spi_Hw_DmaRx`) into the
    channels' buffers and ends the job as one polling job end does (notifications, next job, sequence end).
  - Hang timeout in DMA mode: a job not done within max(1 ms, 10 × the sum of its frames' durations from the
    configured baud rate) fails as in M3a (job and sequence FAILED, unsent jobs FAILED, notifications,
    `Det_ReportRuntimeError(..., SPI_E_HARDWARE_ERROR)`), and calls `Spi_Hw_DmaAbort` first.
- `mcal/reference/aurix/Spi_Hw.c`: the staging tables come from `Vmcu_DmaBuf("Spi.tx", 8 * 64)` and
  `Vmcu_DmaBuf("Spi.rx", 4 * 64)`; their addresses for the DMA are `Vmcu_Addr(p) - VMCU_DMA_RAM_LOCAL +
  VMCU_DMA_RAM_GLOBAL`. `Spi_Hw_SetDmaMode(TRUE)`: install the ISR on `IRQ_DMA_CH0 + rx`, `CLRR` then
  `SRPN` = `IrqPriority`, `SRE`, `TOS` 0 on `SRC_DMACH<rx>`; `CLRR` then `SRPN` = channel, `SRE`, `TOS` = 1 on the
  module's TX and RX nodes; `GLOBALCON1.TXEN | RXEN`. `Spi_Hw_DmaStart`: RX channel first (SADR = `RXEXIT`
  circular 4 B, DADR = rx table global, INCD, BLKM 0, CHDW 32, INTCT 2, TREL = n), then the TX channel (SADR = tx
  table global, INCS, DADR = `BACONENTRY` circular 8 B, BLKM 1, CHDW 32, TREL = n), `CLRR` on the module's TX and RX
  nodes (read-modify-write, keeping the routing: a bare CLRR write also zeroes SRPN/SRE/TOS), `TSR.ECH` on RX then TX, `CHCSR.SCH` on TX. The DMA ISR clears `ICH` (`CICH`) and calls
  `Spi_Lab_JobDmaDone`. `Spi_Hw_DeInit` turns DMA mode off.
- The learner's `mcal/src` is not changed (the user's work in progress): the learner build links (no test calls the
  new hooks directly) and step 17 fails until the learner implements them.
- Step 16's tests (`tests/test_spi_irq_aurix.c`) keep testing per-frame interrupt mode: they initialise the Spi with
  a copy of the generated configuration whose `DmaEnable` is FALSE.
- `tests/test_spi_dma_aurix.c`, test group "SpiDma", step 17 in `tests/test_main.c`, on the board's TCAN2451 and the
  L9966 pair-burst job:
  - an async sequence completes in DMA mode with no `Spi_MainFunction_Handling` call; exactly one CPU interrupt per
    job (`IRQ_DMA_CH0 + rx`) and none from the QSPI nodes; the received data equal polling mode's; job and sequence
    notifications;
  - two sequences back to back: the stale TX request of the first job does not shift the second;
  - faults, each ending in the hang timeout with the runtime error: a channel's `DADR`/`SADR` set to the local alias
    (bus error, `ERRSR` set), a QSPI node left at `TOS` 0, `SRPN` ≠ the channel, `HTRE` off (`DCH`);
  - `Spi_SetAsyncMode` back to polling works with `DmaEnable`, and `Spi_SyncTransmit` stays CPU-driven.
- `app/main.c`'s boot loop and the `*_Lab_Reset` hooks stay valid (the Spi reset turns DMA mode off).

## 7. Not in M3b

The checker's DMA and interrupt-routing rule (M3c, both read `SRC`); bus load and the Comms app (M3c); the dashboard
SPI tab and `dma` events in it (M3d); linked descriptors, data cache, DMA move time.

## 8. Done when

Ref aurix passes on aurix-1, aurix-2, aurix-fx-q1 and seed 6 with steps 16 and 17; `build.py seeds` 20/20; spc58
unchanged; unittest green; dashboards and `build.py run` unchanged; the checker clean on the four boards.
