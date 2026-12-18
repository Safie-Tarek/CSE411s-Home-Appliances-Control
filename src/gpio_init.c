#include "tm4c123gh6pm.h"
#include "gpio_init.h"
#define LAMP_PIN   (1U << 2)  // PA2: Lamp relay IN
#define PLUG_PIN   (1U << 3)  // PA3: Plug relay IN
#define DOOR_PIN   (1U << 4)  // PA4: Magnetic door switch
#define PORTA_MASK (LAMP_PIN | PLUG_PIN | DOOR_PIN) // 0x1C

volatile int door_changed = 0;
volatile int door_state;

int door_status(){
  return (getbit(GPIO_PORTA_DATA_R , 4)) ? open : closed;
}

/*void delayms(uint32_t time)
{
 time *= 16000u;
 for(volatile int i =0 ; i < time ; i++){}
}*/

int getbit(unsigned long  port , int bit)
{
 return ((port >> bit) & 0x1);
}
void togglebit(volatile unsigned long *port , int bit)
{
 *port ^= (1<<bit);
}
void clrbit(volatile unsigned long *port , int bit)
{
 *port &= ~(1<<bit);
}
void setbit(volatile unsigned long *port , int bit)
{
 *port |= (1<<bit);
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
void GPIO_PORTB_Init(void) {
  SYSCTL_RCGCGPIO_R |= (1 << 1);            // Enables Port B clock
  while ((SYSCTL_PRGPIO_R & (1 << 1)) == 0); // Waits until Port B is ready

  GPIO_PORTB_AFSEL_R |= 0x03;               // Enables alt function on PB0, PB1
  GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & 0xFFFFFF00) | 0x00000011; // U1Rx, U1Tx
  GPIO_PORTB_DEN_R |= 0x03;                 // Enables digital I/O on PB0, PB1
  GPIO_PORTB_AMSEL_R &= ~0x03;              // Disables analog on PB0, PB1
}
void GPIO_PORTA_Init(void)
{
    SYSCTL_RCGCGPIO_R |= 0x01;              // Enables clock for Port A
    while((SYSCTL_PRGPIO_R & 0x01) == 0){}; // Waits until Port A is ready
     
    GPIO_PORTA_AFSEL_R &= ~PORTA_MASK;      // Disables alternate functions on PA2,PA3 and PA4
    GPIO_PORTA_AMSEL_R &= ~PORTA_MASK;      // Disables analog mode on PA2,PA3 and PA4

    GPIO_PORTA_DIR_R |= (LAMP_PIN | PLUG_PIN); // Sets PA2, PA3 as outputs 
    GPIO_PORTA_DIR_R &= ~DOOR_PIN;             // Sets PA4 as input (The door sensor)

    GPIO_PORTA_PUR_R |= DOOR_PIN;           // Enables internal pull-up on PA4 
    GPIO_PORTA_DEN_R |= PORTA_MASK;         // Enables digital Input output on PA2, PA3, PA4 
   
    GPIO_PORTA_DATA_R |= (LAMP_PIN | PLUG_PIN);   // Initialize relays to OFF state at startup

    // Interrupt configuration for PA4 (Door switch) only
    GPIO_PORTA_IM_R  &= ~PORTA_MASK;        // Masks interrupts during setup
    door_state = door_status(); //initializes door_state
    GPIO_PORTA_IS_R  &= ~DOOR_PIN;          // Setting the door interrupt to work as edge triggered
    GPIO_PORTA_IBE_R |= DOOR_PIN;           // Trigger on both edges (open and close)
    GPIO_PORTA_ICR_R  = DOOR_PIN;           // Clear the interrupt flag on PA4
    NVIC_EN0_R       |= 0x01;               // Enable IRQ 0 (GPIO Port A) in NVIC
    GPIO_PORTA_IM_R  |= DOOR_PIN;           // Unmask (enable) interrupt for PA4
}
void GPIO_PORTE_Init()
{
    SYSCTL_RCGCGPIO_R |= (1 << 4);                        //  clock for Port E 
    while ((SYSCTL_PRGPIO_R & (1 << 4)) == 0) {} 
    
    GPIO_PORTE_AFSEL_R |= Temp_Pin; // Enable alternate function on PE3 (For the Temperature ADC)
    GPIO_PORTE_DEN_R &= ~ Temp_Pin;  // Disable digital function on PE3
    GPIO_PORTE_AMSEL_R |= Temp_Pin; 
    
    GPIO_PORTE_AFSEL_R &= ~BUZZER_PIN;                    // plain GPIO on PE2 
    GPIO_PORTE_AMSEL_R &= ~BUZZER_PIN;                    
    
    BUZZER_OFF();                                         
    GPIO_PORTE_DIR_R   |=  BUZZER_PIN;                    // PE2 setting PE2 as output for the buzzer                   
    GPIO_PORTE_DEN_R   |=  BUZZER_PIN;                    // Enabling PE2
}
void GPIOPortA_IRQHandler(void)
{
    if (GPIO_PORTA_MIS_R & 0x10) {
        Timer0_Delay_Set(50);                          
        GPIO_PORTA_ICR_R = 0x10;
        int new_door_state = door_status();
        door_changed = (door_state == new_door_state)? 0:1;
        door_state = new_door_state; 
        //togglebit(&GPIO_PORTF_DATA_R, 3);
        //printf("Door status: %d , \n Time in seconds: %llu \n " , doorstatus() , timer0_counter);
    }
    
}
