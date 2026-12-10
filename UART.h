#ifndef  _UART_H
#define  _UART_H

#include <stdint.h>
/**** Public Constants ********/
typedef enum {UART_NO_ERRORS=0,UART_GOOD_DATA,UART_NO_DATA,FRAME_ERROR,
              OVERRUN_ERROR, PARITY_ERROR,UART_TX_TIMEOUT, UART_BUSY, 
              UART_NOT_READY}UART_STATUS_t;


void UART_Init(uint32_t Baud_Rate);
void UART_transmit(char c);
void uart_print(const char *s);

#endif
