#ifndef DIO_H
#define DIO_H
#include <inttypes.h>
//extern volatile uint64_t timer0_counter;
void SYSTICK_Init(int delay_ms);
//void PORTF_Init();
//void PORTA_Init();
void delayms(uint32_t time);
//void Timer0_Init();
//void Timer0_PeriodSet(uint32_t ms);
//void GPIO_PORTF_Init(void);
void LM35_Init();
float LM35_ReadTempC(void);

#endif

