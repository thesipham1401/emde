/* DoorLock.h - debounced door switch toggles the lock; the lock LED shows the state */
#ifndef DOORLOCK_H
#define DOORLOCK_H

void DoorLock_Init(void);           /* locked, LED on */
void DoorLock_MainFunction(void);   /* call every 10 ms */

#endif /* DOORLOCK_H */
