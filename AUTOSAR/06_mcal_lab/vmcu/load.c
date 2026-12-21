/* load.c - bus load and ISR time in 10 ms windows of virtual time (shared by both flavours).
 * Bus: the union of the SPI frames' CS-active intervals (lead, bits, trail) per CS line and over all lines.
 * ISR: the virtual time between the entry and the return of each ISR, all ISRs and Spi/DMA ISRs.
 * A window closes lazily, once virtual time has passed its end (Vmcu_LoadAdvance, called wherever time advances);
 * every closed window updates the stats and emits a "load" event, also one with no activity. */
#include "vmcu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOAD_WINDOW_NS 10000000ull
#define LOAD_MAX_IV    16384u
#define LOAD_CS_NONE   0xFFu
#define LOAD_ALL       VMCU_SPI_CS_LINES   /* index of the all-lines entry */

typedef struct { uint64_t s, e; uint8_t cs; } Interval;

static Interval       s_iv[LOAD_MAX_IV];
static uint32_t       s_ivCount;
static int            s_ivWarned;
static uint64_t       s_winStart;
static uint64_t       s_isrAll, s_isrSpi;       /* ISR ns in the open window */
static int            s_isrOpen, s_isrIsSpi;    /* s_isrOpen: ISRs open (nested ones counted) */
#define LOAD_ISR_NEST 16
static int            s_isrSpiStack[LOAD_ISR_NEST];   /* isSpi of the interrupted ISRs */
static uint64_t       s_isrStart;
static Vmcu_LoadStats s_stats;
static uint64_t       s_busSumX100;

static int cmp_start(const void *a, const void *b)
{
    const Interval *x = (const Interval *)a, *y = (const Interval *)b;
    return x->s < y->s ? -1 : (x->s > y->s ? 1 : 0);
}

void Vmcu_LoadReset(void)
{
    s_ivCount = 0u;
    s_ivWarned = 0;
    s_winStart = Vmcu_Now();
    s_isrAll = s_isrSpi = 0u;
    s_isrOpen = 0;
    memset(&s_stats, 0, sizeof s_stats);
    s_busSumX100 = 0u;
}

void Vmcu_LoadGet(Vmcu_LoadStats *out)
{
    *out = s_stats;
    if (s_stats.windows != 0u) out->busPctAvgX100 = (uint32_t)(s_busSumX100 / s_stats.windows);
}

void Vmcu_LoadBusy(int cs, uint64_t startNs, uint64_t endNs)
{
    if (endNs <= startNs || endNs <= s_winStart) return;
    if (s_ivCount >= LOAD_MAX_IV) {
        if (!s_ivWarned) { s_ivWarned = 1; Vmcu_Warn("bus load: too many frames in flight, some are not counted, so the bus load reads low"); }
        return;
    }
    s_iv[s_ivCount].s = startNs;
    s_iv[s_ivCount].e = endNs;
    s_iv[s_ivCount].cs = (cs >= 0 && cs < (int)VMCU_SPI_CS_LINES) ? (uint8_t)cs : LOAD_CS_NONE;
    s_ivCount++;
}

/* the open ISR's time up to t goes to the open window */
static void isr_account(uint64_t t)
{
    if (!s_isrOpen || t <= s_isrStart) return;
    s_isrAll += t - s_isrStart;
    if (s_isrIsSpi) s_isrSpi += t - s_isrStart;
    s_isrStart = t;
}

/* ISRs may nest (integration lab): the time up to now goes to the interrupted ISR, the nested one counts from now, and
 * when it returns the interrupted one counts again; all ISR time is counted once */
void Vmcu_LoadIsrEnter(int isSpi, uint64_t now)
{
    if (s_isrOpen > 0) {
        isr_account(now);
        if (s_isrOpen <= LOAD_ISR_NEST) s_isrSpiStack[s_isrOpen - 1] = s_isrIsSpi;
    }
    s_isrOpen++;
    s_isrIsSpi = isSpi;
    s_isrStart = now > s_winStart ? now : s_winStart;
}

void Vmcu_LoadIsrLeave(uint64_t now)
{
    isr_account(now);
    if (s_isrOpen > 0) s_isrOpen--;
    if (s_isrOpen > 0) {
        if (s_isrOpen <= LOAD_ISR_NEST) s_isrIsSpi = s_isrSpiStack[s_isrOpen - 1];
        s_isrStart = now > s_winStart ? now : s_winStart;
    }
}

static uint32_t pct_x100(uint64_t ns)
{
    if (ns > LOAD_WINDOW_NS) ns = LOAD_WINDOW_NS;
    return (uint32_t)(ns * 10000u / LOAD_WINDOW_NS);
}

static void close_window(void)
{
    uint64_t ws = s_winStart, we = s_winStart + LOAD_WINDOW_NS;
    uint64_t cover[LOAD_ALL + 1u], busy[LOAD_ALL + 1u];
    uint32_t i, keep = 0u, n, busX100, isrX100, spiX100;
    char cs[VMCU_SPI_CS_LINES * 20u + 4u];
    size_t len = 0u;

    memset(cover, 0, sizeof cover);
    memset(busy, 0, sizeof busy);
    if (s_ivCount > 1u) qsort(s_iv, s_ivCount, sizeof s_iv[0], cmp_start);
    for (i = 0u; i < s_ivCount; i++) {
        uint64_t s = s_iv[i].s < ws ? ws : s_iv[i].s;
        uint64_t e = s_iv[i].e > we ? we : s_iv[i].e;
        if (e > s) {
            unsigned idx[2], m = 0u, k;
            idx[m++] = LOAD_ALL;
            if (s_iv[i].cs != LOAD_CS_NONE) idx[m++] = s_iv[i].cs;
            for (k = 0u; k < m; k++) {
                uint64_t from = s > cover[idx[k]] ? s : cover[idx[k]];
                if (e > from) { busy[idx[k]] += e - from; cover[idx[k]] = e; }
            }
        }
        if (s_iv[i].e > we) s_iv[keep++] = s_iv[i];   /* reaches into a later window */
    }
    s_ivCount = keep;

    isr_account(we);                                  /* an ISR still running at the window's end */
    busX100 = pct_x100(busy[LOAD_ALL]);
    isrX100 = pct_x100(s_isrAll);
    spiX100 = pct_x100(s_isrSpi);
    for (n = 0u; n < VMCU_SPI_CS_LINES; n++) {
        uint32_t p;
        if (busy[n] == 0u) continue;
        p = pct_x100(busy[n]);
        len += (size_t)snprintf(cs + len, sizeof cs - len, "%s\"%u\":%u.%02u", len == 0u ? "" : ",", (unsigned)n,
                                (unsigned)(p / 100u), (unsigned)(p % 100u));
    }
    cs[len] = '\0';
    Vmcu_Emitf("{\"type\":\"load\",\"t\":%llu,\"windowNs\":%llu,\"busPct\":%u.%02u,\"busPctCs\":{%s},\"isrPct\":%u.%02u,\"spiIsrPct\":%u.%02u}",
               (unsigned long long)we, (unsigned long long)LOAD_WINDOW_NS, (unsigned)(busX100 / 100u), (unsigned)(busX100 % 100u), cs,
               (unsigned)(isrX100 / 100u), (unsigned)(isrX100 % 100u), (unsigned)(spiX100 / 100u), (unsigned)(spiX100 % 100u));

    s_stats.windows++;
    s_busSumX100 += busX100;
    if (busX100 > s_stats.busPctMaxX100) s_stats.busPctMaxX100 = busX100;
    if (isrX100 > s_stats.isrPctMaxX100) s_stats.isrPctMaxX100 = isrX100;
    if (spiX100 > s_stats.spiIsrPctMaxX100) s_stats.spiIsrPctMaxX100 = spiX100;
    s_isrAll = s_isrSpi = 0u;
    s_winStart = we;
}

void Vmcu_LoadAdvance(uint64_t now)
{
    while (now >= s_winStart + LOAD_WINDOW_NS) close_window();
}
