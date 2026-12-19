
#ifndef TIMERS_H
#define TIMERS_H
#include <inttypes.h>
void SYSTICK_Init(int delay_ms);
void Timer0_Init();
void Timer0_Delay_Set(uint32_t ms);

#endif