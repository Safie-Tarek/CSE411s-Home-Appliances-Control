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
void delayms(uint32_t time)
{
 time *= 16000u;
 for(volatile int i =0 ; i < time ; i++){}
}
void Unlock_Port(int a )
{
  switch(a)
  {
  case 0: GPIO_PORTA_LOCK_R = 0x4C4F434B; break;
  case 1: GPIO_PORTB_LOCK_R = 0x4C4F434B; break;
  case 2: GPIO_PORTC_LOCK_R = 0x4C4F434B; break;
  case 3: GPIO_PORTD_LOCK_R = 0x4C4F434B; break;
  case 4: GPIO_PORTE_LOCK_R = 0x4C4F434B; break;
  case 5: GPIO_PORTF_LOCK_R = 0x4C4F434B; break;
  }
}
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
void GPIO_PORTB_Init(void) {
  SYSCTL_RCGCGPIO_R |= (1 << 1);            // Enable Port B clock
  while ((SYSCTL_PRGPIO_R & (1 << 1)) == 0); // Wait until Port B is ready

  GPIO_PORTB_AFSEL_R |= 0x03;               // Enable alt function on PB0, PB1
  GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & 0xFFFFFF00) | 0x00000011; // U1Rx, U1Tx
  GPIO_PORTB_DEN_R |= 0x03;                 // Enable digital I/O on PB0, PB1
  GPIO_PORTB_AMSEL_R &= ~0x03;              // Disable analog on PB0, PB1
}
void GPIO_PORTA_Init(void)
{
    SYSCTL_RCGCGPIO_R |= 0x01;              // Enable clock for Port A
    while((SYSCTL_PRGPIO_R & 0x01) == 0){}; // Wait until Port A is ready

    Unlock_Port(PORTA);                     // Unlocks the port using the key
    GPIO_PORTA_CR_R |= PORTA_MASK;          // Allow changes to PA2, PA3, PA4 (0x1C)

    // Configure PA2, PA3, PA4 as standard digital I/O (leaves PA0/PA1 UART0 untouched)
    GPIO_PORTA_AFSEL_R &= ~PORTA_MASK;      // Disable alternate functions on PA2-PA4
    GPIO_PORTA_PCTL_R  &= ~0x000FFF00;      // Clear PCTL nibbles for PA2, PA3, PA4
    GPIO_PORTA_AMSEL_R &= ~PORTA_MASK;      // Disable analog mode on PA2-PA4

    // Pin directions: PA2 & PA3 as outputs (1), PA4 as input (0)
    GPIO_PORTA_DIR_R |= (LAMP_PIN | PLUG_PIN); // Set PA2, PA3 as outputs (0x0C)
    GPIO_PORTA_DIR_R &= ~DOOR_PIN;             // Set PA4 as input

    // Pull-up & Digital Enable
    GPIO_PORTA_PUR_R |= DOOR_PIN;           // Enable internal pull-up on PA4 only
    GPIO_PORTA_DEN_R |= PORTA_MASK;         // Enable digital I/O on PA2, PA3, PA4 (0x1C)

    // Initialize relays to OFF state at startup
    // Note: Most 5V relay modules are active-low (HIGH = OFF, LOW = ON).
    // Change '|=' to '&= ~' below if your relay module is active-high.
    GPIO_PORTA_DATA_R |= (LAMP_PIN | PLUG_PIN);

    // Interrupt configuration for PA4 (Door switch) only
    GPIO_PORTA_IM_R  &= ~PORTA_MASK;        // Mask interrupts on PA2-PA4 during setup
    door_state = door_status(); //initialize door_state
    GPIO_PORTA_IS_R  &= ~DOOR_PIN;          // Edge-triggered on PA4
    GPIO_PORTA_IBE_R |= DOOR_PIN;           // Trigger on both edges (open & close)
    GPIO_PORTA_ICR_R  = DOOR_PIN;           // Clear any prior interrupt flag on PA4
    NVIC_EN0_R       |= 0x01;               // Enable IRQ 0 (GPIO Port A) in NVIC
    GPIO_PORTA_IM_R  |= DOOR_PIN;           // Unmask (enable) interrupt for PA4
}
void GPIO_PORTE_Init()
{
    SYSCTL_RCGCGPIO_R |= (1 << 4);                        //  clock for Port E 
    while ((SYSCTL_PRGPIO_R & (1 << 4)) == 0) {} 
    
    GPIO_PORTE_AFSEL_R |= Temp_Pin; // Enable alternate function on PE3
    GPIO_PORTE_DEN_R &= ~ Temp_Pin;  // Disable digital function on PE3
    GPIO_PORTE_AMSEL_R |= Temp_Pin;
    
    GPIO_PORTE_AFSEL_R &= ~BUZZER_PIN;                    // <<< CHANGED: plain GPIO on PE2 only (PE3 untouched)
    GPIO_PORTE_PCTL_R  &= ~0x00000F00;                    
    GPIO_PORTE_AMSEL_R &= ~BUZZER_PIN;                    // <<< CHANGED: digital, not analog
    
    BUZZER_OFF();                                         // <<< CHANGED: start silent
    GPIO_PORTE_DIR_R   |=  BUZZER_PIN;                    // <<< CHANGED: PE2 is an output
    GPIO_PORTE_DR8R_R  |=  BUZZER_PIN;                    // <<< CHANGED: 8 mA drive so the buzzer is louder
    GPIO_PORTE_DEN_R   |=  BUZZER_PIN;                    // <<< CHANGED
   
}
void GPIOPortA_IRQHandler(void)
{
    if (GPIO_PORTA_MIS_R & 0x10) {
        delayms(50);                          
        GPIO_PORTA_ICR_R = 0x10;
        int new_door_state = door_status();
        door_changed = (door_state == new_door_state)? 0:1;
        door_state = new_door_state; 
        //togglebit(&GPIO_PORTF_DATA_R, 3);
        //printf("Door status: %d , \n Time in seconds: %llu \n " , doorstatus() , timer0_counter);
    }
    
}
/*void GPIO_PORTA_Init(void) {
  SYSCTL_RCGCGPIO_R |= (1 << 0);            // Enable Port A clock
  while ((SYSCTL_PRGPIO_R & (1 << 0)) == 0); // Wait until Port A is ready

  GPIO_PORTA_AFSEL_R |= 0x03;               // Enable alt function on PA0, PA1
  GPIO_PORTA_PCTL_R = (GPIO_PORTA_PCTL_R & 0xFFFFFF00) | 0x00000011; // U0Rx, U0Tx
  GPIO_PORTA_DEN_R |= 0x03;                 // Enable digital I/O on PA0, PA1
  GPIO_PORTA_AMSEL_R &= ~0x03;              // Disable analog on PA0, PA1
}

void GPIO_PORTF_Init(void) {
  SYSCTL_RCGCGPIO_R |= (1 << 5);            // Enable Port F clock
  while ((SYSCTL_PRGPIO_R & (1 << 5)) == 0); // Wait until Port F is ready

  GPIO_PORTF_DIR_R |= (1 << 1) | (1 << 2) | (1 << 3);  // PF1, PF2, PF3 outputs
  GPIO_PORTF_DEN_R |= (1 << 1) | (1 << 2) | (1 << 3);  // Digital enable
  GPIO_PORTF_DATA_R &= ~((1 << 1) | (1 << 2) | (1 << 3)); // LEDs off initially
}*/