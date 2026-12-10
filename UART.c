#include "UART.h"
#include <avr/io.h>
#include <stdint.h>
#define F_CPU 16000000
#define OSC_DIV 1
/****** Private Constants *******/
#define U2X_VALUE (0)  // 0 - regular baud rate, 1 - double baud rate
/****** Register Bit Settings *****/
/****** UCSRA bits *******/
#define MPCM_shift (0)
#define U2X_shift (1)
#define TXC_shift (6)
/****** UCSRB bits *******/
#define TXB8_shift (0)
#define Nine_Data_Bits_B (1<<2)
#define TX_enable (1<<3)
#define RX_enable (1<<4)
#define UDRE_interrupt_enable (1<<5)
#define TX_interrupt_enable (1<<6)
#define RX_interrupt_enable (1<<7)
/****** UCSRC bits *******/
#define Asynchronous (0<<6)
#define Synchronous (1<<6)
#define Master_SPI (3<<6)
#define No_Parity (0<<4)
#define Even_Parity (2<<4)
#define Odd_Parity (3<<4)
#define One_Stop_Bit (0<<3)
#define Two_Stop_Bits (1<<3)
#define Five_Data_Bits (0<<1)
#define Six_Data_Bits (1<<1)
#define Seven_Data_Bits (2<<1)
#define Eight_Data_Bits (3<<1)
#define Nine_Data_Bits_C (3<<1)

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
void UART_Init(uint32_t Baud_Rate)
{
	uint16_t Baud_Rate_Reload;
	UCSR1B = 0;	
	
	Baud_Rate_Reload = (uint16_t)((((F_CPU/OSC_DIV)+(4UL*(2-U2X_VALUE)*Baud_Rate))/(8UL*(2-U2X_VALUE)*Baud_Rate))-1);
	if(0x00U!=Baud_Rate_Reload)
	{
		UBRR1H = (Baud_Rate_Reload / 256);
		UBRR1L = (Baud_Rate_Reload % 256);
		
		UCSR1A = U2X_VALUE<<U2X_shift;
		UCSR1C = Asynchronous|No_Parity|One_Stop_Bit|Eight_Data_Bits;
		UCSR1B = RX_enable|TX_enable;
	}
}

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

void UART_transmit(char c)
{
	while (!(UCSR1A & (1 << 5))) { } // bit 5 = UDRE, transmit buffer empty
    UDR1 = c;
}

void uart_print(const char string_name[])
{
	char temp8;
	uint16_t index;
	temp8=string_name[0];
    index=0;
	while (temp8!=0)
	{
		UART_transmit(temp8);
		index++;
		temp8=string_name[index];
	}
}

