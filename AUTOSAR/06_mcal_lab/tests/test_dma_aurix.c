/* test_dma_aurix.c - step 0: the lab DMA RAM and the DMA model (the routing of requests is in test_vmcu_aurix.c).
 * The TC3xx facts the model relies on are unverified (no user manual in the repo); register positions are lab layout. */
#include "spi_test.h"
#include "dev_tcan2451.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define CH(n) (DMA->CH[(n)])
#define QIDX(reg) ((uint32_t)offsetof(Vmcu_QspiRegs, reg) / 4u)   /* a QSPI register's index: its address is base + 4 * index */

static char s_evt[2048];
static void collect_evt(const char *line)
{
    if (strstr(line, "\"type\":\"dma\"") != NULL && strlen(s_evt) + strlen(line) + 2u < sizeof s_evt) {
        strcat(s_evt, line);
        strcat(s_evt, "\n");
    }
}

static int s_irq;
static void irq_isr(void) { s_irq++; }

static void setup(void)
{
    SpiTest_Fresh();
    s_evt[0] = '\0';
    s_irq = 0;
}

static uint32_t global(const void *p) { return Vmcu_Addr(p) - VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_GLOBAL; }

static uint32_t *buf(const char *name) { return (uint32_t *)Vmcu_DmaBuf(name, 64u); }

/* channel ch from src to dst: 32-bit, trel moves, both sides incrementing unless adicr says otherwise */
static void config(unsigned ch, uint32_t src, uint32_t dst, uint32_t adicr, uint32_t trel, uint32_t blkm)
{
    VMCU_WRITE32(CH(ch).SADR, src);
    VMCU_WRITE32(CH(ch).DADR, dst);
    VMCU_WRITE32(CH(ch).ADICR, adicr);
    VMCU_WRITE32(CH(ch).CHCFGR, (trel << DMA_CHCFGR_TREL_SHIFT) | (blkm << DMA_CHCFGR_BLKM_SHIFT) | (DMA_CHDW_32 << DMA_CHCFGR_CHDW_SHIFT));
}
static void sch(unsigned ch) { VMCU_WRITE32(CH(ch).CHCSR, DMA_CHCSR_SCH); }
static uint32_t tcount(unsigned ch) { return CH(ch).CHCSR & DMA_CHCSR_TCOUNT_MASK; }
#define INC_BOTH (DMA_ADICR_INCS | DMA_ADICR_INCD)

static void fill(uint32_t *p, unsigned n)
{
    unsigned i;
    for (i = 0u; i < n; i++) p[i] = 0xA0000000u + i;
}

/* ---------------------------------------------------------------- lab DMA RAM */
static void dmabuf_same_name_same_block(void)
{
    uint8_t *a = (uint8_t *)Vmcu_DmaBuf("test.a", 20u), *b = (uint8_t *)Vmcu_DmaBuf("test.b", 20u);
    EXPECT_TRUE(a != NULL && b != NULL && a != b);
    EXPECT_TRUE(Vmcu_DmaBuf("test.a", 20u) == a);
    EXPECT_TRUE(Vmcu_DmaBuf("test.b", 8u) == b);
    EXPECT_EQ((uintptr_t)a % 8u, 0u);
    EXPECT_EQ((uintptr_t)b % 8u, 0u);
    EXPECT_TRUE(b >= a + 20u || a >= b + 20u);        /* the blocks do not overlap */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void reset_zeroes_the_contents_and_keeps_the_blocks(void)
{
    uint32_t *a = buf("test.keep");
    a[0] = 0xDEADBEEFu;
    a[15] = 0x12345678u;
    Vmcu_Reset();
    EXPECT_TRUE(Vmcu_DmaBuf("test.keep", 64u) == a);
    EXPECT_EQ(a[0], 0u);
    EXPECT_EQ(a[15], 0u);
}

static void a_block_that_does_not_fit_gives_null_and_a_warning(void)
{
    EXPECT_TRUE(Vmcu_DmaBuf("test.huge", VMCU_DMA_RAM_SIZE + 8u) == NULL);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "full") != NULL);
    EXPECT_TRUE(Vmcu_DmaBuf("test.huge", VMCU_DMA_RAM_SIZE + 8u) == NULL);   /* still not allocated */
}

static void addr_of_ram_a_qspi_register_and_a_stack_variable(void)
{
    uint32_t *a = buf("test.addr");
    uint32_t local = 0u;
    EXPECT_TRUE(Vmcu_Addr(a) >= VMCU_DMA_RAM_LOCAL && Vmcu_Addr(a) + 64u <= VMCU_DMA_RAM_LOCAL + VMCU_DMA_RAM_SIZE);
    EXPECT_EQ(Vmcu_Addr(a + 3), Vmcu_Addr(a) + 12u);
    EXPECT_EQ(global(a), Vmcu_Addr(a) - 0xD0000000u + 0x70000000u);
    EXPECT_EQ(Vmcu_Addr(&QSPI0->GLOBALCON), 0xF0001C00u);
    EXPECT_EQ(Vmcu_Addr(&QSPI0->BACONENTRY), 0xF0001C00u + 4u * QIDX(BACONENTRY));
    EXPECT_EQ(Vmcu_Addr(&QSPI0->DATAENTRY), 0xF0001C00u + 4u * (QIDX(BACONENTRY) + 1u));
    EXPECT_EQ(Vmcu_Addr(&QSPI2->RXEXIT), 0xF0001E00u + 4u * QIDX(RXEXIT));
    EXPECT_EQ(Vmcu_Addr(&local), 0u);
    EXPECT_EQ(Vmcu_Addr(NULL), 0u);
}

/* ---------------------------------------------------------------- moves */
static void sch_moves_one_word_per_request(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 4u);
    config(1u, global(s), global(d), INC_BOTH, 3u, 0u);
    EXPECT_EQ(tcount(1u), 3u);
    sch(1u);
    EXPECT_EQ(d[0], 0xA0000000u);
    EXPECT_EQ(d[1], 0u);
    EXPECT_EQ(CH(1).SADR, global(s) + 4u);
    EXPECT_EQ(CH(1).DADR, global(d) + 4u);
    EXPECT_EQ(tcount(1u), 2u);
    sch(1u);
    EXPECT_EQ(d[1], 0xA0000001u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void incs_zero_decrements_the_source(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 4u);
    config(1u, global(s + 3), global(d), DMA_ADICR_INCD, 3u, 0u);   /* INCS = 0 */
    sch(1u);
    sch(1u);
    sch(1u);
    EXPECT_EQ(d[0], 0xA0000003u);
    EXPECT_EQ(d[1], 0xA0000002u);
    EXPECT_EQ(d[2], 0xA0000001u);
    EXPECT_EQ(CH(1).SADR, global(s));
}

static void incd_zero_decrements_the_destination(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 4u);
    config(1u, global(s), global(d + 2), DMA_ADICR_INCS, 2u, 0u);
    sch(1u);
    sch(1u);
    EXPECT_EQ(d[2], 0xA0000000u);
    EXPECT_EQ(d[1], 0xA0000001u);
}

static void smf_sets_the_address_step(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 16u);
    config(1u, global(s), global(d), INC_BOTH | (1u << DMA_ADICR_SMF_SHIFT), 3u, 0u);   /* source step 4 << 1 = 8 bytes */
    sch(1u);
    sch(1u);
    sch(1u);
    EXPECT_EQ(d[0], 0xA0000000u);
    EXPECT_EQ(d[1], 0xA0000002u);
    EXPECT_EQ(d[2], 0xA0000004u);
    EXPECT_EQ(CH(1).SADR, global(s) + 24u);
    EXPECT_EQ(CH(1).DADR, global(d) + 12u);
}

static void dmf_sets_the_destination_step(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 4u);
    config(1u, global(s), global(d), INC_BOTH | (2u << DMA_ADICR_DMF_SHIFT), 2u, 0u);   /* destination step 16 bytes */
    sch(1u);
    sch(1u);
    EXPECT_EQ(d[0], 0xA0000000u);
    EXPECT_EQ(d[4], 0xA0000001u);
}

static void source_circular_buffer_wraps_inside_its_window(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    unsigned i;
    fill(s, 16u);
    /* 2^3 = 8 bytes: the blocks are 8-aligned, so the window is s[0], s[1]; start on s[1] */
    config(1u, global(s) + 4u, global(d), INC_BOTH | DMA_ADICR_SCBE | (3u << DMA_ADICR_CBLS_SHIFT), 5u, 0u);
    for (i = 0u; i < 5u; i++) sch(1u);
    EXPECT_EQ(d[0], 0xA0000001u);
    EXPECT_EQ(d[1], 0xA0000000u);                    /* wrapped to the window's start, not on to s[2] */
    EXPECT_EQ(d[2], 0xA0000001u);
    EXPECT_EQ(d[3], 0xA0000000u);
    EXPECT_EQ(d[4], 0xA0000001u);
    EXPECT_EQ(CH(1).SADR, global(s));
}

static void fixed_register_address_with_a_four_byte_circular_buffer(void)
{
    uint32_t *d = buf("test.d");
    unsigned i;
    /* RXEXIT circular 4 B: the source address never moves (the empty RX FIFO gives stale values; the warning is not the point) */
    config(1u, Vmcu_Addr(&QSPI0->RXEXIT), global(d), DMA_ADICR_INCD | DMA_ADICR_SCBE | (2u << DMA_ADICR_CBLS_SHIFT), 3u, 0u);
    for (i = 0u; i < 3u; i++) sch(1u);
    EXPECT_EQ(CH(1).SADR, Vmcu_Addr(&QSPI0->RXEXIT));
    EXPECT_EQ(CH(1).DADR, global(d) + 12u);
}

static void destination_circular_buffer_alternates_two_registers(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    uint32_t base = global(d);                /* blocks are 8-aligned: an 8-byte window */
    uint32_t *dw = d;
    unsigned i;
    fill(s, 6u);
    config(1u, global(s), base, DMA_ADICR_INCS | DMA_ADICR_INCD | DMA_ADICR_DCBE | (3u << DMA_ADICR_CBLD_SHIFT), 5u, 0u);
    for (i = 0u; i < 5u; i++) sch(1u);
    EXPECT_EQ(dw[0], 0xA0000004u);   /* words 0, 2, 4 land on the first slot, 1, 3 on the second */
    EXPECT_EQ(dw[1], 0xA0000003u);
    EXPECT_EQ(dw[2], 0u);            /* nothing beyond the window */
    EXPECT_EQ(CH(1).DADR, base + 4u);
}

static void blkm_1_moves_two_words_per_request(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 8u);
    config(1u, global(s), global(d), INC_BOTH, 2u, 1u);
    sch(1u);
    EXPECT_EQ(d[0], 0xA0000000u);
    EXPECT_EQ(d[1], 0xA0000001u);
    EXPECT_EQ(d[2], 0u);
    EXPECT_EQ(tcount(1u), 1u);                        /* one move, two transfers */
    sch(1u);
    EXPECT_EQ(d[3], 0xA0000003u);
    EXPECT_EQ(tcount(1u), 0u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void blkm_above_1_rroat_and_other_widths_warn_once_and_act_as_defaults(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 4u);
    VMCU_WRITE32(CH(1).SADR, global(s));
    VMCU_WRITE32(CH(1).DADR, global(d));
    VMCU_WRITE32(CH(1).ADICR, INC_BOTH);
    VMCU_WRITE32(CH(1).CHCFGR, 2u | (3u << DMA_CHCFGR_BLKM_SHIFT) | DMA_CHCFGR_RROAT | (0u << DMA_CHCFGR_CHDW_SHIFT));
    VMCU_WRITE32(CH(1).CHCFGR, 2u | (3u << DMA_CHCFGR_BLKM_SHIFT) | DMA_CHCFGR_RROAT | (0u << DMA_CHCFGR_CHDW_SHIFT));
    EXPECT_EQ(Vmcu_WarnCount(), 3u);                 /* BLKM, RROAT and CHDW, each once */
    sch(1u);
    EXPECT_EQ(d[0], 0xA0000000u);
    EXPECT_EQ(d[1], 0u);                             /* BLKM acts as 0: one transfer; 32-bit words */
}

static void trel_loads_tcount_ich_ends_and_cich_clears(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 4u);
    config(1u, global(s), global(d), INC_BOTH, 2u, 0u);
    EXPECT_EQ(tcount(1u), 2u);
    EXPECT_EQ(CH(1).CHCSR & DMA_CHCSR_ICH, 0u);
    sch(1u);
    EXPECT_EQ(CH(1).CHCSR & DMA_CHCSR_ICH, 0u);
    sch(1u);
    EXPECT_EQ(tcount(1u), 0u);
    EXPECT_EQ(CH(1).CHCSR & DMA_CHCSR_ICH, DMA_CHCSR_ICH);
    VMCU_WRITE32(CH(1).CHCSR, 0u);                   /* ICH is read-only */
    EXPECT_EQ(CH(1).CHCSR & DMA_CHCSR_ICH, DMA_CHCSR_ICH);
    VMCU_WRITE32(CH(1).CHCSR, DMA_CHCSR_CICH);
    EXPECT_EQ(CH(1).CHCSR & DMA_CHCSR_ICH, 0u);
    EXPECT_EQ(VMCU_READ32(CH(1).CHCSR) & DMA_CHCSR_SCH, 0u);   /* SCH reads 0 */
    VMCU_WRITE32(CH(1).CHCFGR, 5u | (DMA_CHDW_32 << DMA_CHCFGR_CHDW_SHIFT));
    EXPECT_EQ(tcount(1u), 5u);                       /* a CHCFGR write loads a new transaction */
}

static void tsr_ech_and_dch_set_and_clear_htre(void)
{
    EXPECT_EQ(CH(2).TSR & DMA_TSR_HTRE, 0u);
    VMCU_WRITE32(CH(2).TSR, DMA_TSR_ECH);
    EXPECT_EQ(CH(2).TSR & DMA_TSR_HTRE, DMA_TSR_HTRE);
    VMCU_WRITE32(CH(2).TSR, 0u);                     /* HTRE is read-only */
    EXPECT_EQ(CH(2).TSR & DMA_TSR_HTRE, DMA_TSR_HTRE);
    VMCU_WRITE32(CH(2).TSR, DMA_TSR_DCH);
    EXPECT_EQ(CH(2).TSR & DMA_TSR_HTRE, 0u);
}

static void the_end_of_a_transaction_clears_htre_and_emits_an_end_event(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 2u);
    config(1u, global(s), global(d), INC_BOTH, 1u, 0u);
    VMCU_WRITE32(CH(1).TSR, DMA_TSR_ECH);
    Vmcu_SetEventHook(collect_evt);
    sch(1u);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(CH(1).TSR & DMA_TSR_HTRE, 0u);
    EXPECT_TRUE(strstr(s_evt, "\"kind\":\"end\",\"ch\":1}") != NULL);
}

static void end_interrupt_with_intct_2_reaches_the_cpu(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 2u);
    Irq_Install(IRQ_DMA_CH0 + 3, irq_isr);
    VMCU_WRITE32(SRC->DMACH[3], SRC_SRE | 9u);
    config(3u, global(s), global(d), INC_BOTH | (DMA_INTCT_END << DMA_ADICR_INTCT_SHIFT), 2u, 0u);
    sch(3u);
    EXPECT_EQ(s_irq, 0);                             /* not at the first move */
    sch(3u);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_irq, 1);
    EXPECT_EQ(VmcuF_IrqPriority(IRQ_DMA_CH0 + 3), 9u);
    EXPECT_EQ(SRC->DMACH[3] & SRC_SRR, 0u);          /* taken by the CPU */
}

static void without_intct_2_no_interrupt_is_raised(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 2u);
    Irq_Install(IRQ_DMA_CH0 + 3, irq_isr);
    VMCU_WRITE32(SRC->DMACH[3], SRC_SRE | 9u);
    config(3u, global(s), global(d), INC_BOTH | (1u << DMA_ADICR_INTCT_SHIFT), 1u, 0u);
    sch(3u);
    Vmcu_RunFor(1000u);
    EXPECT_EQ(s_irq, 0);
    EXPECT_EQ(SRC->DMACH[3] & SRC_SRR, 0u);
}

static void the_end_interrupt_can_go_to_another_dma_channel(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d"), *e = buf("test.e");
    fill(s, 2u);
    s[2] = 0x55AA55AAu;
    /* channel 3's end interrupt, TOS 1 SRPN 7, makes channel 7 move one word */
    VMCU_WRITE32(SRC->DMACH[3], SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 7u);
    config(7u, global(s + 2), global(e), INC_BOTH, 1u, 0u);
    VMCU_WRITE32(CH(7).TSR, DMA_TSR_ECH);
    config(3u, global(s), global(d), INC_BOTH | (DMA_INTCT_END << DMA_ADICR_INTCT_SHIFT), 1u, 0u);
    sch(3u);
    EXPECT_EQ(e[0], 0x55AA55AAu);
}

static void a_request_with_tcount_0_does_nothing_and_warns_once_per_channel(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 2u);
    config(1u, global(s), global(d), INC_BOTH, 1u, 0u);
    sch(1u);
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
    sch(1u);
    sch(1u);
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "TCOUNT = 0") != NULL);
    EXPECT_EQ(d[1], 0u);
    sch(2u);                                         /* another channel warns for itself */
    EXPECT_EQ(Vmcu_WarnCount(), 2u);
}

/* ---------------------------------------------------------------- bus errors */
static void the_local_alias_as_source_is_a_bus_error(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    char want[64];
    fill(s, 2u);
    config(4u, Vmcu_Addr(s), global(d), INC_BOTH, 2u, 0u);   /* CPU0's local alias, not the global address */
    VMCU_WRITE32(CH(4).TSR, DMA_TSR_ECH);
    Vmcu_SetEventHook(collect_evt);
    sch(4u);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(d[0], 0u);                             /* nothing moved */
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_SER, DMA_ERRSR_SER);
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_DER, 0u);
    EXPECT_EQ((DMA->ERRSR >> DMA_ERRSR_ERRCH_SHIFT) & DMA_ERRSR_ERRCH_MASK, 4u);
    EXPECT_EQ(CH(4).TSR & DMA_TSR_HTRE, 0u);
    EXPECT_EQ(tcount(4u), 2u);                       /* the transaction stopped where it was */
    EXPECT_EQ(Vmcu_WarnCount(), 1u);
    sprintf(want, "0x%08lX is CPU0's local alias", (unsigned long)Vmcu_Addr(s));
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), want) != NULL);
    sprintf(want, "the global address 0x%08lX", (unsigned long)global(s));
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), want) != NULL);
    sprintf(want, "\"kind\":\"error\",\"ch\":4,\"addr\":%lu,\"dir\":\"src\"}", (unsigned long)Vmcu_Addr(s));
    EXPECT_TRUE(strstr(s_evt, want) != NULL);
}

static void the_local_alias_as_destination_is_a_bus_error(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 2u);
    config(5u, global(s), Vmcu_Addr(d), INC_BOTH, 1u, 0u);
    VMCU_WRITE32(CH(5).TSR, DMA_TSR_ECH);
    Vmcu_SetEventHook(collect_evt);
    sch(5u);
    Vmcu_SetEventHook(NULL);
    EXPECT_EQ(d[0], 0u);
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_DER, DMA_ERRSR_DER);
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_SER, 0u);
    EXPECT_EQ((DMA->ERRSR >> DMA_ERRSR_ERRCH_SHIFT) & DMA_ERRSR_ERRCH_MASK, 5u);
    EXPECT_EQ(CH(5).TSR & DMA_TSR_HTRE, 0u);
    EXPECT_TRUE(strstr(s_evt, "\"kind\":\"error\",\"ch\":5") != NULL && strstr(s_evt, "\"dir\":\"dst\"}") != NULL);
}

static void an_unmapped_address_is_a_bus_error_and_clre_clears_errsr(void)
{
    uint32_t *s = buf("test.s");
    fill(s, 2u);
    config(2u, 0x12345678u, global(s), INC_BOTH, 1u, 0u);
    sch(2u);
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_SER, DMA_ERRSR_SER);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "0x12345678") != NULL);
    EXPECT_TRUE(strstr(Vmcu_LastWarn(), "local alias") == NULL);
    config(2u, global(s), 0u, INC_BOTH, 1u, 0u);     /* address 0: unmapped as a destination */
    sch(2u);
    EXPECT_EQ(DMA->ERRSR & (DMA_ERRSR_SER | DMA_ERRSR_DER), DMA_ERRSR_SER | DMA_ERRSR_DER);
    VMCU_WRITE32(DMA->ERRSR, 0u);                    /* read-only */
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_DER, DMA_ERRSR_DER);
    VMCU_WRITE32(DMA->CLRE, DMA_ERRSR_SER);
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_SER, 0u);
    EXPECT_EQ(DMA->ERRSR & DMA_ERRSR_DER, DMA_ERRSR_DER);
    VMCU_WRITE32(DMA->CLRE, DMA_ERRSR_DER | (DMA_ERRSR_ERRCH_MASK << DMA_ERRSR_ERRCH_SHIFT));
    EXPECT_EQ(DMA->ERRSR, 0u);
    EXPECT_EQ(VMCU_READ32(DMA->CLRE), 0u);
}

static void a_bus_error_stops_the_transaction_but_a_fixed_address_restarts_it(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 2u);
    config(4u, Vmcu_Addr(s), global(d), INC_BOTH, 1u, 0u);
    VMCU_WRITE32(CH(4).TSR, DMA_TSR_ECH);
    sch(4u);
    VMCU_WRITE32(CH(4).SADR, global(s));             /* the fix: the global address */
    VMCU_WRITE32(CH(4).TSR, DMA_TSR_ECH);
    sch(4u);
    EXPECT_EQ(d[0], 0xA0000000u);
    EXPECT_EQ(CH(4).CHCSR & DMA_CHCSR_ICH, DMA_CHCSR_ICH);
}

/* ---------------------------------------------------------------- a QSPI frame fed by the DMA */
#define GLOBALCON_RUN (QSPI_GLOBALCON_EN | (4u << QSPI_GLOBALCON_TQ_SHIFT))
#define ECON_TCAN     ((4u << QSPI_ECON_Q_SHIFT) | (1u << QSPI_ECON_A_SHIFT) | QSPI_ECON_CPH)
#define BACON_TCAN    ((15u << QSPI_BACON_DL_SHIFT) | QSPI_BACON_MSB | QSPI_BACON_LAST | (1u << QSPI_BACON_LEAD_SHIFT) | \
                       (1u << QSPI_BACON_TRAIL_SHIFT) | (4u << QSPI_BACON_IDLE_SHIFT))
#define RD(a)    ((uint32_t)(a) << 9)
#define PWRON    0x2000u
#define TX_CH 4u
#define RX_CH 5u

static void tcan_pair_job(uint32_t **rx)
{
    uint32_t *tx = (uint32_t *)Vmcu_DmaBuf("test.q.tx", 32u);
    *rx = (uint32_t *)Vmcu_DmaBuf("test.q.rx", 16u);
    SpiTest_RoutePins();
    SpiWire_Attach(0u, DevTcan_Init(1));
    VMCU_WRITE32(QSPI0->PISEL, T_MISO_SELECT);
    VMCU_WRITE32(QSPI0->ECON[0], ECON_TCAN);
    VMCU_WRITE32(QSPI0->SSOC, QSPI_SSOC_OEN(0u));
    VMCU_WRITE32(QSPI0->GLOBALCON1, QSPI_GLOBALCON1_TXEN | QSPI_GLOBALCON1_RXEN);
    tx[0] = BACON_TCAN; tx[1] = RD(TCAN_REG_DEVICE_ID);
    tx[2] = BACON_TCAN; tx[3] = RD(TCAN_REG_DEVICE_ID + 1u);
    /* RX: RXEXIT (circular 4 B, so the address stays) to rx[i]; TX: pairs to BACONENTRY, DATAENTRY (circular 8 B) */
    config(RX_CH, Vmcu_Addr(&QSPI0->RXEXIT), global(*rx),
           DMA_ADICR_INCD | DMA_ADICR_SCBE | (2u << DMA_ADICR_CBLS_SHIFT) | (DMA_INTCT_END << DMA_ADICR_INTCT_SHIFT), 2u, 0u);
    config(TX_CH, global(tx), Vmcu_Addr(&QSPI0->BACONENTRY),
           DMA_ADICR_INCS | DMA_ADICR_DCBE | (3u << DMA_ADICR_CBLD_SHIFT), 2u, 1u);
    VMCU_WRITE32(SRC->QSPISR[0][QSPI_SR_TX], SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | TX_CH);
    VMCU_WRITE32(SRC->QSPISR[0][QSPI_SR_RX], SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | RX_CH);
    VMCU_WRITE32(SRC->DMACH[RX_CH], SRC_SRE | 10u);
    Irq_Install(IRQ_DMA_CH0 + RX_CH, irq_isr);
    VMCU_WRITE32(CH(RX_CH).TSR, DMA_TSR_ECH);
    VMCU_WRITE32(CH(TX_CH).TSR, DMA_TSR_ECH);
    VMCU_WRITE32(QSPI0->GLOBALCON, GLOBALCON_RUN);
}

static void a_qspi_job_runs_by_dma_with_one_cpu_interrupt(void)
{
    uint32_t *rx;
    tcan_pair_job(&rx);
    sch(TX_CH);                                      /* the kick: pair 0 -> frame 0; the rest follows from the requests */
    Vmcu_RunFor(100000u);
    EXPECT_EQ(rx[0], PWRON | 0x43u);                 /* INT_GLOBAL, then DEVICE_ID[0] = 'C' */
    EXPECT_EQ(rx[1], PWRON | 0x32u);                 /* DEVICE_ID[1] = '2' */
    EXPECT_EQ(tcount(RX_CH), 0u);
    EXPECT_EQ(CH(RX_CH).CHCSR & DMA_CHCSR_ICH, DMA_CHCSR_ICH);
    EXPECT_EQ(tcount(TX_CH), 0u);
    EXPECT_EQ(s_irq, 1);                             /* one interrupt for the whole job */
    EXPECT_EQ((VMCU_READ32(QSPI0->STATUS) >> QSPI_STATUS_RXFIFOLEVEL_SHIFT) & QSPI_STATUS_LEVEL_MASK, 0u);   /* every reply was popped */
    EXPECT_EQ(CH(RX_CH).SADR, Vmcu_Addr(&QSPI0->RXEXIT));   /* the circular buffer kept the address fixed */
    EXPECT_EQ(Vmcu_WarnCount(), 0u);
}

static void the_tx_request_after_the_last_pair_waits_in_srr(void)
{
    uint32_t *rx;
    tcan_pair_job(&rx);
    sch(TX_CH);
    Vmcu_RunFor(100000u);
    EXPECT_EQ(SRC->QSPISR[0][QSPI_SR_TX] & SRC_SRR, SRC_SRR);   /* the TX channel's transaction ended: HTRE = 0 */
    EXPECT_EQ(CH(TX_CH).TSR & DMA_TSR_HTRE, 0u);
    EXPECT_EQ(SRC->QSPISR[0][QSPI_SR_RX] & SRC_SRR, 0u);
}

static void requests_to_two_channels_run_the_higher_channel_first(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 4u);
    /* both nodes are raised from one event; channel 9 (rx-like) must run before channel 2 */
    VMCU_WRITE32(SRC->STMSR[0][0], SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 2u);
    VMCU_WRITE32(SRC->STMSR[0][1], SRC_SRE | (SRC_TOS_DMA << SRC_TOS_SHIFT) | 9u);
    config(2u, global(s), global(d), INC_BOTH, 1u, 0u);
    config(9u, global(s + 1), global(d), INC_BOTH, 1u, 0u);   /* both write d[0]: the later move wins */
    VMCU_WRITE32(CH(2).TSR, DMA_TSR_ECH);
    VMCU_WRITE32(CH(9).TSR, DMA_TSR_ECH);
    VMCU_WRITE32(STM0->CMCON, 31u << STM_CMCON_MSIZE_SHIFT(0u) | (31u << STM_CMCON_MSIZE_SHIFT(1u)));
    VMCU_WRITE32(STM0->CMP[0], 1000u);
    VMCU_WRITE32(STM0->CMP[1], 1000u);
    VMCU_MODIFY32(STM0->ICR, 0u, STM_ICR_CMPEN(0u) | STM_ICR_CMPEN(1u));
    Vmcu_RunFor(20000u);
    EXPECT_EQ(d[0], 0xA0000000u);                    /* channel 2 ran last: it overwrote channel 9's word */
}

/* ---------------------------------------------------------------- reset */
static void reset_zeroes_the_dma_registers_and_nodes(void)
{
    uint32_t *s = buf("test.s"), *d = buf("test.d");
    fill(s, 2u);
    config(4u, Vmcu_Addr(s), global(d), INC_BOTH, 2u, 0u);
    VMCU_WRITE32(CH(4).TSR, DMA_TSR_ECH);
    sch(4u);                                         /* a bus error: ERRSR set */
    VMCU_WRITE32(SRC->DMACH[4], SRC_SRE | 5u);
    Vmcu_Reset();
    EXPECT_EQ(DMA->ERRSR, 0u);
    EXPECT_EQ(CH(4).SADR, 0u);
    EXPECT_EQ(CH(4).ADICR, 0u);
    EXPECT_EQ(CH(4).CHCFGR, 0u);
    EXPECT_EQ(CH(4).CHCSR, 0u);
    EXPECT_EQ(CH(4).TSR, 0u);
    EXPECT_EQ(SRC->DMACH[4], 0u);
}

static const Tlib_Case s_cases[] = {
    TLIB_CASE(0, dmabuf_same_name_same_block),
    TLIB_CASE(0, reset_zeroes_the_contents_and_keeps_the_blocks),
    TLIB_CASE(0, a_block_that_does_not_fit_gives_null_and_a_warning),
    TLIB_CASE(0, addr_of_ram_a_qspi_register_and_a_stack_variable),
    TLIB_CASE(0, sch_moves_one_word_per_request),
    TLIB_CASE(0, incs_zero_decrements_the_source),
    TLIB_CASE(0, incd_zero_decrements_the_destination),
    TLIB_CASE(0, smf_sets_the_address_step),
    TLIB_CASE(0, dmf_sets_the_destination_step),
    TLIB_CASE(0, source_circular_buffer_wraps_inside_its_window),
    TLIB_CASE(0, fixed_register_address_with_a_four_byte_circular_buffer),
    TLIB_CASE(0, destination_circular_buffer_alternates_two_registers),
    TLIB_CASE(0, blkm_1_moves_two_words_per_request),
    TLIB_CASE(0, blkm_above_1_rroat_and_other_widths_warn_once_and_act_as_defaults),
    TLIB_CASE(0, trel_loads_tcount_ich_ends_and_cich_clears),
    TLIB_CASE(0, tsr_ech_and_dch_set_and_clear_htre),
    TLIB_CASE(0, the_end_of_a_transaction_clears_htre_and_emits_an_end_event),
    TLIB_CASE(0, end_interrupt_with_intct_2_reaches_the_cpu),
    TLIB_CASE(0, without_intct_2_no_interrupt_is_raised),
    TLIB_CASE(0, the_end_interrupt_can_go_to_another_dma_channel),
    TLIB_CASE(0, a_request_with_tcount_0_does_nothing_and_warns_once_per_channel),
    TLIB_CASE(0, the_local_alias_as_source_is_a_bus_error),
    TLIB_CASE(0, the_local_alias_as_destination_is_a_bus_error),
    TLIB_CASE(0, an_unmapped_address_is_a_bus_error_and_clre_clears_errsr),
    TLIB_CASE(0, a_bus_error_stops_the_transaction_but_a_fixed_address_restarts_it),
    TLIB_CASE(0, a_qspi_job_runs_by_dma_with_one_cpu_interrupt),
    TLIB_CASE(0, the_tx_request_after_the_last_pair_waits_in_srr),
    TLIB_CASE(0, requests_to_two_channels_run_the_higher_channel_first),
    TLIB_CASE(0, reset_zeroes_the_dma_registers_and_nodes),
};

const Tlib_Suite Suite_Dma = { "Dma", setup, s_cases, TLIB_COUNT(s_cases) };
