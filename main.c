#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include "tm4c123gh6pm.h"
#include "uart_init.h"
#include "gpio_init.h"
#include "tm4c_cmsis.h"
#include "lm35.h"
void assert_failed(char const *file, int line) {
    (void)file;
    (void)line;
    while (1) {
    }
}
void process_command(char* cmd);
extern volatile int command_ready;
extern volatile char command[32];
extern volatile int sample_temp;
extern volatile int door_changed;
extern volatile int door_state;
int lamp_state = 0;
int plug_state = 0;
float temp_limit = 30;
float current_temp = 30;
int alarm_state = 0;


int main(void){
  char buf[32];
  GPIO_PORTB_Init();
  UART1_Init();
  Timer0_Init();
  GPIO_PORTA_Init();
  GPIO_PORTE_Init();
  LM35_Init();
  SYSTICK_Init(1000);
  
  while (1) {
    int idx = 0;
    __disable_irq();
    if((!command_ready) && (!sample_temp) && (!door_changed))
      __WFI();
    __enable_irq();
    
    if(command_ready){
      NVIC_DIS0_R = (1 << 6); //Disable UART interrupt temporiralry
      while(command[idx] != '\0' && idx < 31){
        buf[idx] = command[idx];
        idx++;
      } 
      buf[idx] = '\0';
      command_ready = 0;
      NVIC_EN0_R = (1 << 6);   // Re-enable UART1 RX
      process_command(buf);
    }
    if(sample_temp){
      sample_temp = 0;
      current_temp = LM35_ReadTempC();
      char temp_buf[20];
      snprintf(temp_buf, sizeof(temp_buf), "TEMP:%.1f\r\n", current_temp);
      print_string(temp_buf);
      if((current_temp > temp_limit) && !alarm_state){
        alarm_state = 1;
        BUZZER_ON();
        print_string("ALARM:1\r\n");
      }
      else if((current_temp < temp_limit) && alarm_state){
        alarm_state = 0;
        BUZZER_OFF();
        print_string("ALARM:0\r\n");
      }
    }
    if(door_changed){
      door_changed = 0;
      if(door_status())
        print_string("DOOR:OPEN\r\n");
      else
        print_string("DOOR:CLOSED\r\n");
    }
}
}

void process_command(char* cmd){
  char *endptr;
  if (strcmp(cmd, "LAMP:1") == 0) {
      lamp_state = 1;
      //GPIO_PORTF_DATA_R |= (1 << 1);   // Red LED ON (visual test)
      GPIO_PORTA_DATA_R &= ~(1 << 2);
      print_string("ACK:LAMP:1\r\n");
    }
    else if (strcmp(cmd, "LAMP:0") == 0) {
      lamp_state = 0;
      //GPIO_PORTF_DATA_R &= ~(1 << 1);  // Red LED OFF
      GPIO_PORTA_DATA_R |= (1 << 2);
      print_string("ACK:LAMP:0\r\n");
    }
    else if (strcmp(cmd, "PLUG:1") == 0) {
      plug_state = 1;
      //GPIO_PORTF_DATA_R |= (1 << 2);   // Blue LED ON (visual test)
      GPIO_PORTA_DATA_R &= ~(1 << 3);
      print_string("ACK:PLUG:1\r\n");
    }
    else if (strcmp(cmd, "PLUG:0") == 0) {
      plug_state = 0;
      //GPIO_PORTF_DATA_R &= ~(1 << 2);  // Blue LED OFF
      GPIO_PORTA_DATA_R |= (1 << 3);
      print_string("ACK:PLUG:0\r\n");
    }
    else if (strncmp(cmd, "LIMIT:", 6) == 0) {
      long val = strtol(cmd + 6, &endptr, 10);

      if (cmd[6] != '\0' && *endptr == '\0') {
        temp_limit = (float)val;
        print_string("ACK:");
        print_string(cmd);
        print_string("\r\n");
      } else {
        print_string("Invalid command\r\n");
      }
    }
    else if (strcmp(cmd, "STATUS?") == 0) {
      char temp_buf[20];
      snprintf(temp_buf, sizeof(temp_buf), "TEMP:%.1f\r\n", current_temp);
      print_string("ACK:STATUS?\r\n");
      print_string(lamp_state ? "LAMP:1\r\n" : "LAMP:0\r\n");
      print_string(plug_state ? "PLUG:1\r\n" : "PLUG:0\r\n");
      print_string(door_state ? "DOOR:OPEN\r\n" : "DOOR:CLOSED\r\n");
      print_string(temp_buf);
      print_string((alarm_state) ? "ALARM:1\r\n" : "ALARM:0\r\n");
    }
    else {
      print_string("Invalid command\r\n");
    }
  }

