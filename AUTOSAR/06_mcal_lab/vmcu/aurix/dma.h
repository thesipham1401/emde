/* aurix/dma.h - flavour-internal: the DMA model and the lab DMA RAM, called from aurix.c */
#ifndef VMCU_AURIX_DMA_H
#define VMCU_AURIX_DMA_H

#include "../vmcu.h"

void Dma_Reset(void);                                   /* zero the DMA registers and the lab DMA RAM contents (the blocks stay) */
int  Dma_OnWrite(volatile void *addr, uint32_t v);      /* 1 if addr is a DMA register */
void Dma_Request(unsigned ch);                          /* one request (hardware or software) to channel ch: one move */

/* provided by aurix.c: channel ch's hardware requests were just enabled: a waiting request routed to it is retried */
void Aurix_DmaEnabled(unsigned ch);

#endif /* VMCU_AURIX_DMA_H */
