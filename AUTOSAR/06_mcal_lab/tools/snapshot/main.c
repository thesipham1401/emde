/* snapshot/main.c - the register snapshot (R5-1): what the drivers wrote into the QSPI unit and what the SPI wire measured.
 * AURIX only. Linked with the same drivers (mcal/reference or mcal/src), the generated configuration and the board of the
 * variant set as the tests and the app (tools/build.py snapshot). It runs
 *     Mcu_Init, Mcu_InitClock, Port_Init, Spi_Init(&Spi_Config), then Spi_SyncTransmit once per sequence, twice round
 * (the second round gives the wire a second window on each line, so the idle time between windows can be measured;
 * what the chips answer does not matter), then Spi_SetAsyncMode(SPI_INTERRUPT_MODE) (as the Comms app does: the SRC routing
 * of the driver, in DMA mode too, is then in the snapshot), and writes the JSON to the file named by --out (default snapshot.json).
 * Usage: snapshot --variant NAME --build ref|learner [--out FILE]
 *
 * JSON format ("format": 1), one object:
 *   "format"    1
 *   "variant"   variant set name, e.g. "aurix-1" or "seed:6:aurix"
 *   "build"     "ref" or "learner"
 *   "module"    n of the QSPIn the driver configured (Spi_Config.Module), as given, not clamped
 *   "moduleOk"  1 if "module" is a QSPI the chip has (0..3); the registers of "regs" are those of "module" and are
 *               left out (null) when it is 0
 *   "benchModule"     the QSPI module the board's SPI chips are wired to; the driver must pick it
 *   "benchMisoSelect" the PISEL.MRIS value that selects the board's MISO pin; "regs.PISEL" must show it
 *               (a driver on the wrong module or MISO select sees no frames: every "lines" entry has frame null)
 *   "fQspiHz"   module clock of the bench in Hz (0 = the system clock was used)
 *   "sequences" [ {"id":n, "result":Std_ReturnType of Spi_SyncTransmit}, ... ] (both rounds: the second one wins)
 *   "asyncMode" "interrupt" if Spi_SetAsyncMode(SPI_INTERRUPT_MODE) returned E_OK, else "failed"
 *   "asyncModeResult"  the Std_ReturnType Spi_SetAsyncMode returned
 *   "regs"      the configured module's registers (null if moduleOk is 0), each {"raw":n, "fields":{"NAME":n,...}} (the field tables of vmcu/aurix/meta.c):
 *               "GLOBALCON", "GLOBALCON1", "PISEL", "SSOC", "ECON0" .. "ECON7". Read after Spi_SetAsyncMode: GLOBALCON1 shows the
 *               request enables TXEN and RXEN of the mode
 *   "src"       the service request nodes after Spi_SetAsyncMode, each {"raw":n, "fields":{"SRPN":n,"SRE":n,"TOS":n,"SRR":n}}:
 *               "QSPI0TX", "QSPI0RX", "QSPI0PT", "QSPI0ERR" .. "QSPI3ERR" and "DMACH0" .. "DMACH15" (names as vmcu/aurix/meta.c)
 *   "lines"     one entry per CS line 0..15 on which a BACONENTRY was written or a frame was seen, in line order.
 *               Only the bench's module is on the wire, so lines of another module have bacon null and frame null.
 *               CS 8..15 share the registers ECON[cs & 7] (line 12 uses ECON4).
 *       "cs"        the line
 *       "bacon"     last BACONENTRY written with BACON.CS = cs: {"raw":n, "fields":{...}}, or null if none was written
 *       "frame"     the last frame the wire carried on the line, or null if none (a driver that never transmits on it):
 *           "csInFunction" 1 if the CS pin was in its SPI function (the unit drove CS). 0: CS came from a GPIO; the
 *                        window never closes and "leadNs", "trailNs" and "idleNs" are null = NOT MEASURED (not a pass)
 *           "sclkHz"     SCLK from the half period, rounded to whole ns (0: SCLK pin not in its SPI function); the half
 *                        period is rounded to the nearest ns, so compare with a tolerance of one ns of half period
 *           "leadNs"     CS fall to first edge of the last window opened; the time the unit applied (BACON.LEAD), not a
 *                        timestamp taken on the wire
 *           "trailNs"    last edge to CS rise of the last window closed (same remark); null until a window has closed
 *           "idleNs"     shortest CS-high time between two windows on this line since reset, or null if the line saw
 *                        only one window. It includes the traffic of the other lines in between (the unit serves one
 *                        line at a time), so compare it only with a chip's minimum, never with BACON.IDLE
 *           "cpol","cpha"  master format, SPI numbering (CPHA 0 = sample on the leading edge)
 *           "lsbFirst"   0 = MSB first, 1 = LSB first
 *           "bits"       width of the last frame
 *           "windowBits" bits clocked in the last window
 *           "windows"    windows seen on the line since reset
 */
#include "Mcu.h"
#include "Port.h"
#include "Spi.h"
#include "Mcu_Cfg.h"
#include "Port_Cfg.h"
#include "Spi_Cfg.h"
#include "Board_Cfg.h"
#include "Bench_Cfg.h"
#include "vmcu.h"
#include "aurix/qspi.h"
#include <stdio.h>
#include <string.h>

static void src_json(FILE *f, const char *name, uint32_t v)
{
    fprintf(f, "    \"%s\": {\"raw\": %lu, \"fields\": {\"SRPN\": %lu, \"SRE\": %lu, \"TOS\": %lu, \"SRR\": %lu}}", name, (unsigned long)v,
            (unsigned long)(v & SRC_SRPN_MASK), (unsigned long)((v & SRC_SRE) ? 1u : 0u),
            (unsigned long)((v >> SRC_TOS_SHIFT) & SRC_TOS_MASK), (unsigned long)((v & SRC_SRR) ? 1u : 0u));
}

static void reg_json(FILE *f, const char *name, const char *table, uint32_t v)
{
    char fields[1024];
    if (!Qspi_DecodeJson(table, v, fields, sizeof fields)) strcpy(fields, "{}");
    fprintf(f, "    \"%s\": {\"raw\": %lu, \"fields\": %s}", name, (unsigned long)v, fields);
}

int main(int argc, char **argv)
{
    const char *out = "snapshot.json", *variant = BENCH_VARIANT, *build = "learner";
    char a0[] = "snapshot";
    char *vargv[1];
    FILE *f;
    Vmcu_QspiRegs *q;
    uint8_t round, cs, n, mod, modOk;
    uint16_t seq;
    Std_ReturnType result[64];
    uint32_t polls;
    Std_ReturnType asyncResult;
    int i, firstLine = 1;

    for (i = 1; i + 1 < argc; i += 2) {
        if (strcmp(argv[i], "--out") == 0) out = argv[i + 1];
        else if (strcmp(argv[i], "--variant") == 0) variant = argv[i + 1];
        else if (strcmp(argv[i], "--build") == 0) build = argv[i + 1];
    }
    memset(result, 0, sizeof result);
    vargv[0] = a0;
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_SetSpiBench(BENCH_CONFIG);
    Vmcu_Start(1, vargv);
    Port_Lab_Reset();
    Mcu_Lab_Reset();
    Spi_Lab_Reset();

    Mcu_Init(&Mcu_Config);
    (void)Mcu_InitClock(McuConf_McuClockSettingConfig_Main);
    for (polls = 0u; Mcu_GetPllStatus() == MCU_PLL_UNLOCKED && polls < 100000u; polls++) { }
    if (Mcu_GetPllStatus() != MCU_PLL_UNLOCKED) (void)Mcu_DistributePllClock();
    Port_Init(&Port_Config);
    Spi_Init(&Spi_Config);
    for (round = 0u; round < 2u; round++) {
        for (seq = 0u; seq < Spi_Config.SequenceCount && seq < 64u; seq++) {
            result[seq] = Spi_SyncTransmit((Spi_SequenceType)seq);
        }
    }
    asyncResult = Spi_SetAsyncMode(SPI_INTERRUPT_MODE);
    Vmcu_RunFor(10000u);

    mod = Spi_Config.Module;
    modOk = mod < VMCU_QSPI_MODULES;
    q = modOk ? QSPI(mod) : NULL;
    f = fopen(out, "wb");
    if (f == NULL) { fprintf(stderr, "snapshot: cannot write %s\n", out); return 2; }
    fprintf(f, "{\n  \"format\": 1,\n  \"variant\": \"%s\",\n  \"build\": \"%s\",\n  \"module\": %u,\n  \"moduleOk\": %u,\n"
            "  \"benchModule\": %u,\n  \"benchMisoSelect\": %u,\n  \"fQspiHz\": %lu,\n"
            "  \"asyncMode\": \"%s\",\n  \"asyncModeResult\": %d,\n",
            variant, build, (unsigned)mod, (unsigned)modOk, (unsigned)BENCH_CONFIG->mcu.module,
            (unsigned)BENCH_CONFIG->mcu.misoSelect, (unsigned long)BENCH_CONFIG->mcu.clockHz,
            asyncResult == E_OK ? "interrupt" : "failed", (int)asyncResult);
    fprintf(f, "  \"sequences\": [");
    for (seq = 0u; seq < Spi_Config.SequenceCount && seq < 64u; seq++)
        fprintf(f, "%s{\"id\": %u, \"result\": %d}", seq ? ", " : "", (unsigned)seq, (int)result[seq]);
    fprintf(f, "],\n  \"regs\": ");
    if (q != NULL) {
        fprintf(f, "{\n");
        reg_json(f, "GLOBALCON", "GLOBALCON", q->GLOBALCON); fprintf(f, ",\n");
        reg_json(f, "GLOBALCON1", "GLOBALCON1", q->GLOBALCON1); fprintf(f, ",\n");
        reg_json(f, "PISEL", "PISEL", q->PISEL); fprintf(f, ",\n");
        reg_json(f, "SSOC", "SSOC", q->SSOC); fprintf(f, ",\n");
        for (n = 0u; n < 8u; n++) {
            char nm[8];
            sprintf(nm, "ECON%u", (unsigned)n);
            reg_json(f, nm, "ECON", q->ECON[n]);
            fprintf(f, n < 7u ? ",\n" : "\n");
        }
        fprintf(f, "  }");
    } else {
        fprintf(f, "null");
    }
    fprintf(f, ",\n  \"src\": {\n");
    {
        static const char *const kinds[] = { "TX", "RX", "PT", "ERR" };
        uint8_t m, k, c;
        for (m = 0u; m < VMCU_QSPI_MODULES; m++) {
            for (k = 0u; k < 4u; k++) {
                char nm[16];
                sprintf(nm, "QSPI%u%s", (unsigned)m, kinds[k]);
                src_json(f, nm, SRC->QSPISR[m][k]);
                fprintf(f, ",\n");
            }
        }
        for (c = 0u; c < VMCU_DMA_CHANNELS; c++) {
            char nm[16];
            sprintf(nm, "DMACH%u", (unsigned)c);
            src_json(f, nm, SRC->DMACH[c]);
            fprintf(f, c + 1u < VMCU_DMA_CHANNELS ? ",\n" : "\n");
        }
    }
    fprintf(f, "  },\n  \"lines\": [");
    for (cs = 0u; cs < VMCU_SPI_CS_LINES; cs++) {
        uint32_t bacon = 0u;
        int hasBacon = Qspi_LastBacon(cs, &bacon);
        Vmcu_SpiFrameInfo fi;
        int hasFrame = Vmcu_SpiLastFrame(cs, &fi);
        if (!hasBacon && !hasFrame) continue;
        fprintf(f, "%s\n    {\"cs\": %u,\n     \"bacon\": ", firstLine ? "" : ",", (unsigned)cs);
        firstLine = 0;
        if (hasBacon) {
            char fields[1024];
            (void)Qspi_DecodeJson("BACONENTRY", bacon, fields, sizeof fields);
            fprintf(f, "{\"raw\": %lu, \"fields\": %s}", (unsigned long)bacon, fields);
        } else {
            fprintf(f, "null");
        }
        fprintf(f, ",\n     \"frame\": ");
        if (hasFrame) {
            fprintf(f, "{\"csInFunction\": %u, \"sclkHz\": %lu, \"leadNs\": ", (unsigned)fi.csInFunction, (unsigned long)fi.sclkHz);
            if (fi.csInFunction) fprintf(f, "%lu", (unsigned long)fi.leadNs); else fprintf(f, "null");
            fprintf(f, ", \"trailNs\": ");
            if (fi.csInFunction && fi.trailValid) fprintf(f, "%lu", (unsigned long)fi.trailNs); else fprintf(f, "null");
            fprintf(f, ", \"idleNs\": ");
            if (fi.csInFunction && fi.idleValid) fprintf(f, "%lu", (unsigned long)fi.idleNs); else fprintf(f, "null");
            fprintf(f, ", \"cpol\": %u, \"cpha\": %u, \"lsbFirst\": %u, \"bits\": %lu, \"windowBits\": %lu, \"windows\": %lu}",
                    (unsigned)fi.cpol, (unsigned)fi.cpha, (unsigned)fi.lsbFirst, (unsigned long)fi.bits,
                    (unsigned long)fi.windowBits, (unsigned long)fi.windows);
        } else {
            fprintf(f, "null");
        }
        fprintf(f, "}");
    }
    fprintf(f, "\n  ]\n}\n");
    fclose(f);
    (void)Vmcu_Finish();
    return 0;
}
