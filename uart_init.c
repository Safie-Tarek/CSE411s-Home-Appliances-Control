#include "tm4c123gh6pm.h"
#include "uart_init.h"
#include <intrinsics.h>
#include "tm4c_cmsis.h"

volatile int command_ready = 0;
volatile char command[32];

void UART1_Init(void) {
  SYSCTL_RCGCUART_R |= (1<<1);             // Enable UART0 clock
  while ((SYSCTL_PRUART_R & (1<<1)) == 0); // Wait until UART0 is ready

  UART1_CTL_R &= ~0x01;                      // Disable UART0 during config
  UART1_IBRD_R = 104;                        // 9600 baud @ 16 MHz
  UART1_FBRD_R = 11;
  UART1_LCRH_R = (0x3 << 5) | (1 << 4);      // 8-bit, no parity, 1 stop, FIFOs enabled
  UART1_IFLS_R |= (1 << 3);//Makes interrupt trigger when FIFO is 1/4 full or more
  UART1_IFLS_R &= ~((1 << 4)|(1 << 5));
  UART1_ICR_R |= ((1 << 4)|(1 << 6)); //clear interrupts
  UART1_IM_R |= ((1 << 4)|(1 << 6)); //Enable recieve-time out and recieve interrupts
  NVIC_EN0_R = (1 << 6);            //Enable for CPU to recieve interrupt from UART0
  UART1_CTL_R = 0x301;                       // Enable UART0, TXE, RXE
}

void print_char(char c){
  while((UART1_FR_R >> 5)&0x1);//Stall while transmitter is full
  UART1_DR_R = c;
}
void print_string(const char *string) {
  while(*string)
    print_char(*(string++));
}

void UART1_IRQHandler(void){
  static int idx = 0;
  char c;
  while(((UART1_FR_R >> 4)&0x1) == 0){ //while recieve fifo isn't empty
    c = UART1_DR_R;
   /* if(c == '\r')
      continue;*/
    if(c == '\n' || c == '\r'){
      if(idx == 0)
        continue;
      command[idx] = '\0';
      idx = 0;
      command_ready = 1;
    }
    else if(idx < 31)
      command[idx++] = c;
  }
}