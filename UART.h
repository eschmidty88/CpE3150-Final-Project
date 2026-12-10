#ifndef  _UART_H
#define  _UART_H

/**** Public Constants ********/
typedef enum {UART_NO_ERRORS=0,UART_GOOD_DATA,UART_NO_DATA,FRAME_ERROR,
              OVERRUN_ERROR, PARITY_ERROR,UART_TX_TIMEOUT, UART_BUSY, 
              UART_NOT_READY}UART_STATUS_t;


/***** Public Function prototypes ********/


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
UART_STATUS_t UART_init (volatile UART_t * UART_addr, uint32_t Baud_Rate);

/**************************************************************
*   UART_transmit
*   Inputs: pointer to a UART struct,
*           value to transmit as a char
*   Output: Returns the status of the UART: UART_STATUS_t
**************************************************************
*   Function: Waits for the Data Reg. Empty bit (UDRE)
*             to be set and then places the char to send into
*             the data register (UDR).
*
*   Caution: Will not transmit if TXEN is not set in UART_init
***************************************************************/
UART_STATUS_t UART_transmit(volatile UART_t * UART_addr, char c);

/**************************************************************
*   UART_receive
*   Inputs: pointer to a UART struct,
*           pointer to a variable to store the received value
*   Output: Returns the status of the UART: UART_STATUS_t
**************************************************************
*   Function: Waits for the Received Char bit (RXC)
*             to be set and then reads the char from
*             the data register (UDR).
*
*   Caution: Will not receive if RXEN is not set in UART_init
*            Waits forever until a value is received
***************************************************************/
UART_STATUS_t UART_receive(volatile UART_t * UART_addr, char *rcv_value);

/**************************************************************
*   UART_receive_nb
*   Inputs: pointer to a UART struct,
*           pointer to a variable for the received char
*   Output: Returns the status of the UART: UART_STATUS_t
*           Possible values that indicate:
*           NO_DATA, GOOD_DATA, PARITY_ERROR, FRAME_ERROR, and OVERRUN_ERROR
*          
**************************************************************
*   Function: Waits for the Received Char bit (RXC)
*             to be set and then reads the char from
*             the data register (UDR).
*             The error bits are checked and error bits will be
*             set in the return
*
*   Caution: Will not receive if RXEN is not set in UART_init
*            The return value of UART_NOT_READY is returned           
* 
***************************************************************/

UART_STATUS_t UART_receive_nb(volatile UART_t * UART_addr, char *rcv_value);

#endif
