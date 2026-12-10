/* main.c - runs the door-lock application on the virtual MCU.
 * Flags: --events (JSON event stream on stdout), --pace <x> (real-time factor), --max-ms <n> */
#include "App.h"
#include "Board_Cfg.h"
#include "Bench_Cfg.h"
#include "vmcu.h"

int main(int argc, char **argv)
{
    Vmcu_SetBoard(Board_Items, Board_Count);
    Vmcu_SetSpiBench(BENCH_CONFIG);   /* the SPI chips of the variant set (build.py --variant); NULL on SPC58 */
    Vmcu_Start(argc, argv);
    App_Init();
    while (Vmcu_Running()) {
        Vmcu_WaitForInterrupt();   /* stand-in for the OS idle loop */
    }
    return Vmcu_Finish();
}
