#include "UART.h"
#include "ADC.h"
#include "Interrupt.h"
#include <stdint.h>
#include <avr/interrupt.h>
#define F_OSC 16000000UL

uint16_t ADC_val;

int main(void)
{
  UART_Init();
  ADC_Init();
  while(1)
    {
      
    }
}
