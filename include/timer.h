#ifndef TG11_TIMER_H
#define TG11_TIMER_H

void timer_init(void);
void timer_tick_handle_irq(void);
int  timer_end_of_interrupt(void); /* 0 if the tick came through the PIC */
unsigned long timer_ticks(void);

#endif
