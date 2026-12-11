/* aurix/meta.c - register names and bit fields for the dashboard */
#include "../vmcu.h"
#include "qspi.h"
#include "dma.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stddef.h>

static const char *const s_portRegs[] = { "OUT", "OMR", "IOCR0", "IOCR4", "IOCR8", "IOCR12", "IN" };
static const char *const s_stmRegs[] = { "TIM0", "CMP0", "CMP1", "CMCON", "ICR", "ISCR" };
static const char *const s_srcKinds[] = { "TX", "RX", "PT", "ERR" };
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
        if (r < 4u) sprintf(name, "STM%uSR%u", (unsigned)(r / 2u), (unsigned)(r % 2u));
        else if (r < 20u) sprintf(name, "QSPI%u%s", (unsigned)((r - 4u) / 4u), s_srcKinds[(r - 4u) % 4u]);
        else sprintf(name, "DMACH%u", (unsigned)(r - 20u));
        return 1;
    }
    b = (const volatile uint8_t *)&Vmcu_AurixDma;
    if (a >= b && a < b + sizeof Vmcu_AurixDma && ((size_t)(a - b) % 4u) == 0u) {
        static const char *const chRegs[] = { "SADR", "DADR", "ADICR", "CHCFGR", "CHCSR", "TSR" };
        size_t off = (size_t)(a - b);
        if (off < offsetof(Vmcu_DmaRegs, CH)) {
            strcpy(periph, "DMA");
            strcpy(name, off == 0u ? "ERRSR" : "CLRE");
        } else {
            size_t i = (off - offsetof(Vmcu_DmaRegs, CH)) / sizeof(Vmcu_DmaChRegs), r = ((off - offsetof(Vmcu_DmaRegs, CH)) % sizeof(Vmcu_DmaChRegs)) / 4u;
            sprintf(periph, "DMACH%u", (unsigned)i);
            strcpy(name, chRegs[r]);
        }
        return 1;
    }
    b = (const volatile uint8_t *)Vmcu_AurixQspi;
    if (a >= b && a < b + sizeof Vmcu_AurixQspi && ((size_t)(a - b) % 4u) == 0u) {
        static const char *const regs[] = { "GLOBALCON", "GLOBALCON1", "ECON0", "ECON1", "ECON2", "ECON3", "ECON4", "ECON5", "ECON6", "ECON7",
                                            "STATUS", "SSOC", "PISEL", "FLAGSCLEAR", "BACONENTRY", "DATAENTRY", "RXEXIT" };
        size_t m = (size_t)(a - b) / sizeof(Vmcu_QspiRegs), r = ((size_t)(a - b) % sizeof(Vmcu_QspiRegs)) / 4u;
        sprintf(periph, "QSPI%u", (unsigned)m);
        strcpy(name, regs[r]);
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

/* QSPI register fields: [name, shift, width]; one table for the dashboard's register list and the snapshot's decoding */
typedef struct { const char *reg; const char *name; unsigned shift, width; } FieldDef;
static const FieldDef s_qspiFields[] = {
    { "GLOBALCON", "TQ", 0, 8 }, { "GLOBALCON", "EN", 24, 1 }, { "GLOBALCON", "MS", 25, 2 },
    { "GLOBALCON1", "TXEN", 0, 1 }, { "GLOBALCON1", "RXEN", 1, 1 }, { "GLOBALCON1", "PT1EN", 2, 1 }, { "GLOBALCON1", "ERREN", 3, 1 },
    { "ECON", "Q", 0, 6 }, { "ECON", "A", 6, 2 }, { "ECON", "B", 8, 2 }, { "ECON", "C", 10, 2 },
    { "ECON", "CPH", 12, 1 }, { "ECON", "CPOL", 13, 1 }, { "ECON", "BE", 15, 2 },
    { "STATUS", "ERRORFLAGS", 0, 9 }, { "STATUS", "TXF", 9, 1 }, { "STATUS", "RXF", 10, 1 }, { "STATUS", "PT1F", 11, 1 },
    { "STATUS", "RXFIFOLEVEL", 18, 3 }, { "STATUS", "TXFIFOLEVEL", 24, 3 },
    { "SSOC", "AOL", 0, 16 }, { "SSOC", "OEN", 16, 16 },
    { "PISEL", "MRIS", 0, 3 },
    { "BACONENTRY", "LAST", 0, 1 }, { "BACONENTRY", "IDLE", 4, 3 }, { "BACONENTRY", "LEAD", 10, 3 },
    { "BACONENTRY", "TRAIL", 16, 3 }, { "BACONENTRY", "MSB", 21, 1 }, { "BACONENTRY", "BYTE", 22, 1 },
    { "BACONENTRY", "DL", 23, 5 }, { "BACONENTRY", "CS", 28, 4 },
};

/* the dashboard form of a register's fields: ["Q",0,6],["A",6,2],... */
static void qspi_meta_fields(const char *regName, char *buf)
{
    size_t i, n = 0u;
    buf[0] = '\0';
    for (i = 0u; i < sizeof s_qspiFields / sizeof s_qspiFields[0]; i++) {
        const FieldDef *d = &s_qspiFields[i];
        if (strcmp(d->reg, regName) != 0) continue;
        n += (size_t)sprintf(buf + n, "%s[\"%s\",%u,%u]", n ? "," : "", d->name, d->shift, d->width);
    }
}

int Qspi_DecodeJson(const char *regName, uint32_t value, char *buf, unsigned size)
{
    size_t i, n = 0u;
    int any = 0;
    if (size < 3u) return 0;
    buf[n++] = '{';
    for (i = 0u; i < sizeof s_qspiFields / sizeof s_qspiFields[0]; i++) {
        const FieldDef *d = &s_qspiFields[i];
        uint32_t v;
        int w;
        if (strcmp(d->reg, regName) != 0) continue;
        v = (value >> d->shift) & (d->width >= 32u ? 0xFFFFFFFFu : ((1u << d->width) - 1u));
        w = snprintf(buf + n, size - n, "%s\"%s\":%lu", any ? "," : "", d->name, (unsigned long)v);
        if (w < 0 || (size_t)w >= size - n - 1u) return 0;
        n += (size_t)w;
        any = 1;
    }
    buf[n++] = '}';
    buf[n] = '\0';
    return any;
}

#define SRC_FIELDS "[\"SRPN\",0,8],[\"SRE\",10,1],[\"TOS\",11,2],[\"SRR\",24,1]"

static char s_buf[131072];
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
        reg(nm, SRC->STMSR[i / 2u][i % 2u], SRC_FIELDS);
    }
    for (i = 0u; i < 16u; i++) {
        char nm[16];
        sprintf(nm, "QSPI%u%s", i / 4u, s_srcKinds[i % 4u]);
        reg(nm, SRC->QSPISR[i / 4u][i % 4u], SRC_FIELDS);
    }
    for (i = 0u; i < VMCU_DMA_CHANNELS; i++) {
        char nm[16];
        sprintf(nm, "DMACH%u", i);
        reg(nm, SRC->DMACH[i], SRC_FIELDS);
    }
    end_list();
    put("]},{\"name\":\"SCU\",\"regs\":[");
    reg("OSCCON", SCU->OSCCON, "");
    reg("SYSPLLCON0", SCU->SYSPLLCON0, "[\"NDIV\",9,7],[\"PLLPWD\",16,1],[\"PDIV\",24,3]");
    reg("SYSPLLCON1", SCU->SYSPLLCON1, "[\"K2DIV\",0,3]");
    reg("SYSPLLSTAT", SCU->SYSPLLSTAT, "[\"PLOCK\",2,1]");
    reg("CCUCON0", SCU->CCUCON0, "[\"STMDIV\",0,4],[\"CLKSEL\",28,2]");
    end_list();
    for (k = 0u; k < VMCU_QSPI_MODULES; k++) {
        Vmcu_QspiRegs *q = QSPI(k);
        put("]},{\"name\":\"QSPI%u\",\"regs\":[", k);
        qspi_meta_fields("GLOBALCON", f);
        reg("GLOBALCON", q->GLOBALCON, f);
        qspi_meta_fields("GLOBALCON1", f);
        reg("GLOBALCON1", q->GLOBALCON1, f);
        qspi_meta_fields("ECON", f);
        for (i = 0u; i < 8u; i++) {
            char nm[16];
            sprintf(nm, "ECON%u", i);
            reg(nm, q->ECON[i], f);
        }
        qspi_meta_fields("STATUS", f);
        reg("STATUS", q->STATUS, f);
        qspi_meta_fields("SSOC", f);
        reg("SSOC", q->SSOC, f);
        qspi_meta_fields("PISEL", f);
        reg("PISEL", q->PISEL, f);
        qspi_meta_fields("BACONENTRY", f);
        reg("BACONENTRY", q->BACONENTRY, f);
        reg("DATAENTRY", q->DATAENTRY, "");
        reg("RXEXIT", q->RXEXIT, "");
        end_list();
    }
    put("]},{\"name\":\"DMA\",\"regs\":[");
    reg("ERRSR", DMA->ERRSR, "[\"SER\",0,1],[\"DER\",1,1],[\"ERRCH\",8,4]");
    reg("CLRE", 0u, "[\"SER\",0,1],[\"DER\",1,1]");
    end_list();
    for (k = 0u; k < VMCU_DMA_CHANNELS; k++) {
        Vmcu_DmaChRegs *c = &DMA->CH[k];
        put("]},{\"name\":\"DMACH%u\",\"regs\":[", k);
        reg("SADR", c->SADR, "");
        reg("DADR", c->DADR, "");
        reg("ADICR", c->ADICR, "[\"SMF\",0,3],[\"INCS\",3,1],[\"DMF\",4,3],[\"INCD\",7,1],[\"CBLS\",8,4],[\"CBLD\",12,4],"
                               "[\"SCBE\",20,1],[\"DCBE\",21,1],[\"INTCT\",26,2]");
        reg("CHCFGR", c->CHCFGR, "[\"TREL\",0,14],[\"BLKM\",16,3],[\"RROAT\",19,1],[\"CHDW\",21,3]");
        reg("CHCSR", c->CHCSR, "[\"TCOUNT\",0,14],[\"ICH\",18,1],[\"CICH\",26,1],[\"SCH\",31,1]");
        reg("TSR", c->TSR, "[\"HTRE\",1,1],[\"ECH\",16,1],[\"DCH\",17,1]");
        end_list();
    }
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
    put("],\"irqs\":[\"STM0_SR0\",\"STM0_SR1\",\"STM1_SR0\",\"STM1_SR1\",\"QSPI0_TX\",\"QSPI0_RX\",\"QSPI0_PT\",\"QSPI0_ERR\",\"QSPI1_TX\",\"QSPI1_RX\",\"QSPI1_PT\",\"QSPI1_ERR\",\"QSPI2_TX\",\"QSPI2_RX\",\"QSPI2_PT\",\"QSPI2_ERR\",\"QSPI3_TX\",\"QSPI3_RX\",\"QSPI3_PT\",\"QSPI3_ERR\"],\"sysHz\":%lu,\"timerHz\":%lu}",
        (unsigned long)VmcuF_SysClockHz(), (unsigned long)VmcuF_TimerClockHz());
    Vmcu_Emitf("%s", s_buf);
}
