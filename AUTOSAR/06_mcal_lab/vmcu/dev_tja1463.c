/* dev_tja1463.c - the TJA1463 partner node: drives a wake-up pattern on the CAN bus (dev_tja1463.h). */
#include "dev_tja1463.h"

static int s_node = -1;

void DevTja_Init(void) { s_node = CanBus_AddNode(); }

int DevTja_SendPattern(uint64_t dom1_ns, uint64_t rec_ns, uint64_t dom2_ns, uint64_t at_ns)
{
    if (s_node < 0 || CanBus_FreeSlots() < TJA_PATTERN_EDGES) return 0;   /* a pattern is planned whole or not at all: a half pattern would leave the bus dominant */
    CanBus_DriveAt(s_node, at_ns, 1);
    CanBus_DriveAt(s_node, at_ns + dom1_ns, 0);
    CanBus_DriveAt(s_node, at_ns + dom1_ns + rec_ns, 1);
    CanBus_DriveAt(s_node, at_ns + dom1_ns + rec_ns + dom2_ns, 0);
    return 1;
}

void DevTja_SendWup(uint64_t at_ns) { (void)DevTja_SendPattern(TJA_WUP_DOM_NS, TJA_WUP_REC_NS, TJA_WUP_DOM_NS, at_ns); }
