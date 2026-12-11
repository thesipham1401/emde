/* aurix/dma.c - the lab DMA RAM and the 16-channel DMA model.
 * A request (a hardware request routed by an SRC node with TOS = 1, or CHCSR.SCH) makes the channel do one move: BLKM + 1
 * transfers of 32 bits. A move takes no virtual time (lab). The DMA reaches the lab DMA RAM by its GLOBAL addresses and the
 * QSPI registers by their peripheral addresses; a QSPI register is read and written through the same handlers as a CPU
 * access (VmcuF_OnRead / VmcuF_OnWrite), so a DATAENTRY write pushes the TX FIFO and an RXEXIT read pops the RX FIFO.
 * Any other address, the local alias included, is a bus error. The TC3xx facts here are unverified against a user manual
 * (none is in the repo); register positions and the INTCT/BLKM encodings are lab layout. */
#include "dma.h"
#include <string.h>
#include <stddef.h>

Vmcu_DmaRegs Vmcu_AurixDma;

/* ---------------------------------------------------------------- lab DMA RAM */
#define MAX_BUFS     32u
#define NAME_MAX_LEN 31u

typedef struct { char name[NAME_MAX_LEN + 1u]; uint32_t offset, bytes; } DmaBuf;

static uint64_t s_ram[VMCU_DMA_RAM_SIZE / 8u];   /* 64-bit elements: 8-byte aligned */
static DmaBuf   s_bufs[MAX_BUFS];
static unsigned s_bufCount;
static uint32_t s_used;

void *Vmcu_DmaBuf(const char *name, uint32_t bytes)
{
    unsigned i;
    uint32_t size;
    DmaBuf *b;
    for (i = 0u; i < s_bufCount; i++) {
        if (strncmp(s_bufs[i].name, name, NAME_MAX_LEN) == 0) {
            if (bytes > s_bufs[i].bytes)
                Vmcu_Warn("Vmcu_DmaBuf(\"%s\"): %lu bytes asked, the block has %lu", name, (unsigned long)bytes, (unsigned long)s_bufs[i].bytes);
            return (uint8_t *)s_ram + s_bufs[i].offset;
        }
    }
    size = (bytes + 7u) & ~7u;
    if (size == 0u) size = 8u;
    if (s_bufCount >= MAX_BUFS || size > VMCU_DMA_RAM_SIZE - s_used) {
        Vmcu_Warn("Vmcu_DmaBuf(\"%s\", %lu): the lab DMA RAM (%u bytes) is full", name, (unsigned long)bytes, (unsigned)VMCU_DMA_RAM_SIZE);
        return NULL;
    }
    b = &s_bufs[s_bufCount++];
    strncpy(b->name, name, NAME_MAX_LEN);
    b->name[NAME_MAX_LEN] = '\0';
    b->offset = s_used;
    b->bytes = size;
    s_used += size;
    return (uint8_t *)s_ram + b->offset;
}

uint32_t Vmcu_Addr(const volatile void *p)
{
    const volatile uint8_t *a = (const volatile uint8_t *)p;
    const volatile uint8_t *ram = (const volatile uint8_t *)s_ram, *q = (const volatile uint8_t *)Vmcu_AurixQspi;
    if (a >= ram && a < ram + VMCU_DMA_RAM_SIZE) return VMCU_DMA_RAM_LOCAL + (uint32_t)(a - ram);
    if (a >= q && a < q + sizeof Vmcu_AurixQspi) {
        size_t off = (size_t)(a - q);
        return VMCU_QSPI_BASE((uint32_t)(off / sizeof(Vmcu_QspiRegs))) + (uint32_t)(off % sizeof(Vmcu_QspiRegs));
    }
    return 0u;
}

/* ---------------------------------------------------------------- address resolution (the DMA's view) */
/* the host location of the 32-bit word at DMA address a: a QSPI register (*reg) or a lab RAM word (*ram); 0 if a bus error */
static int resolve(uint32_t a, volatile uint32_t **reg, uint8_t **ram)
{
    unsigned m;
    *reg = NULL;
    *ram = NULL;
    if (a >= VMCU_DMA_RAM_GLOBAL && a <= VMCU_DMA_RAM_GLOBAL + VMCU_DMA_RAM_SIZE - 4u) {
        *ram = (uint8_t *)s_ram + (a - VMCU_DMA_RAM_GLOBAL);
        return 1;
    }
    for (m = 0u; m < VMCU_QSPI_MODULES; m++) {
        uint32_t base = VMCU_QSPI_BASE(m);
        if (a >= base && a < base + (uint32_t)sizeof(Vmcu_QspiRegs) && ((a - base) % 4u) == 0u) {
            *reg = (volatile uint32_t *)((volatile uint8_t *)&Vmcu_AurixQspi[m] + (a - base));
            return 1;
        }
    }
    return 0;
}

static uint32_t s_zombieWarned;   /* bit ch: a request to the ended channel has warned */
static uint64_t s_cfgWarned;      /* bit ch*3+k: the CHCFGR warning of kind k has been given */

static void bus_error(unsigned ch, uint32_t addr, int dst)
{
    DMA->ERRSR = (DMA->ERRSR & ~(DMA_ERRSR_ERRCH_MASK << DMA_ERRSR_ERRCH_SHIFT)) | (dst ? DMA_ERRSR_DER : DMA_ERRSR_SER) |
                 (ch << DMA_ERRSR_ERRCH_SHIFT);
    DMA->CH[ch].TSR &= ~DMA_TSR_HTRE;
    if (addr >= VMCU_DMA_RAM_LOCAL && addr < VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_SIZE)
        Vmcu_Warn("DMA channel %u: %s address 0x%08lX is CPU0's local alias: the DMA needs the global address 0x%08lX", ch,
                  dst ? "destination" : "source", (unsigned long)addr, (unsigned long)(addr - VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_GLOBAL));
    else
        Vmcu_Warn("DMA channel %u: %s address 0x%08lX is not reachable by the DMA (lab DMA RAM from 0x%08lX, QSPI registers): bus error", ch,
                  dst ? "destination" : "source", (unsigned long)addr, (unsigned long)VMCU_DMA_RAM_GLOBAL);
    Vmcu_Emitf("{\"type\":\"dma\",\"t\":%llu,\"kind\":\"error\",\"ch\":%u,\"addr\":%lu,\"dir\":\"%s\"}", (unsigned long long)Vmcu_Now(), ch,
               (unsigned long)addr, dst ? "dst" : "src");
}

/* the address after one transfer of one side: step 4 << xMF up or down; with CBE only the low CBL bits change */
static uint32_t advance(uint32_t cur, uint32_t adicr, unsigned mfShift, uint32_t inc, uint32_t cbe, unsigned cblShift)
{
    uint32_t step = 4u << ((adicr >> mfShift) & DMA_ADICR_xMF_MASK);
    uint32_t next = (adicr & inc) ? cur + step : cur - step;
    if (adicr & cbe) {
        uint32_t window = (adicr >> cblShift) & DMA_ADICR_CBL_MASK;
        uint32_t mask = (1u << window) - 1u;
        next = (cur & ~mask) | (next & mask);
    }
    return next;
}

/* one transfer of channel ch; 0 after a bus error (nothing is moved) */
static int transfer(unsigned ch)
{
    Vmcu_DmaChRegs *c = &DMA->CH[ch];
    volatile uint32_t *sreg, *dreg;
    uint8_t *sram, *dram;
    uint32_t v;
    if (!resolve(c->SADR, &sreg, &sram)) { bus_error(ch, c->SADR, 0); return 0; }
    if (!resolve(c->DADR, &dreg, &dram)) { bus_error(ch, c->DADR, 1); return 0; }
    if (sreg != NULL) v = VmcuF_OnRead(sreg, 4u);
    else memcpy(&v, sram, 4u);
    if (dreg != NULL) VmcuF_OnWrite(dreg, 4u, v);
    else memcpy(dram, &v, 4u);
    c->SADR = advance(c->SADR, c->ADICR, DMA_ADICR_SMF_SHIFT, DMA_ADICR_INCS, DMA_ADICR_SCBE, DMA_ADICR_CBLS_SHIFT);
    c->DADR = advance(c->DADR, c->ADICR, DMA_ADICR_DMF_SHIFT, DMA_ADICR_INCD, DMA_ADICR_DCBE, DMA_ADICR_CBLD_SHIFT);
    return 1;
}

void Dma_Request(unsigned ch)
{
    Vmcu_DmaChRegs *c;
    uint32_t blkm, n, left;
    if (ch >= VMCU_DMA_CHANNELS) return;
    c = &DMA->CH[ch];
    left = c->CHCSR & DMA_CHCSR_TCOUNT_MASK;
    if (left == 0u) {
        if (!(s_zombieWarned & (1u << ch))) {
            s_zombieWarned |= 1u << ch;
            Vmcu_Warn("DMA channel %u: request with TCOUNT = 0 (the transaction has ended; a CHCFGR write loads a new one): nothing is moved", ch);
        }
        return;
    }
    blkm = (c->CHCFGR >> DMA_CHCFGR_BLKM_SHIFT) & DMA_CHCFGR_BLKM_MASK;
    for (n = 0u; n < (blkm == 1u ? 2u : 1u); n++)
        if (!transfer(ch)) return;   /* the transaction stops: TCOUNT stays, HTRE is off */
    left--;
    c->CHCSR = (c->CHCSR & ~DMA_CHCSR_TCOUNT_MASK) | left;
    if (left == 0u) {
        c->CHCSR |= DMA_CHCSR_ICH;
        c->TSR &= ~DMA_TSR_HTRE;
        Vmcu_Emitf("{\"type\":\"dma\",\"t\":%llu,\"kind\":\"end\",\"ch\":%u}", (unsigned long long)Vmcu_Now(), ch);
        if (((c->ADICR >> DMA_ADICR_INTCT_SHIFT) & DMA_ADICR_INTCT_MASK) == DMA_INTCT_END)
            Aurix_RaiseSrc((Irq_SourceType)((unsigned)IRQ_DMA_CH0 + ch));
    }
}

/* ---------------------------------------------------------------- registers */
void Dma_Reset(void)
{
    memset(&Vmcu_AurixDma, 0, sizeof Vmcu_AurixDma);
    memset(s_ram, 0, sizeof s_ram);
    s_zombieWarned = 0u;
    s_cfgWarned = 0u;
}

static void cfg_warn(unsigned ch, unsigned kind, const char *text)
{
    uint64_t bit = (uint64_t)1u << (ch * 3u + kind);
    if (s_cfgWarned & bit) return;
    s_cfgWarned |= bit;
    Vmcu_Warn("DMA channel %u CHCFGR: %s", ch, text);
}

int Dma_OnWrite(volatile void *addr, uint32_t v)
{
    const volatile uint8_t *a = (const volatile uint8_t *)addr, *base = (const volatile uint8_t *)&Vmcu_AurixDma;
    size_t off;
    if (a < base || a >= base + sizeof Vmcu_AurixDma) return 0;
    off = (size_t)(a - base);
    if (off < offsetof(Vmcu_DmaRegs, CH)) {
        if (addr == &DMA->CLRE) DMA->ERRSR &= ~v;
        else Vmcu_Warn("write to read-only DMA ERRSR ignored (write 1 to CLRE to clear its bits)");
        return 1;
    }
    {
        unsigned ch = (unsigned)((off - offsetof(Vmcu_DmaRegs, CH)) / sizeof(Vmcu_DmaChRegs));
        Vmcu_DmaChRegs *c = &DMA->CH[ch];
        if (addr == &c->CHCFGR) {
            c->CHCFGR = v;
            c->CHCSR = (c->CHCSR & ~DMA_CHCSR_TCOUNT_MASK) | ((v >> DMA_CHCFGR_TREL_SHIFT) & DMA_CHCFGR_TREL_MASK);
            if (((v >> DMA_CHCFGR_BLKM_SHIFT) & DMA_CHCFGR_BLKM_MASK) > 1u)
                cfg_warn(ch, 0u, "BLKM > 1 is not modelled (the lab has 1 or 2 transfers per move): acts as 0");
            if (v & DMA_CHCFGR_RROAT) cfg_warn(ch, 1u, "RROAT = 1 is not modelled (one move per request): acts as 0");
            if (((v >> DMA_CHCFGR_CHDW_SHIFT) & DMA_CHCFGR_CHDW_MASK) != DMA_CHDW_32)
                cfg_warn(ch, 2u, "CHDW != 2: only 32-bit transfers are modelled, acts as 2");
        } else if (addr == &c->CHCSR) {
            if (v & DMA_CHCSR_CICH) c->CHCSR &= ~DMA_CHCSR_ICH;
            if (v & DMA_CHCSR_SCH) Dma_Request(ch);
        } else if (addr == &c->TSR) {
            if (v & DMA_TSR_ECH) c->TSR |= DMA_TSR_HTRE;
            if (v & DMA_TSR_DCH) c->TSR &= ~DMA_TSR_HTRE;
            if ((v & DMA_TSR_ECH) && !(v & DMA_TSR_DCH)) Aurix_DmaEnabled(ch);
        } else {
            *(volatile uint32_t *)addr = v;   /* SADR, DADR, ADICR */
        }
    }
    return 1;
}
