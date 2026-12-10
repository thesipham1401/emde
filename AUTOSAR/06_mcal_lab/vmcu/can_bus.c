/* can_bus.c - the CAN bus: wired-AND of the nodes' dominant drives, edges to the listeners (can_bus.h). */
#include "can_bus.h"
#include "vmcu.h"
#include <string.h>

typedef struct { uint64_t t; uint32_t seq; int8_t node, dominant; uint8_t used; } Planned;

static uint8_t         s_drive[CANBUS_MAX_NODES];     /* each node's drive: 1 = dominant */
static unsigned        s_nodes, s_listeners, s_edges;
static CanBus_Listener s_listener[CANBUS_MAX_LISTENERS];
static Planned         s_plan[CANBUS_MAX_PLANNED];
static uint32_t        s_seq;
static int             s_level;
static uint64_t        s_lastEdge;

void CanBus_Reset(void)
{
    memset(s_drive, 0, sizeof s_drive);
    memset(s_listener, 0, sizeof s_listener);
    memset(s_plan, 0, sizeof s_plan);
    s_nodes = s_listeners = s_edges = 0u;
    s_seq = 0u;
    s_level = CANBUS_RECESSIVE;
    s_lastEdge = 0u;
}

int CanBus_AddNode(void) { return s_nodes < CANBUS_MAX_NODES ? (int)s_nodes++ : -1; }

int CanBus_AddListener(CanBus_Listener fn)
{
    if (fn == NULL || s_listeners >= CANBUS_MAX_LISTENERS) return 0;
    s_listener[s_listeners++] = fn;
    return 1;
}

int CanBus_Level(void) { return s_level; }
uint64_t CanBus_LastEdge(void) { return s_lastEdge; }
unsigned CanBus_EdgeCount(void) { return s_edges; }

static void apply(int node, uint64_t t, int dominant)
{
    unsigned i;
    int level = CANBUS_RECESSIVE;
    if (node < 0 || (unsigned)node >= s_nodes) return;
    s_drive[node] = dominant ? 1u : 0u;
    for (i = 0u; i < s_nodes; i++) if (s_drive[i]) level = CANBUS_DOMINANT;
    if (level == s_level) return;
    s_level = level;
    s_lastEdge = t;
    s_edges++;
    for (i = 0u; i < s_listeners; i++) s_listener[i](t, level);
}

void CanBus_Drive(int node, int dominant) { apply(node, Vmcu_Now(), dominant); }

unsigned CanBus_FreeSlots(void)
{
    unsigned i, n = 0u;
    for (i = 0u; i < CANBUS_MAX_PLANNED; i++) if (!s_plan[i].used) n++;
    return n;
}

void CanBus_DriveAt(int node, uint64_t t, int dominant)
{
    unsigned i;
    if (node < 0 || (unsigned)node >= s_nodes) return;
    for (i = 0u; i < CANBUS_MAX_PLANNED; i++) {
        if (s_plan[i].used) continue;
        s_plan[i].used = 1u;
        s_plan[i].t = t > Vmcu_Now() ? t : Vmcu_Now();
        s_plan[i].seq = s_seq++;
        s_plan[i].node = (int8_t)node;
        s_plan[i].dominant = (int8_t)(dominant ? 1 : 0);
        return;
    }
}

/* the earliest planned edge, ties in planning order; -1 if none */
static int earliest(void)
{
    int best = -1;
    unsigned i;
    for (i = 0u; i < CANBUS_MAX_PLANNED; i++) {
        if (!s_plan[i].used) continue;
        if (best < 0 || s_plan[i].t < s_plan[best].t || (s_plan[i].t == s_plan[best].t && s_plan[i].seq < s_plan[best].seq))
            best = (int)i;
    }
    return best;
}

uint64_t CanBus_NextEvent(void)
{
    int i = earliest();
    return i < 0 ? UINT64_MAX : s_plan[i].t;
}

void CanBus_ProcessEvent(uint64_t t)
{
    int i;
    while ((i = earliest()) >= 0 && s_plan[i].t <= t) {
        Planned p = s_plan[i];
        s_plan[i].used = 0u;
        apply(p.node, p.t, p.dominant);
    }
}
