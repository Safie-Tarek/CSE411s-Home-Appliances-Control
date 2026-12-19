#include "lm35.h"
#include "tm4c_cmsis.h"
#include "tm4c123gh6pm.h"
#include <stdint.h>
#include <stdio.h>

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