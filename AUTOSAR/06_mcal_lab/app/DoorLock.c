/* DoorLock.c - 10 ms task.
 * The door switch is active low (pull-up, switch to GND). A new switch level is accepted after
 * 3 equal samples in a row (30 ms). Each accepted press toggles the lock.
 * Locked: LED on. Unlocked: LED off, then toggles every 500 ms. */
#include "DoorLock.h"
#include "Dio.h"

#define DEBOUNCE_SAMPLES 3u
#define BLINK_TICKS      50u   /* 50 x 10 ms = 500 ms */

static Dio_LevelType s_stable;   /* debounced switch level */
static uint8         s_count;    /* samples in a row that differ from s_stable */
static boolean       s_locked;
static uint8         s_blink;

void DoorLock_Init(void)
{
    s_stable = STD_HIGH;   /* released */
    s_count = 0u;
    s_locked = TRUE;
    s_blink = 0u;
    Dio_WriteChannel(DioConf_DioChannel_LockLed, STD_HIGH);
}

void DoorLock_MainFunction(void)
{
    Dio_LevelType level;
    /* blink first, so the tick that unlocks does not count towards the first 500 ms */
    if (!s_locked && ++s_blink >= BLINK_TICKS) {
        s_blink = 0u;
        (void)Dio_FlipChannel(DioConf_DioChannel_LockLed);
    }
    level = Dio_ReadChannel(DioConf_DioChannel_DoorSwitch);
    if (level == s_stable) {
        s_count = 0u;
    } else if (++s_count >= DEBOUNCE_SAMPLES) {
        s_stable = level;
        s_count = 0u;
        if (level == STD_LOW) {   /* pressed */
            s_locked = s_locked ? FALSE : TRUE;
            s_blink = 0u;
            Dio_WriteChannel(DioConf_DioChannel_LockLed, s_locked ? STD_HIGH : STD_LOW);
        }
    }
}
