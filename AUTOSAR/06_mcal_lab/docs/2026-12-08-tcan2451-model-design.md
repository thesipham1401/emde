# Real-board track, R1: TCAN2451-Q1 chip model — design

Date: 2026-12-08. Branch: `feat/mcal-lab`. Source: TI datasheet SLLSFO8C (TCAN245x-Q1, rev. November 2025), `D:\Embedded\datasheet\SBC\tcan2451-q1.pdf`. Section numbers (§) below are that datasheet's.

## The real-board track

The SPI lab moves from its invented chips (LSBC system basis chip, LEE25 EEPROM) to real parts read from real datasheets:

- MCU: AURIX TC36x and TC33x (Infineon datasheets), real QSPI pins and ALT codes. The SPC58 flavour keeps steps 1–7; the SPI steps 8–12 become AURIX-only.
- SPI bus: one TCAN2451-Q1 SBC and three L9966 FlexInput ICs. Two L9966 share one CS line (chip address 10/11 from CTRL_CFG), the third has its own. No EEPROM.
- Wake: a partner ECU with an NXP TJA1463 transceiver sends the ISO 11898-2 wake-up pattern on CAN; the sleeping TCAN2451 wakes and powers the MCU.
- Chip models cover a driver-focused subset: everything SPI-visible is exact, a few functions behave, other registers are plain storage.
- The learner configures from the real PDFs. The lab still generates the Board and Requirements pages, and `--seed` draws the board (pins among the real options, CS assignment, the shared-CS pair, CTRL_CFG levels, clock).

Sub-projects, each with its own spec, plan and review:

| # | Sub-project | Delivers |
|---|---|---|
| R1 | TCAN2451 model (this spec) | the chip, tested on its own |
| R2 | L9966 model | 32-bit frames, parity, chip address, check byte, burst; several chips per CS line |
| R3 | Real board and switch-over | TC36x/TC33x variants, random boards, more CS lines, Board/Requirements pages linking the PDFs, steps 8–12 rewritten, LSBC/LEE25 retired |
| R4 | CAN wake path | minimal CAN bus (wake-up pattern only), TJA1463 partner node, MCU power-off and reboot, a wake exercise step |
| R5 | Checker (former M2b) | configuration image and `check_config.py` for the real board |

Approach: build beside, then switch. R1 and R2 add the new chips next to LSBC/LEE25 without changing anything a learner sees; R3 switches over in one milestone. The lab stays green throughout.

## R1 scope

A simulated TCAN2451-Q1 on the existing SPI wire, tested by its own C suite. No change to the bench files, board, exercise steps, generator, datasheet pages or dashboard.

Out of scope for R1: fail-safe mode, the Q&A watchdog, selective wake (WUF, SW_* registers), high-side switches and PWM, WAKE/ID pins, regulators and their faults, CAN data, the LIMP and GFO pins, customer EEPROM, nINT/nRST wiring to MCU pins (R3), MCU reboot after wake (R4).

## Behaviour

### SPI (§8.3.9, §9.1.3–§9.1.5)

- Frame: first byte = ADDRESS[6:0] then R/W (1 = write), MSB first.
  - One-byte mode (SPI_CONFIG.BYTE_CNT = 0): 16 bits = command byte + one data byte.
  - Two-byte mode (BYTE_CNT = 1): 24 bits = command byte + data for address and address + 1.
  - CRC mode (CRC_CNTL.CRC_EN = 1, one-byte mode only): 24 bits = command byte + data byte (00h filler on a read) + CRC byte.
- SDO: INT_GLOBAL (50h) during the command byte; then the read data, or on a write the register's previous content (two-byte: both previous bytes). In CRC mode the last byte is the CRC of INT_GLOBAL and the data byte.
- CRC (§8.3.9.1, Tables 8-5/8-6): 8-bit, init FFh, no reflection, final XOR FFh. Polynomial 2Fh (CRC8H2F, check DFh) by default, 1Dh (SAE J1850, check 4Bh) with CRC_POLY_SET.POLY_8_SET = 1. Computed over the command byte and the data byte (filler on a read).
- Errors:
  - A CS window whose bit count is not exactly the frame length for the current configuration: frame ignored, INT_3.SPIERR set (§8.3.9.4).
  - A CRC mismatch: frame ignored, INT_3.CRCERR set.
  - CRC_EN set while BYTE_CNT = 1, or BYTE_CNT set while CRC_EN = 1: the SPI stops answering (frames ignored, SDO not driven) until the chip is reset (§8.3.9.1 note).
- SPI mode: SPI_CONFIG.SPI_MODE 0–3 (CPOL, CPHA); mode 0 after reset. A new mode or byte count applies from the next CS window.
- Timing limits (§6.9): SCLK ≤ 4 MHz in one-byte mode, ≤ 2 MHz in two-byte mode; nCS setup (tnCSS) ≥ 100 ns; nCS hold (tnCSH) ≥ 100 ns; nCS disable (tnCSD) ≥ 50 ns.
- Model assumption (datasheet silent): a frame that breaks a timing limit is ignored and sets INT_3.SPIERR, as the LSBC model does.

### Registers

Behaviour:

| Address | Register | Modelled |
|---|---|---|
| 00h–07h | DEVICE_ID | 43h 32h 34h 35h 31h ("C2451"), 05h–07h read 00h |
| 08h | REV_ID | 20h |
| 09h | SPI_CONFIG | BYTE_CNT, SPI_MODE (SDI_POL stored only) |
| 0Ah | CRC_CNTL | CRC_EN |
| 0Bh | CRC_POLY_SET | POLY_8_SET |
| 0Ch | SBC_CONFIG | SBC_MODE_SEL[3:2]: 00 Sleep, 01 Standby, 10 Normal; other fields stored |
| 0Dh | VREG_CONFIG1 | VCC1_CFG: 10b = VCC1 off in Sleep, 01b = on in Sleep |
| 0Fh | Scratch_Pad_SPI | read/write |
| 13h | WD_CONFIG_1 | WD_CONFIG (disabled/timeout/window; Q&A treated as disabled), WD_PRE, WD_SLP_EN stored, WD_STBY_TYPE, WD_LW_SEL |
| 14h | WD_CONFIG_2 | WD_TIMER, WD_ERR_CNT (read-only), WD_STBY_DIS |
| 15h | WD_INPUT_TRIG | write FFh = trigger |
| 16h | WD_RST_PULSE | WD_ERR_CNT_SET, RSRT_CNTR (W1C) |
| 50h | INT_GLOBAL | OR of the INT groups (read-only) |
| 51h | INT_1 | WD, CANINT_1, LWU (W1C) |
| 52h | INT_2 | PWRON (set at power-up), SMS (W1C) |
| 53h | INT_3 | SPIERR, CRCERR, RSRT_CNT (W1C) |
| 56h–58h | INT_EN_1..3 | mask the nINT output |

Every other address in Table 9-1 reads and writes as plain storage with its documented reset value. Undocumented addresses read 00h and ignore writes.

Mode register: §8.4 says the modes are selected in 8'h10[2:0], but §9.1.6 places SBC_MODE_SEL in SBC_CONFIG[3:2], and 10h is CAN_CNTRL_1 (transceiver control, §9.1.10). The model follows the register table; the README notes record the inconsistency.

### Modes (§8.4)

- Power-up: Standby, INT_2.PWRON = 1, watchdog in its initial long window.
- Standby ↔ Normal through SBC_MODE_SEL.
- Sleep through SBC_MODE_SEL: refused while INT_1 holds a wake flag (CANINT_1 or LWU) (§8.4.6 note). Entered: watchdog off; if VCC1_CFG = 10b, VCC1 turns off and the chip calls `Vmcu_PowerOff("TCAN2451", ...)`.
- Restart: nRST low for 2 ms, then Standby. 2 ms is the typical tNRST_TOG and tRSTN_act with nRST_GFO_CNTL 29h[5] = 0 (§6.9); the model uses it for both entries and ignores 29h[5] and the VCC1 ramp time. Entered from a watchdog error past the limit, and from Sleep on a wake event.
- RSRT_CNTR counts entries to Restart; past its limit it sets INT_3.RSRT_CNT and the chip goes to Sleep (§8.4.4; fail-safe is out of scope).

### Watchdog (§8.3.13.8)

- Types: window (default) and timeout; disabled with WD_CONFIG = 00b, and in Standby with WD_STBY_DIS = 1. Q&A is out of scope and behaves as disabled.
- Period tWD = WD_TIMER × WD_PRE from Table 8-16 (ms), as printed (its WD_TIMER = 011b row and the 20240 ms entry look like misprints; reserved entries run as 256 ms). Window: closed for the first half of tWD, open for the second half; a trigger in the closed half is an error, no trigger by the end of tWD is an error. Timeout: no trigger within tWD is an error. The model uses nominal times (the ±10 %/±15 % oscillator tolerance is not simulated).
- Initial long window: after Restart (and at power-up) the first trigger must come within WD_LW_SEL (150/300/600/1000 ms, default 600 ms); then the configured watchdog starts.
- In Standby the type is timeout unless WD_STBY_TYPE = 1.
- Each error sets INT_1.WD and increments WD_ERR_CNT; each good trigger decrements it (not below 0). When WD_ERR_CNT exceeds WD_ERR_CNT_SET the chip enters Restart, calls `Vmcu_ExternalReset("TCAN2451", ...)` and clears the counter.
- Lock (§8.3.13.8.2.1): 13h, 14h, 16h lock on the first trigger or on entering Normal. Re-entering Standby from another mode allows one write to each. Writes to a locked register are ignored.

### Interrupts (§8.3.8, §9.1.63–)

- Flags are W1C. INT_GLOBAL bits are the OR of their groups.
- nINT is low while any flag enabled in INT_EN_1..3 is set (Standby and Normal only).

### Wake (R1 test hook)

`DevTcan_InjectWake(source)` with source CAN or LOCAL: in Sleep it sets INT_1.CANINT_1 or INT_1.LWU and goes through Restart to Standby. Ignored in other modes. R4 replaces the hook's caller with the CAN wake-up pattern.

## Simulator integration

- New: `vmcu/dev_tcan2451.c` and `vmcu/dev_tcan2451.h`.
  - `const SpiWire_Slave *DevTcan_Init(void)`: a `SpiWire_Slave` with select/rx/tx/nextEvent/processEvent. The chip keeps its slave struct in static storage and updates `cpol`, `cpha` and `sclkMaxHz` when SPI_CONFIG changes; the wire reads them at the start of each CS window.
  - Test access: `DevTcan_Reg(addr)`, `DevTcan_Mode()`, `DevTcan_Vcc1On()`, `DevTcan_Nint()`, `DevTcan_Crc8(poly, data, n)`, `DevTcan_InjectWake(source)`.
- `vmcu.h`/`vmcu.c`: `void Vmcu_PowerOff(const char *source, const char *text)` — logs, emits `{"type":"power","state":"off",...}`, ends the app run like `Vmcu_ExternalReset`, but is not counted as a reset.
- `tools/build.py`: registers the new suite like `test_dev_sbc.c`, in both flavours.
- `README.md`: the deviations list gets the model's assumptions (timing violation = SPIERR, nominal watchdog times, Q&A as disabled, Restart without fail-safe and restart-counter overflow to Sleep, Table 8-16 as printed) and the mode-register inconsistency.
- Unchanged: the LSBC and LEE25 models, the bench (`Vmcu_SetSpiBench`), the variant files, steps 8–12, the generator, datasheet pages, dashboard.

## Tests

`tests/test_dev_tcan2451.c`, frames clocked through `SpiWire_Transfer` with the chip attached directly to a CS line; each case names its datasheet section.

| Area | Cases |
|---|---|
| Frame | DEVICE_ID 00h–04h = "C2451"; reply starts with INT_GLOBAL; write returns the previous value; Scratch_Pad round trip; two-byte read and write of address and address + 1 |
| Frame errors | 15- and 17-bit windows ignored and set SPIERR; nothing written |
| CRC | check values DFh (2Fh) and 4Bh (1Dh); good-CRC write accepted; bad CRC sets CRCERR, nothing written; CRC with two-byte mode locks the SPI until reset |
| SPI modes | modes 0–3 after a SPI_CONFIG write; the previous mode no longer reads correctly |
| Timing | SCLK above 4 MHz (one-byte) and above 2 MHz (two-byte) sets SPIERR; short nCS setup, hold and disable drop the frame |
| Modes | power-up Standby with PWRON; Standby → Normal → Standby; Sleep with VCC1 off calls `Vmcu_PowerOff`; Sleep refused with a wake flag pending |
| Watchdog | initial long window; window: early trigger is an error, open-window trigger is good; timeout type; WD_PRE × WD_TIMER table; error counter up and down; limit → Restart and `Vmcu_ExternalReset`; RSRT_CNTR |
| Watchdog lock | locked after the first trigger and after Normal; one write after re-entering Standby |
| Interrupts | W1C; INT_GLOBAL as the OR; nINT with and without enables |
| Wake | `DevTcan_InjectWake` in Sleep → Restart → Standby with CANINT_1 or LWU; ignored outside Sleep |

## Done when

1. `tests/test_dev_tcan2451.c` passes in both flavours.
2. Existing results unchanged apart from the added cases: reference 280/280 (aurix) and 281/281 (spc58) plus the new cases; learner runs fail the same 69 tests as before.
3. Dashboard tests 21/21 in both flavours.
4. README notes list the assumptions and the mode-register inconsistency.
