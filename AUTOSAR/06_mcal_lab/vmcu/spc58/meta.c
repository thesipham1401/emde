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
