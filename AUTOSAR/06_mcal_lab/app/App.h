/* App.h - door-lock application: start-up and the 10 ms Gpt notification */
#ifndef APP_H
#define APP_H

void App_Init(void);                  /* clocks, Port, Gpt; starts the 10 ms task */
void App_Gpt10msNotification(void);   /* configured as GptNotification of channel Task10ms */

#endif /* APP_H */
