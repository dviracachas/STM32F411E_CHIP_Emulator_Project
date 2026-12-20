#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

void timebase_init(void);
void timebase_set_hook(void (*f)(void));
void delay_ms(uint32_t ms);
uint32_t millis(void);
uint32_t ticks60(void);

#endif