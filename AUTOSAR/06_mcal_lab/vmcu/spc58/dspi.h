/* spc58/dspi.h - flavour-internal: the DSPI_0 model, called from spc58.c */
#ifndef VMCU_SPC58_DSPI_H
#define VMCU_SPC58_DSPI_H

#include "../vmcu.h"

void     Dspi_Reset(void);
int      Dspi_OnRead(const volatile void *addr, uint32_t *value);   /* 1 if addr is a DSPI register */
int      Dspi_OnWrite(volatile void *addr, uint32_t v);             /* 1 if addr is a DSPI register */
uint64_t Dspi_NextEvent(void);
void     Dspi_ProcessEvent(uint64_t t);

#endif /* VMCU_SPC58_DSPI_H */
