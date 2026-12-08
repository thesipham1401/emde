# MCAL Lab, Sub-project 2a: SPI Communication Lab — Design

Date: 2026-12-08
Status: approved in brainstorming. Awaiting review of this spec.

## 1. Purpose

Sub-project 1 gave the learner a virtual MCU with Mcu, Port, Dio and Gpt. This sub-project adds the first communication bus: **SPI**, with two slave chips on the board. The learner practises three things:

1. **Writing the AUTOSAR Spi driver** (R4.4, handler level 2) against virtual SPI and DMA registers, in both flavours.
2. **Configuring from datasheets.** Each chip, the MCU and the board come as numbered datasheet pages. The lab ships several variants and can generate random ones, so the configuration must be worked out again for each set.
3. **Debugging communication faults** with a logic analyzer, register snapshots, a configuration checker, bus-load measurements and 21 planted fault scenarios.

The original plan in the sub-project 1 design listed CAN as sub-project 2. The learner chose SPI first. CAN, I2C and MSC follow as later sub-projects, each with its own design.

### Success criteria
- Still one command, and still only **clang**, **Python 3** (standard library only) and **Node 22** (no npm packages). The ELF image uses `ld.lld` and `llvm-objcopy`, which ship with the installed LLVM.
- The reference Spi driver passes the whole test suite in **both flavours** and in all **three transfer modes** (polling, interrupt, DMA).
- Every shipped variant set, and the sets from 50 fixed random seeds, has a reference configuration that passes the checker. Every datasheet set can be solved.
- The checker reads the configuration from **ARXML, the ELF/HEX image and the register snapshot**, and reports each finding with the datasheet section that settles it.
- Each of the 21 scenarios shows its symptom with the fault in place, and runs clean with the fault removed.
- The dashboard shows the SPI frames as logic-analyzer traces with protocol decoding, cursors and triggers, plus the bus load against its budget.
- A learner can follow the exercise path in §11 from an empty Spi skeleton to a working app that meets its load budget, in both flavours.

## 2. Files

New and changed files only. Everything else is as in sub-project 1.

```
AUTOSAR/06_mcal_lab/
├── devices/                          one JSON per variant, the single source of truth (§6)
│   ├── sbc/     SBC-A.json, SBC-B.json, SBC-C.json
│   ├── eeprom/  EE-A.json, EE-B.json
│   └── mcu/     aurix-1.json, aurix-2.json, spc58-1.json, spc58-2.json   (each includes its board wiring)
├── vmcu/
│   ├── vmcu.h / vmcu.c               + priority dispatch (§3.1), + spi/dma/job/load events, + lab DMA RAM (§5.3), + snapshot
│   ├── spi_wire.h / spi_wire.c       frame timeline, slave-side sampling, timing checks (§4)
│   ├── dev_eeprom.c, dev_sbc.c       slave models, parameterised by the variant (§6)
│   ├── load.c                        bus-load, latency and ISR-time accounting (§9)
│   ├── aurix/                        + QSPI and DMA models, + PISEL, + SRC for QSPI and DMA
│   └── spc58/                        + DSPI, eDMA and DMAMUX models, + IMCR
├── det/Det.c                         + Spi service and error names
├── mcal/
│   ├── include/Spi.h                 provided, R4.4 signatures (§7)
│   ├── src/Spi.c, src/<flavour>/Spi_Hw.c         learner skeletons with TODO markers per step
│   └── reference/Spi.c, reference/<flavour>/Spi_Hw.c
├── config/<flavour>/Mcal.arxml       + Spi module, + SPI pins in Port, + DMA vendor parameters
├── app/
│   ├── Comms.c / Comms.h             SBC watchdog trigger, SBC status poll, EEPROM event log (§10)
│   └── main.c                        + cyclic comms schedule
├── scenarios/01_*.json … 21_*.json   planted faults (§12)
├── tests/
│   ├── test_spi.c, test_spi_wire.c, test_dev_eeprom.c, test_dev_sbc.c, test_dma.c, test_load.c
│   ├── test_variants.py, test_checker.py, test_image.py, test_scenarios.py
└── tools/
    ├── datasheet.py                  variant JSON → HTML datasheet pages
    ├── variants.py                   load, validate and randomly generate variant sets
    ├── image.py                      build config.elf / config.hex / config.map, ELF32 and Intel HEX readers
    ├── check_config.py               the configuration checker (§8)
    ├── gen_config.py                 + Spi config, + device parameter C file, + layout JSON
    ├── build.py                      + --variant, --seed, --scenario, --answer, --hint, --give-up, --snapshot, --image
    ├── dashboard.mjs                 + datasheet routes, + --app (opens an Edge/Chrome app window)
    └── dashboard.html                + SPI tab: analyzer, load panel
```

## 3. Architecture changes

The native host program, the register access macros, virtual time and the event stream stay as in sub-project 1. The changes:

### 3.1 Interrupt dispatch by priority
- Pending, enabled interrupts are dispatched **highest priority first**: `SRC.SRPN` on AURIX, the `INTC_PSR` value on SPC58. Equal priorities run in source order, so existing tests behave as before.
- There is still **no nesting**. A running ISR delays every other one. That is what makes scenario 21 (RX overflow behind a long Gpt ISR) possible.

### 3.2 One SPI hardware unit, two chip selects
Each flavour models **one** SPI hardware unit (SPC58: one DSPI instance; AURIX: one QSPI module) with two chip-select lines: one to the SBC, one to the EEPROM. Sharing one unit is deliberate: AUTOSAR sequences queue on a shared unit, which scenario 15 depends on. Which instance and which CS numbers are used comes from the MCU variant.

### 3.3 Per-frame time steps
A frame is one step in virtual time: the transfer starts when the peripheral takes a word from its TX FIFO and completes after the frame's full duration (§4.2). Interrupts and DMA requests caused by a frame are raised at its end. Nothing can happen inside a frame.

### 3.4 Variant set
A run always has one **variant set**: one SBC, one EEPROM and one MCU variant. The MCU variant fixes the flavour and the board, so `build.py` takes the flavour from it; an explicit `--flavor` that disagrees is an error. Without `--variant` or `--seed`, the default set is `SBC-A,EE-A,aurix-1` (or `spc58-1` with `--flavor spc58`). `build.py --variant SBC-B,EE-A,spc58-2` picks one; `--seed N` generates a random valid set (§6.4). `gen_config.py` turns the set into `config/gen/Devices_Cfg.c`, which parameterises the device models and the MCU-specific parts of the vmcu (peripheral clock, FIFO depth, pin mux). The set's name is printed at start-up and shown on the dashboard.

## 4. The SPI wire (`spi_wire.c`)

### 4.1 Input
For each frame: the master's settings (CPOL, CPHA, bit order, frame length, SCLK period, CS lead, trail and idle times, which CS, whether CS stays asserted after the frame), the MOSI word, and the slave's datasheet parameters.

### 4.2 Behaviour
1. **Build the master timeline.** CS falls; after the lead time, SCLK runs for the frame's bits; MOSI changes on the master's shift edges; after the trail time, CS rises unless the frame continues (CONT). Every edge has a time in ns. Frame duration = lead + bits × SCLK period + trail; the idle time is enforced before the next frame on the same unit.
2. **Sample as the slave.** The slave samples MOSI on the sampling edge of **its own** mode, in **its own** bit order and word length. A mode, order or length mismatch therefore corrupts data exactly as on real hardware, with no special cases.
3. **Drive MISO as the slave** on its shift edges. The master samples MISO in the master's mode.
4. **Check the timing** against the slave's limits: maximum SCLK frequency, minimum CS lead, trail and idle. A violation flips bits chosen by a fixed seed (same run, same result) and emits a `warn` event naming the limit and the datasheet section.
5. **No CS, no slave.** If the slave's CS line is not asserted (wrong CS, CS pin not in its alternate function), the slave ignores the frame and leaves MISO undriven. An undriven MISO reads its pull level, or a seeded random level when floating, as in the sub-project 1 board model.
6. **The MISO pin decides what the master sees.** If the MISO pin is not in its SPI input function, or the input mux (`IMCR` / `PISEL`) does not select it, the master reads 0.

### 4.3 Output
One `spi` event per frame (§9.3) that carries the parameters of the master timeline, from which the dashboard redraws every edge, plus the words sent and received on both sides.

## 5. Register models

Field names follow the reference manuals. Positions that are not public, or that the lab simplifies, are *lab layout* and marked `/* lab layout */` in `regs.h`, as in sub-project 1.

### 5.1 SPC58-style: DSPI, eDMA, DMAMUX, IMCR

| Register | Fields used |
|---|---|
| `DSPI_MCR` | `MSTR`, `HALT`, `MDIS`, `CLR_TXF`, `CLR_RXF` |
| `DSPI_CTAR0/1` | `FMSZ` (frame size − 1), `CPOL`, `CPHA`, `LSBFE`, `PBR`, `BR`, `DBR`, `PCSSCK`, `CSSCK`, `PASC`, `ASC`, `PDT`, `DT` |
| `DSPI_PUSHR` | `CONT`, `CTAS`, `EOQ`, `PCS`, `TXDATA` (32-bit write: command bits + data) |
| `DSPI_POPR` | received data |
| `DSPI_SR` | `TCF`, `EOQF`, `TFFF`, `RFDF`, `TFUF`, `RFOF`, `TXRXS`; write 1 to clear |
| `DSPI_RSER` | `TCF_RE`, `EOQF_RE`, `TFFF_RE`, `TFFF_DIRS`, `RFDF_RE`, `RFDF_DIRS`, `RFOF_RE` |
| `SIUL2_IMCR[m]` | input source for the DSPI SIN (MISO) signal |
| `DMAMUX_CHCFG[n]` | `ENBL`, `SOURCE` |
| `eDMA TCD[n]` | `SADDR`, `SOFF`, `ATTR.SSIZE/DSIZE`, `NBYTES`, `SLAST`, `DADDR`, `DOFF`, `CITER`, `BITER`, `DLAST_SGA`, `CSR.START/INTMAJOR/DREQ/DONE/ACTIVE` |
| `eDMA ERR`, `ES` | error flags: source or destination bus error, with the failing channel |
| `eDMA INT`, `CINT` | major-loop interrupt flags, clear |

- SCLK = fPER / PBR × (1 + DBR) / BR, with PBR ∈ {2, 3, 5, 7} and BR ∈ {2, 4, 6, 8, 16, 32, 64, 128, 256, 512, …}.
- CS lead = PCSSCK × CSSCK / fPER, trail = PASC × ASC / fPER, idle = PDT × DT / fPER, with prescalers ∈ {1, 3, 5, 7} and scalers 2^(n+1).
- TX and RX FIFO depth comes from the MCU variant.
- A DSPI request reaches the eDMA only through a `DMAMUX` channel with `ENBL` = 1 and the right `SOURCE`. The source numbers are listed in the MCU datasheet.

### 5.2 AURIX-style: QSPI, DMA, PISEL, SRC

| Register | Fields used |
|---|---|
| `QSPI_GLOBALCON` | `EN`, `TQ`, `MS` (master) |
| `QSPI_ECONz` | `Q`, `A`, `B`, `C`, `CPH`, `CPOL`, `BE` |
| `QSPI_BACONENTRY` | `DL` (data length − 1), `MSB`, `CS`, `LEAD`, `TRAIL`, `IDLE`, `LAST`, `BYTE` *(lab layout)* |
| `QSPI_DATAENTRY` | TX data |
| `QSPI_RXEXIT` | RX data |
| `QSPI_STATUS` | `TXF`, `RXF`, `PT1F`, `PT2F`, `ERRORFLAGS` (TX underflow, RX overflow) |
| `QSPI_FLAGSCLEAR` | clears status flags |
| `QSPI_SSOC` | `OEN` per CS line (CS output enable) |
| `QSPI_PISEL` | `MRIS` (MISO input select) |
| `SRC_QSPIxTX/RX/ERR/PT` | `SRE`, `SRPN`, `TOS` (0 = CPU0, 3 = DMA *(lab layout)*) |
| `DMA_CHn` | `SADR`, `DADR`, `ADICR` (`SMF`, `INCS`, `DMF`, `INCD`, `INTCT`) *(lab layout)*, `CHCFGR` (`TREL`, `CHDW`, `RROAT`), `CHCSR` (`TCOUNT`, `ICH`, `SCH`, `ERR`) |
| `DMA_ERRSR` | `SER`, `DER` (source, destination bus error) |

- SCLK = fQSPI / ((TQ + 1) × (Q + 1) × (A + B + C + 1)).
- *Lab layout:* CS lead, trail and idle = (field + 1) × (TQ + 1) × (Q + 1) / fQSPI.
- A QSPI service request reaches the DMA only when its `SRC.TOS` selects the DMA and the DMA channel's request number (`CHCFGR`) matches. The mapping is listed in the MCU datasheet.

### 5.3 Lab DMA RAM: local and global addresses
- The vmcu provides 64 KB of **DMA-visible lab RAM**. `VMCU_DMA_BUF(type, name, count)` declares a buffer inside it.
- The RAM has two aliases, as on the real chips: a CPU-local address and a global address. AURIX-style: local `0xD000_0000`, global `0x7000_0000` (as for CPU0 DSPR). SPC58-style: *lab layout* local `0x5080_0000`, global `0x4000_0000`.
- `Vmcu_GlobalAddr(ptr)` and `Vmcu_LocalAddr(ptr)` turn a buffer pointer into its 32-bit address; they stand in for the vendor's global-address macros.
- The DMA resolves only **global** addresses of lab RAM and peripheral register addresses. Anything else (a local alias, a stack buffer, a NULL) raises a DMA bus error (`ES` / `ERRSR`) and emits a `dma` error event.
- Peripheral registers get 32-bit lab addresses as well, listed in `regs.h`, so a DMA descriptor can point at `PUSHR` or `DATAENTRY`.

### 5.4 Interrupt sources
New `Irq_SourceType` values per flavour: SPC58 `IRQ_DSPI_EOQF`, `IRQ_DSPI_TCF`, `IRQ_DSPI_RFDF`, `IRQ_DSPI_ERR`, `IRQ_EDMA_CHn` (one per channel used); AURIX `IRQ_QSPI_TX`, `IRQ_QSPI_RX`, `IRQ_QSPI_PT`, `IRQ_QSPI_ERR`, `IRQ_DMA_CHn`.

## 6. Devices and variants

Both chips are **made-up lab parts**, `LSBC` and `LEE25`. They behave like typical automotive parts and copy no real chip's datasheet.

### 6.1 LEE25 EEPROM (25xx-style)
- Commands: `WREN` 0x06, `WRDI` 0x04, `RDSR` 0x05, `WRSR` 0x01, `READ` 0x03, `WRITE` 0x02. Command, address and data are sent in one CS assertion.
- `WRITE` needs the write-enable latch (`WEL`); `WEL` clears after every write and after `WRDI`.
- During the write time `tWC`, status bit `WIP` is 1 and every command except `RDSR` is ignored.
- A write past the end of a page wraps to the start of the same page.
- Writes into the area protected by the status register's `BP` bits are ignored silently.
- If CS rises in the middle of a command, the command is aborted. A `WRITE` aborted before its last data byte writes nothing.
- SPI mode 0 or mode 3 (both accepted), MSB first, 8-bit words.

### 6.2 LSBC system basis chip
- **Frames:** 16 bit = R/W (bit 15), address (bits 14:8), data (bits 7:0). Variants with CRC use 24 bit: the 16 bits plus a CRC-8 over them; polynomial and init value are in the datasheet.
- **Each reply is one frame late:** MISO in frame N carries the global status byte (high byte) and the data requested by frame N−1 (low byte), plus the CRC in CRC variants.
- **Registers:** `DEV_ID` (read-only, value per variant), `MODE` (NORMAL, STANDBY, SLEEP), `WD_CFG`, `WD_TRIG`, `STATUS` (`SPIERR` frame length or timing, `CRCERR`, `WDFAIL`, `WAKE`; read clears), `RST_CNT`.
- A frame with the wrong length, a wrong CRC, or less than the minimum CS idle time before it is **ignored**, and `SPIERR` or `CRCERR` is set.
- **Window watchdog:** a write to `WD_TRIG` must come between `tWD_open` and `tWD_close` after the previous one. Too early or too late counts a fail and sets `WDFAIL`. After the variant's fail limit, the SBC asserts reset: the vmcu emits a `reset` event "ECU reset by SBC watchdog" and the run stops. Missing triggers entirely counts as late at `tWD_close`.

### 6.3 Shipped variants

| Variant | Mode | Frame | CRC-8 | fSCLK max | CS lead / trail / idle min | Watchdog window | Fail limit | `DEV_ID` |
|---|---|---|---|---|---|---|---|---|
| SBC-A | 1 (CPOL 0, CPHA 1) | 16 bit | no | 4 MHz | 250 / 250 / 1000 ns | 10–30 ms | 3 | `0xA1` |
| SBC-B | 0 | 24 bit | poly `0x1D`, init `0xFF` | 2 MHz | 500 / 500 / 2000 ns | 15–25 ms | 2 | `0xB2` |
| SBC-C | 3 | 16 bit | no | 5 MHz | 100 / 100 / 600 ns | 8–12 ms | 1 | `0xC3` |

| Variant | Address | Page | tWC | fSCLK max | CS lead / trail / idle min |
|---|---|---|---|---|---|
| EE-A | 16 bit | 32 bytes | 5 ms | 5 MHz | 100 / 100 / 100 ns |
| EE-B | 24 bit | 64 bytes | 3 ms | 10 MHz | 50 / 50 / 100 ns |

MCU variants fix: the peripheral clock (aurix-1: fQSPI 100 MHz; aurix-2: 80 MHz; spc58-1: fPER 80 MHz; spc58-2: 40 MHz), the SPI instance, FIFO depth, the pins for SCLK, MOSI, MISO and both CS lines with their ALT numbers, the `IMCR` / `PISEL` value, DMA request numbers, and the **board wiring**: which CS goes to which chip, and which board pull resistors exist (for example a pull-up on MISO on one board and none on the other).

### 6.4 Variant files and random sets
- Each variant file holds its parameters plus its datasheet text fragments. `variants.py` validates them against one schema.
- `--seed N` picks each parameter from the shipped ranges with a seeded generator, then **proves the set solvable**: it builds a reference configuration (§8.4) and runs the checker on it. A set that fails is drawn again with the next sub-seed.
- The **requirements sheet** (§9.1) is derived from the set: the watchdog trigger period is the middle of the SBC window, and the deadlines come from the window and the EEPROM write time.

### 6.5 Datasheet pages (`datasheet.py`)
Five HTML pages per variant set, printable, served by the dashboard at `/datasheet/<name>`:

| Page | Sections |
|---|---|
| LSBC | §1 Features, §2 Pinout, §3 Timing (table + SVG timing diagram), §4 SPI protocol and frame format, §5 Registers, §6 Watchdog |
| LEE25 | §1 Features, §2 Pinout, §3 Timing, §4 SPI protocol, §5 Status register, §6 Commands |
| MCU | §1 Clocks, §2 SPI unit (registers, FIFO depth, baud and CS-delay formulas), §3 Pin mux table, §4 DMA (channels, request sources), §5 Interrupt sources |
| Board | Schematic as SVG: MCU pins to chip pins, pull resistors, net names |
| Requirements | Traffic table with periods and deadlines, bus-load and CPU-load budgets |

Section numbers are fixed across variants, so checker messages and scenario hints can cite them.

## 7. MCAL API: Spi (provided header, R4.4)

Module ID 83. Handler level 2 (`SpiLevelDelivered` = 2): synchronous and asynchronous transmission, IB and EB channels.

| Service | ID |
|---|---|
| `Spi_Init(const Spi_ConfigType*)` | 0x00 |
| `Spi_DeInit(void)` | 0x01 |
| `Spi_WriteIB(Spi_ChannelType, const Spi_DataBufferType*)` | 0x02 |
| `Spi_AsyncTransmit(Spi_SequenceType)` | 0x03 |
| `Spi_ReadIB(Spi_ChannelType, Spi_DataBufferType*)` | 0x04 |
| `Spi_SetupEB(Spi_ChannelType, const Spi_DataBufferType*, Spi_DataBufferType*, Spi_NumberOfDataType)` | 0x05 |
| `Spi_GetStatus(void)` | 0x06 |
| `Spi_GetJobResult(Spi_JobType)` | 0x07 |
| `Spi_GetSequenceResult(Spi_SequenceType)` | 0x08 |
| `Spi_SyncTransmit(Spi_SequenceType)` | 0x0A |
| `Spi_GetHWUnitStatus(Spi_HWUnitType)` | 0x0B |
| `Spi_Cancel(Spi_SequenceType)` | 0x0C |
| `Spi_SetAsyncMode(Spi_AsyncModeType)` | 0x0D |
| `Spi_MainFunction_Handling(void)` | 0x10 |

DET errors: `SPI_E_PARAM_CHANNEL` 0x0A, `SPI_E_PARAM_JOB` 0x0B, `SPI_E_PARAM_SEQ` 0x0C, `SPI_E_PARAM_LENGTH` 0x0D, `SPI_E_PARAM_UNIT` 0x0E, `SPI_E_PARAM_POINTER` 0x10, `SPI_E_UNINIT` 0x1A, `SPI_E_SEQ_PENDING` 0x2A, `SPI_E_SEQ_IN_PROCESS` 0x3A, `SPI_E_ALREADY_INITIALIZED` 0x4A.

Behaviour the tests check: job priorities on a shared unit, interruptible versus non-interruptible sequences, sequences sharing jobs (`SPI_E_SEQ_PENDING`), job and sequence end notifications, `Spi_Cancel` at the next job boundary, and async polling mode advancing only in `Spi_MainFunction_Handling`.

**Transfer modes.** Polling and interrupt are AUTOSAR async modes (`Spi_SetAsyncMode`). DMA is a lab **vendor-specific** parameter of the hardware unit (`SpiLabDmaEnable`), as real MCAL vendors add their own. In DMA mode the CPU handles only the job-end interrupt. The transfer mode applies to asynchronous transmission only: `Spi_SyncTransmit` always runs the unit from the CPU by polling its flags, as most vendor drivers do.

Like the sub-project 1 drivers, the Spi driver has a generic part (`Spi.c`, no register access) and a flavour part (`<flavour>/Spi_Hw.c`, DSPI or QSPI plus DMA).

## 8. Configuration and the checker

### 8.1 ARXML subset
- `SpiGeneral`: `SpiLevelDelivered` (must be 2), `SpiChannelBuffersAllowed`, `SpiInterruptibleSeqAllowed`, `SpiHwStatusApi`, `SpiCancelApi`.
- `SpiExternalDevice`: `SpiBaudrate`, `SpiCsIdentifier`, `SpiCsPolarity`, `SpiDataShiftEdge` (LEADING / TRAILING), `SpiShiftClockIdleLevel`, `SpiEnableCs`, `SpiHwUnit`, `SpiTimeClk2Cs` (trail), and the lab vendor parameters `SpiLabTimeCs2ClkNs` (lead), `SpiLabTimeCsIdleNs` (idle), `SpiLabClockRef` (reference to a `McuClockReferencePoint`).
- `SpiChannel`: `SpiChannelId`, `SpiChannelType` (IB / EB), `SpiDataWidth`, `SpiDefaultData`, `SpiIbNBuffers` / `SpiEbMaxLength`, `SpiTransferStart` (MSB / LSB).
- `SpiJob`: `SpiJobId`, `SpiJobPriority`, `SpiDeviceAssignment`, `SpiChannelList`, `SpiJobEndNotification`.
- `SpiSequence`: `SpiSequenceId`, `SpiInterruptibleSequence`, `SpiJobAssignment`, `SpiSeqEndNotification`.
- `SpiDriver`: `SpiLabDmaEnable`, `SpiLabDmaTxChannel`, `SpiLabDmaRxChannel` (vendor-specific).
- Port gains the SPI pins (alternate functions) and the input-mux value as a lab Port parameter `PortLabInputMux`.

### 8.2 Generator
`gen_config.py` computes the prescalers the way real configuration tools do: from `SpiBaudrate` and the clock frequency behind `SpiLabClockRef`, it picks the highest achievable SCLK not above the request, and the shortest achievable CS times not below the requested ones. It stops with `ERROR <ARXML path>: <message>` when nothing achievable is within 50 % of the request, plus the sub-project 1 checks applied to the new containers. It also writes `Spi_PBcfg.c`, `Devices_Cfg.c` and `config_layout.json` (offset, size and type of every field the checker reads).

### 8.3 The configuration image (`image.py`)
- The post-build configuration files are compiled again for a 32-bit target: `--target=arm-none-eabi` (AURIX, little-endian) or `armeb-none-eabi` (SPC58, big-endian), `-nostdlib`, linked by `ld.lld` with a linker script that puts them at a fixed flash address, with `-Map`. `llvm-objcopy -O ihex` writes `config.hex`.
- The target build contains `_Static_assert(offsetof(...) == N)` for every field in `config_layout.json`, so the layout file cannot drift from the real struct layout.
- `image.py` holds a pure-Python ELF32 reader (both byte orders: section headers, symbol table, data by address) and an Intel HEX reader. It resolves a symbol, follows pointers through the image and decodes fields by the layout file.

### 8.4 Register snapshot
`app.exe --snapshot out.json` runs the init sequence (Mcu, Port, Gpt, Spi, DMA), writes every modelled register, decoded with the same field tables the dashboard uses (`meta.c`), and exits.

### 8.5 The checker (`check_config.py`)
`check_config.py --variant <set> [--arxml …] [--image …] [--snapshot …] [--reveal]`. Each rule derives the expected value from the datasheets and reads the actual value from each source given.

| Area | Rule | Datasheet |
|---|---|---|
| Frame | CPOL, CPHA, bit order and frame size per slave | slave §4 |
| Timing | Real SCLK (from the prescalers) ≤ slave maximum | slave §3, MCU §2 |
| Timing | Real CS lead, trail and idle ≥ slave minimums | slave §3, MCU §2 |
| Wiring | Each device on the CS line the board connects it to | Board |
| Wiring | CS held across every multi-byte EEPROM job | LEE25 §4 |
| Pins | SCLK, MOSI, CS in their ALT output functions; MISO in its input function | MCU §3 |
| Pins | `IMCR` / `PISEL` selects the MISO pin | MCU §3 |
| Clock | Frequency behind `SpiLabClockRef` = the MCU's real peripheral clock | MCU §1 |
| SBC | CRC on or off and polynomial as the variant requires | LSBC §4 |
| SBC | Watchdog trigger period (Gpt configuration) inside the window | LSBC §6, Requirements |
| Interrupts | Every used source enabled and routed (`INTC_PSR` / `SRC.SRE`, `SRPN`) | MCU §5 |
| DMA | `DMAMUX` / `SRC.TOS` and request numbers match; descriptors use global addresses | MCU §4 |
| Load | Estimated bus load and CPU load within budget (§9.2) | Requirements |
| Image | ELF and HEX contents identical (else: stale HEX) | — |

**Output.** Each finding is an error or a warning and shows the three sources side by side, for example:

```
SBC-B §4.2  SPI mode 0 (CPOL=0, CPHA=0)
  ARXML      SpiDataShiftEdge = LEADING            → CPHA=0  ok
  config.hex 0x00FC0024: 00                         → CPHA=0  ok
  CTAR0      0x38000000 → CPHA bit = 1              → CPHA=1  MISMATCH: driver wrote the wrong bit
```

By default a finding names the rule, the datasheet section and the disagreeing source, **not the correct value**. `--reveal` adds the expected values. The exit code is non-zero when any error is found.

## 9. Bus load, timing budget and the event stream

### 9.1 Requirements sheet
Generated per variant set:

| Traffic | Period | Deadline |
|---|---|---|
| SBC watchdog trigger | middle of the SBC window | must land inside the window |
| SBC status poll | 10 ms | 2 ms |
| EEPROM event log, 32 bytes | 100 ms | tWC + 5 ms |
| Budgets | SPI bus load ≤ 60 % (10 ms window); SPI ISR CPU load ≤ 5 % | |

### 9.2 Measurements (`load.c`)
- **Bus load:** CS-active time plus the enforced idle gaps, per CS and in total, over sliding windows of 10 ms and 100 ms.
- **Job latency:** from the `Spi_AsyncTransmit` (or `Spi_SyncTransmit`) call to the job's end, min / average / max per job, plus the time a sequence waited for the unit.
- **CPU load:** virtual time spent inside SPI and DMA ISRs, per window.
- **Static estimate** (checker): frame time = lead + bits / SCLK + trail + idle, summed over each traffic item per period, against the budget. A measured load far above the estimate points at queueing or retries.

### 9.3 New events

| Event | Fields |
|---|---|
| `spi` | `t, unit, cs, bits, cpol, cpha, lsb, tLeadNs, halfPeriodNs, tTrailNs, cont, mosi, miso, slaveRx, slaveTx` |
| `dma` | `t, ch, kind ('start', 'major', 'error'), saddr, daddr, count` |
| `job` | `t, job, seq, result, latencyNs` |
| `load` | `t, windowNs, busPct (per cs and total), isrPct` |
| `reset` | `t, source, text` |

## 10. Application

`app/Comms.c` runs the requirements sheet's traffic from the existing cyclic schedule: it reads the SBC `DEV_ID` at start-up and stops with an error event if it is wrong, sets the SBC to NORMAL, triggers the watchdog, polls the SBC status, and appends a 32-byte record to the EEPROM for each door-lock event (from sub-project 1's `DoorLock.c`), with `WREN`, `WRITE` and `RDSR` polling of `WIP`. The same `app/` source builds for both flavours and all three transfer modes.

## 11. Exercise path

| Step | Learner implements | Tests unlocked | Milestone |
|---|---|---|---|
| 1 | Read the datasheets; configure SPI pins and input mux in the ARXML | Port pin checks | 1 |
| 2 | `Spi_Init` / `Spi_DeInit`: module enable, clock and frame attributes from the configuration | `test_spi` init | 1 |
| 3 | `Spi_SyncTransmit` of one frame: read the SBC `DEV_ID` | sync, one channel | 1 |
| 4 | Channels, jobs and sequences; IB and EB; CS held across a job | jobs, sequences | 1 |
| 5 | Async transmit in polling mode with `Spi_MainFunction_Handling` | async polling | 1 |
| 6 | Run the checker until clean; repeat with `--seed` | checker | 2 |
| 7 | Interrupt mode, one interrupt per queue (EOQ) | async interrupt | 3 |
| 8 | DMA mode | DMA | 3 |
| 9 | `app/Comms.c` within the load budget | app, load | 3 |
| 10 | Scenarios 1–21 | scenarios | 4 |

## 12. Scenarios

### 12.1 Format
`scenarios/NN_<name>.json`: `title`, `variant` (a fixed set), `symptom` (what the learner is told), `faults` (one or more of `arxml` {path, value}, `driver` {file, find, replace} applied to a copy of the reference driver, `app` {file, find, replace}, `board` {pull, wiring}, `device` {powered}, `build` {staleHexFrom}), `answer` (accepted tokens, such as `CTAR0.CPHA` or `SpiDataShiftEdge`), `hints` (three levels), `explanation`.

### 12.2 Commands
`build.py --scenario 04` builds the scenario into `build/scenario/04/` and starts the dashboard. `--hint` shows the next hint. `--answer <token>` checks a diagnosis by normalised token match. `--give-up` shows the answer. The explanation is shown after a correct answer or `--give-up`.

### 12.3 The scenarios

| # | Symptom | Planted fault | Best caught by |
|---|---|---|---|
| 1 | SBC `DEV_ID` reads as a bit-shifted value | CPHA does not match the SBC | Analyzer, checker |
| 2 | EEPROM always returns `0xFF` | EEPROM job uses the wrong CS (on a board with a MISO pull-up) | Board schematic |
| 3 | Every read returns `0x00` | MISO input mux not set | Register snapshot |
| 4 | Random bit errors, SBC sets `SPIERR` | SCLK above the SBC maximum | Checker timing rule |
| 5 | Every second SBC frame ignored | CS idle time too short | Analyzer cursors |
| 6 | EEPROM write lost, no error | `WREN` missing from the sequence | Analyzer decode |
| 7 | EEPROM write aborted | CONT not set: CS rises between bytes | Analyzer |
| 8 | Async job pending forever | Polling mode, no `Spi_MainFunction_Handling` | Job result, code |
| 9 | ECU reset by SBC watchdog | Trigger period outside the window (wrong Gpt clock) | Checker, Gpt |
| 10 | Checker: ELF ≠ HEX | HEX left from the previous variant | Image check |
| 11 | ARXML and image correct, SBC misbehaves | Driver writes CPHA to the wrong bit | Register snapshot only |
| 12 | App reads nonsense from the SBC | App ignores the one-frame-late reply | Analyzer, LSBC §4 |
| 13 | Load 95 %, then watchdog reset | Baud prescaler 4× too large | Load panel, checker |
| 14 | Bus load fine, CPU load 30 % | Interrupt per frame instead of EOQ | Load panel |
| 15 | Watchdog trigger late now and then | Long non-interruptible EEPROM sequence blocks the SBC job | Latency table |
| 16 | Same byte sent repeatedly | DMA source offset 0 | Analyzer, DMA registers |
| 17 | DSPI frames on wrong CS or wrong length | DMA writes 8-bit data into 32-bit `PUSHR` | Analyzer, TCD |
| 18 | Job never finishes, nothing moves | `DMAMUX` / `SRC.TOS` not routed | Register snapshot |
| 19 | DMA bus error | Buffer given by its CPU-local address | `dma` error event |
| 20 | Last bytes of each job missing | Job end taken from TX-DMA done, not the last RX frame | Analyzer vs RX buffer |
| 21 | RX overflow, lost bytes | Long Gpt ISR delays the SPI ISR beyond the FIFO depth | Load panel, `SR.RFOF` |

## 13. Dashboard

The existing page gains an **SPI tab**:
- **Logic analyzer** on a `<canvas>`: CS lines, SCLK, MOSI, MISO, redrawn from `spi` events; zoom and pan; decoded words under MOSI and MISO with a protocol layer per slave (LSBC: R/W, address, data, CRC valid; LEE25: command names and addresses); two cursors with Δt; timing violations marked in red; triggers on a CS line, a DMA error or an SBC status error bit.
- **Load panel:** stacked bus-load graph per CS with the budget line; latency table per job, red on a missed deadline; CPU load per transfer mode.
- **Datasheets:** links to the five pages of the current variant set.
- `dashboard.mjs --app` opens the page in an Edge or Chrome app window (`--app=http://127.0.0.1:<port>`), with a fallback to the default browser.

## 14. Testing

- **Wire:** all 16 master/slave mode pairs, bit order, frame lengths, CONT, missing CS, MISO pull and floating, each timing violation; identical results for identical seeds.
- **Devices:** LEE25 command set, `WEL`, `WIP` busy, page wrap, block protection, aborted commands; LSBC one-frame-late reply, CRC, frame length, idle time, watchdog window, fail limit and reset.
- **Peripherals:** DSPI and QSPI registers, FIFOs and flags, baud and CS-delay formulas, interrupt and DMA request routing; eDMA and AURIX DMA transfers, offsets, sizes, major-loop interrupt, local-versus-global address error.
- **Interrupts:** priority order of dispatch, equal priority in source order, no nesting.
- **Spi driver:** the AUTOSAR behaviour listed in §7, in both flavours and all three transfer modes; reference driver passes all; step-gated as in sub-project 1.
- **Variants:** every shipped set and 50 fixed seeds produce a solvable set whose reference configuration passes the checker.
- **Image:** ELF32 and Intel HEX readers in both byte orders; layout file matches the `_Static_assert`s; stale HEX detected.
- **Checker:** a passing and a failing fixture per rule and per source.
- **Load:** measured load and latency for known traffic match hand-computed values.
- **Scenarios:** each shows its symptom with the fault and runs clean (checker and run) with the fault removed; each answer key accepts its documented tokens.

## 15. Milestones

Each milestone is usable on its own and gets its own section in the implementation plan.

1. **Wire, peripherals and devices.** `spi_wire.c`, DSPI and QSPI models, LEE25, LSBC, Spi driver in sync and async-polling modes, exercise steps 1–5, tests. Variants exist as JSON with fixed values.
2. **Datasheets and checker.** `datasheet.py`, `variants.py` with random sets, `image.py`, snapshot, `check_config.py`, exercise step 6.
3. **Interrupts, DMA, load and analyzer.** Priority dispatch, interrupt mode, eDMA/DMAMUX and AURIX DMA, lab DMA RAM, `load.c`, the SPI dashboard tab, `app/Comms.c`, exercise steps 7–9.
4. **Scenarios.** Format, commands, the 21 scenarios and their tests.

## 16. Simplifications (listed in the README)
- One SPI unit per flavour, master mode only, two chip selects.
- A frame is one step in virtual time; nothing happens inside a frame.
- No data cache: DMA always sees what the CPU wrote. The MCAL Debugging Guide covers cache coherency in text.
- No DMA scatter-gather or linked descriptors.
- Timing violations flip seeded bits rather than modelling analogue edges.
- AURIX QSPI fields marked *lab layout* simplify the real move-counter and time-quantum scheme.

## 17. Out of scope
- CAN, I2C and MSC: later sub-projects, each with its own design.
- SPI slave mode, dual or quad SPI, more than one SPI unit.
- Interrupt nesting, data cache, memory protection.
- Adc, Pwm, Wdg and Fls (sub-project 3).
