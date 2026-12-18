#ifndef GPIO_INIT_H
#define GPIO_INIT_H
#include <inttypes.h>
#define Temp_Pin (1U << 3)
#define BUZZER_PIN   (1U << 2)                          // PE2 as the buzzer pin
#define BUZZER_ON()  (GPIO_PORTE_DATA_R |=  BUZZER_PIN) // Turning the buzzer on
#define BUZZER_OFF() (GPIO_PORTE_DATA_R &= ~BUZZER_PIN) //Turning the buzzer off
#define SYSCLK_KHZ 16000u
enum {PORTA , PORTB , PORTC , PORTD , PORTE, PORTF};
enum {closed , open};
//void delayms(uint32_t time);
void Unlock_Port(int a);
int getbit(unsigned long  port , int bit);
void togglebit(volatile unsigned long *port , int bit);
void clrbit(volatile unsigned long *port , int bit);
void setbit(volatile unsigned long *port , int bit);
void GPIO_PORTA_Init(void);
void GPIO_PORTB_Init(void);
void Timer0_Delay_Set(uint32_t ms);
void GPIO_PORTE_Init();
int door_status(void);
#endif 
