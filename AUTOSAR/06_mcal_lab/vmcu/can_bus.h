/* can_bus.h - vmcu-internal: the CAN bus as levels only (no frames): one bus per bench, wired-AND.
 * The bus is dominant while any node drives dominant. Nodes add or release a drive now or at a planned
 * time; listeners get each level change with its time. Planned edges run on the vmcu event timeline. */
#ifndef CAN_BUS_H
#define CAN_BUS_H
#include <stdint.h>

#define CANBUS_DOMINANT   0         /* logic 0 on CAN_H - CAN_L (ISO 11898-2) */
#define CANBUS_RECESSIVE  1
#define CANBUS_MAX_NODES      4u
#define CANBUS_MAX_LISTENERS  4u
#define CANBUS_MAX_PLANNED   32u

typedef void (*CanBus_Listener)(uint64_t t, int level);   /* the bus changed to level at time t */

void     CanBus_Reset(void);                          /* idle (recessive), no nodes, listeners or planned edges */
int      CanBus_AddNode(void);                        /* a node id, or -1 if the bus is full */
int      CanBus_AddListener(CanBus_Listener fn);      /* 1 if added */
void     CanBus_Drive(int node, int dominant);        /* the node drives dominant (1) or releases the bus (0) now */
void     CanBus_DriveAt(int node, uint64_t t, int dominant);   /* planned; a time not after now means now; no room (32 planned) drops it: ask CanBus_FreeSlots first */
unsigned CanBus_FreeSlots(void);                      /* planned edges that still fit */
int      CanBus_Level(void);                          /* CANBUS_DOMINANT or CANBUS_RECESSIVE */
uint64_t CanBus_LastEdge(void);                       /* time of the last level change; 0 if none yet */
unsigned CanBus_EdgeCount(void);                      /* level changes since reset */
uint64_t CanBus_NextEvent(void);                      /* UINT64_MAX if none planned */
void     CanBus_ProcessEvent(uint64_t t);             /* applies the planned drives due by t, in time order */

#endif /* CAN_BUS_H */
