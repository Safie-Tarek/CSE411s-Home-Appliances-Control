#include "timers.h"
#include "tm4c_cmsis.h"
#include "tm4c123gh6pm.h"
#include <stdint.h>
#include <stdio.h>
#define SYSCLK_HZ 16000000u
#define SYSCLK_KHZ 16000u
volatile int sample_temp = 0;

void SYSTICK_Init(int delay_ms){
  NVIC_ST_CTRL_R = 0x4;
  NVIC_ST_RELOAD_R = (SYSCLK_HZ / 1000u) * delay_ms - 1u;
  NVIC_ST_CURRENT_R = 0;
  NVIC_ST_CTRL_R = 0x7;
}
void SysTick_Handler(void)
{
  sample_temp = 1;
  //togglebit(&GPIO_PORTF_DATA_R , 2);
}

void Timer0_Init(){
 
SYSCTL_RCGCTIMER_R |= 0x01;    // clock TIMER0
while ((SYSCTL_PRTIMER_R & 0x01) == 0) {}
TIMER0_CTL_R = 0X0; //Disable to configure
TIMER0_CFG_R = 0x4; //Using the first 16 bits (Timer A)
TIMER0_TAMR_R = 0x1; // One Shot, Counting down
TIMER0_TAPR_R = 249; //Prescaler (To be able to count for 50 ms) 
}

void Timer0_Delay_Set(uint32_t ms){
  TIMER0_CTL_R  &= ~0x01;
  uint32_t ticks = (ms * (SYSCLK_KHZ/250)) - 1u;
  TIMER0_TAILR_R   = ticks;
  TIMER0_CTL_R |= 0x1;
  while(TIMER0_RIS_R == 0){
  }
  TIMER0_ICR_R = 1;
}