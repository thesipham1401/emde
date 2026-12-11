/* aurix/qspi.h - flavour-internal: the QSPI model (QSPI0..QSPI3), called from aurix.c */
#ifndef VMCU_AURIX_QSPI_H
#define VMCU_AURIX_QSPI_H

#include "../vmcu.h"

void     Qspi_Reset(void);
int      Qspi_OnRead(const volatile void *addr, uint32_t *value);   /* 1 if addr is a QSPI register */
int      Qspi_OnWrite(volatile void *addr, uint32_t v);             /* 1 if addr is a QSPI register */
uint64_t Qspi_NextEvent(void);
void     Qspi_ProcessEvent(uint64_t t);

/* for the register snapshot (tools/snapshot): the last BACONENTRY written with CS = cs on the bench's module; 0 if none */
int      Qspi_LastBacon(uint8_t cs, uint32_t *value);
/* the field tables of the QSPI registers (the dashboard's list and the snapshot's decoding come from the same table):
 * reg is "GLOBALCON", "GLOBALCON1", "ECON", "STATUS", "SSOC", "PISEL" or "BACONENTRY"; writes {"NAME":value,...} into buf */
int      Qspi_DecodeJson(const char *reg, uint32_t value, char *buf, unsigned size);

#endif /* VMCU_AURIX_QSPI_H */
