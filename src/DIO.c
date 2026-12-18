#include "DIO.h"
#include "tm4c_cmsis.h"
#include "tm4c123gh6pm.h"
#include <stdint.h>
#include <stdio.h>
#define SYSCLK_HZ 16000000u
#define SYSCLK_KHZ 16000u

volatile int sample_temp = 0;
/*volatile uint64_t timer0_counter = 0;
void PORTF_Init()
{
 SYSCTL_RCGCGPIO_R |= 0x20;
 while((SYSCTL_PRGPIO_R & 0x00000020) == 0){};
 Unlock_Port(PORTF); //Unlocks the port using the key
 GPIO_PORTF_CR_R = 0xF1; //Unlocks all pins of PortF
 GPIO_PORTF_AFSEL_R = 0x00; // no alternate function: plain GPIO
 GPIO_PORTF_PCTL_R = 0x00; // no peripheral selected on any pin
 GPIO_PORTF_AMSEL_R = 0x00;// Digital
 GPIO_PORTF_DIR_R = 0xE; //LEDS as outputs, Switches as inputs
 GPIO_PORTF_PUR_R = 0x11; //Switches are pulled up
 GPIO_PORTF_DEN_R = 0x1F; //Enables all bits as digital input outputs
 if(doorstatus() == open)
 {setbit(&GPIO_PORTF_DATA_R , 3);}
 else{clrbit(&GPIO_PORTF_DATA_R , 3);}
}*/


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

/*void Timer0_Init(uint32_t period_ms){
timer0_counter = 0; 
SYSCTL_RCGCTIMER_R |= 0x01;    // clock TIMER0
while ((SYSCTL_PRTIMER_R & 0x01) == 0) {}
TIMER0_CTL_R = 0X0; //Disable to configure
TIMER0_CFG_R = 0x0; //Using the 32 bits as one Counter 
TIMER0_TAMR_R = 0x2; // Periodic, Counting down
TIMER0_TAILR_R = period_ms * SYSCLK_KHZ - 1; 
TIMER0_TAPR_R = 0; //No prescaler
TIMER0_ICR_R = 0X01; //Restart interrupts at initialization
TIMER0_IMR_R = 0x1; //Enabling the timer interrupt mode (not polling) 
NVIC_EN0_R   |= (1U << 19); // Enabling the interrupt of Timer0 in NVIC
TIMER0_CTL_R |= 0x1; //Enabling the counter 
}
void Timer0A_IRQHandler(void)
{
  if (TIMER0_MIS_R & 0x01) {
     TIMER0_ICR_R = 0x01;
    if(timer0_counter != 0xFFFFFFFFFFFF)
    {
      timer0_counter++;
    }
    else{
      timer0_counter = 0x0; 
    }
  }
}
void Timer0_PeriodSet(uint32_t ms){
  TIMER0_CTL_R  &= ~0x01;
  uint32_t ticks = (ms * SYSCLK_KHZ) - 1u;
  TIMER0_TAILR_R = ticks;
  TIMER0_TAV_R   = ticks;
  TIMER0_ICR_R = 0X01; 
  TIMER0_CTL_R |= 0x1;
}*/

/*volatile uint64_t timer0_counter = 0;
void PORTF_Init()
{
 SYSCTL_RCGCGPIO_R |= 0x20;
 while((SYSCTL_PRGPIO_R & 0x00000020) == 0){};
 Unlock_Port(PORTF); //Unlocks the port using the key
 GPIO_PORTF_CR_R = 0xF1; //Unlocks all pins of PortF
 GPIO_PORTF_AFSEL_R = 0x00; // no alternate function: plain GPIO
 GPIO_PORTF_PCTL_R = 0x00; // no peripheral selected on any pin
 GPIO_PORTF_AMSEL_R = 0x00;// Digital
 GPIO_PORTF_DIR_R = 0xE; //LEDS as outputs, Switches as inputs
 GPIO_PORTF_PUR_R = 0x11; //Switches are pulled up
 GPIO_PORTF_DEN_R = 0x1F; //Enables all bits as digital input outputs
 if(doorstatus() == open)
 {setbit(&GPIO_PORTF_DATA_R , 3);}
 else{clrbit(&GPIO_PORTF_DATA_R , 3);}
}*/


void LM35_Init()

{
SYSCTL_RCGCADC_R |= 0x01;
while ((SYSCTL_PRADC_R & 0x01) == 0) {}

ADC0_ACTSS_R &= ~0x08; //disables SS3 before configuration
ADC0_PC_R &= ~0x0F;
ADC0_PC_R = 0x01;
ADC0_EMUX_R &= ~0xF000;
ADC0_SAC_R = 0x04; //2x hardware samples
ADC0_CTL_R=0x0; //3.3 internal voltage source
ADC0_SSMUX3_R = 0x0;//Connects ADCIN0 to SS3
ADC0_SSCTL3_R = 0x06;//Fires the conversion flag, no differential pins

ADC0_ISC_R = 0x08; // Clear any stale completion flag
ADC0_ACTSS_R |= 0x08; //Enables SS3 after configuration

}
float LM35_ReadTempC(void) {
    ADC0_PSSI_R |= 0x08;                       //  Trigger a conversion on SS3
    while ((ADC0_RIS_R & 0x08) == 0) {}        //  Wait until conversion completes
    uint16_t raw = ADC0_SSFIFO3_R & 0x0FFF;    
    ADC0_ISC_R = 0x08;                         //  Clear completion flag for next read
    
    return (raw * 330.0f) / 4095.0f;           // Convert to Celsius
    
}
