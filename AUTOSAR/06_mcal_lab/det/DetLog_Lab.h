/* DetLog_Lab.h - connects DetLog to the virtual MCU (lab only) */
#ifndef DETLOG_LAB_H
#define DETLOG_LAB_H

void DetLog_Lab_Attach(void);                      /* before Vmcu_Start: its RAM keeps its content over a reset, not without power */
void DetLog_Lab_Boot(void);                        /* first thing in every boot */
void DetLog_Lab_Finish(int argc, char **argv);     /* --detlog <file>: writes the memory of DetLog_Ram for tools/detlog.py */

#endif /* DETLOG_LAB_H */
