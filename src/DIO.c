#include "DIO.h"
#include "tm4c_cmsis.h"
#include "tm4c123gh6pm.h"
#include <stdint.h>
#include <stdio.h>
#define SYSCLK_HZ 16000000u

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
