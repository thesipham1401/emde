/* aurix/qspi.h - flavour-internal: the QSPI model (QSPI0..QSPI3), called from aurix.c */
#ifndef VMCU_AURIX_QSPI_H
#define VMCU_AURIX_QSPI_H

#include "../vmcu.h"

void     Qspi_Reset(void);
int      Qspi_OnRead(const volatile void *addr, uint32_t *value);   /* 1 if addr is a QSPI register */
int      Qspi_OnWrite(volatile void *addr, uint32_t v);             /* 1 if addr is a QSPI register */
uint64_t Qspi_NextEvent(void);
void     Qspi_ProcessEvent(uint64_t t);

#endif /* VMCU_AURIX_QSPI_H */
