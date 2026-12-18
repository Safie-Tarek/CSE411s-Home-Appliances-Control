#ifndef DIO_H
#define DIO_H
#include <inttypes.h>

void SYSTICK_Init(int delay_ms);

void Timer0_Init();
void Timer0_PeriodSet(uint32_t ms);

void LM35_Init();
float LM35_ReadTempC(void);

#endif

