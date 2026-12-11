/* main.c - runs the door-lock application on the virtual MCU.
 * Flags: --events (JSON event stream on stdout), --pace <x> (real-time factor), --max-ms <n> */
#include "App.h"
#include "Board_Cfg.h"
#include "Bench_Cfg.h"
#include "vmcu.h"
#include "Port.h"
#include "Mcu.h"
#include "Gpt.h"
#if BENCH_HAS_SPI   /* SPC58 has no SPI driver (R3b-2) */
#include "Spi.h"
#include "Comms.h"
#endif

int main(int argc, char **argv)
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_SetSpiBench(BENCH_CONFIG);   /* the SPI chips of the variant set (build.py --variant); NULL on SPC58 */
    Vmcu_Start(argc, argv);
    do {                           /* a reset or a power cycle ends the inner loop; Vmcu_Reboot() boots the MCU again */
        /* A real ECU's start-up code clears RAM on every boot, so the drivers' static data (their "initialised"
         * flags and configuration pointers) starts empty. The virtual MCU does not clear the host's RAM: this
         * stands in for that RAM init, the first boot included. */
        Port_Lab_Reset();
        Mcu_Lab_Reset();
        Gpt_Lab_Reset();
#if BENCH_HAS_SPI
        Spi_Lab_Reset();
#endif
        App_Init();
#if BENCH_HAS_SPI
        (void)Comms_Init();   /* E_NOT_OK: a warning says why, and the application runs without SPI traffic */
#endif
        while (Vmcu_Running()) {
            Vmcu_WaitForInterrupt();   /* stand-in for the OS idle loop */
        }
    } while (Vmcu_Reboot());
    return Vmcu_Finish();
}
