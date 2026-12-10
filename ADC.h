#ifndef  _ADC_H
#define  _ADC_H

#include <stdint.h>
/**************************************************************
*   UART_init
*   Inputs: pointer to a UART struct,
*           baud rate value as a 32-bit integer
*   Output: Returns the status of the UART: UART_STATUS_t
**************************************************************
*   Function: Sets the UART registers as defined in the source code
*             These can be changed using the defined constants
*                for each register
*             Calculates and sets the baud rate reload register
*
*   Caution: Does not check the for valid input parameters
***************************************************************/
void ADC_Init(void);

/**************************************************************
*   UART_init
*   Inputs: pointer to a UART struct,
*           baud rate value as a 32-bit integer
*   Output: Returns the status of the UART: UART_STATUS_t
**************************************************************
*   Function: Sets the UART registers as defined in the source code
*             These can be changed using the defined constants
*                for each register
*             Calculates and sets the baud rate reload register
*
*   Caution: Does not check the for valid input parameters
***************************************************************/
void ADC_Read(uint16_t *recvd_val, uint8_t channel);

#endif

