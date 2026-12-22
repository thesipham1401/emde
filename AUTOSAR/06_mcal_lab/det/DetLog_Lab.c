/* DetLog_Lab.c - connects DetLog to the virtual MCU (lab only) */
#include "DetLog_Lab.h"
#include "DetLog.h"
#include <stdio.h>
#include <string.h>

void DetLog_Lab_Attach(void)
{
    Vmcu_NoInitRam(&DetLog_Ram, sizeof DetLog_Ram);
}

void DetLog_Lab_Boot(void)
{
    DetLog_Lab_Reset();
    DetLog_Init(Vmcu_ResetStatus());
}

void DetLog_Lab_Finish(int argc, char **argv)
{
    int i;
    for (i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "--detlog") == 0) {
            DetLog_RamType copy = DetLog_Ram;
            FILE *f = fopen(argv[i + 1], "wb");
            if (f == NULL) { fprintf(stderr, "--detlog: cannot write %s\n", argv[i + 1]); return; }
            (void)fwrite(&copy, sizeof copy, 1u, f);
            (void)fclose(f);
        }
    }
}
