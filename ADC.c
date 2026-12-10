#include "ADC.h"
#include <avr/io.h>
#include <stdint.h>
#include "direction.h"

#define ADC_DDR DDRA
#define ADC_PORT PORTA
#define ADC_PIN PINA
#define x_PIN_bit (1<<3)
#define y_PIN_bit (1<<4)
#define ADIF_bit (1<<4)
#define MUX_MASK (0x0F)

#define CHANNEL_X  6         // PA6 (ADC6)
#define CHANNEL_Y  7         // PA7 (ADC7)
#define DEADZONE_LOW   450
#define DEADZONE_HIGH  600

void ADC_Init(void)
{
  ADC_DDR = 0x00;
  ADC_PORT = 0x00;
  ADCSRA |= (1<<ADEN)|(1<<ADPS2)|(1<<ADPS1)|(1<<ADPS0); //ADC prescaler = 128 , ADC Enabled
  ADMUX |= (1<<REFS0); //Use AVcc
}

void ADC_Read(uint16_t *recvd_val, uint8_t channel)
{
  uint8_t status;
  uint16_t timeout;
  ADMUX = (ADMUX & ~MUX_MASK) | (channel & MUX_MASK);
  ADCSRA |= (1 << ADSC);
  timeout = 0;
  do
  {
    status = ADCSRA;
    timeout++;
  }while(((status&ADIF_bit)==0)&&(timeout!=0));
  ADCSRA = (ADCSRA & ~((1 << ADIF) | (1 << ADSC))) | (1 << ADIF);
  *recvd_val = ADC;
}

Direction joystick_read()
{
    uint16_t adc_x, adc_y;
    adc_x = ADC_Read(CHANNEL_X);
    adc_y = ADC_Read(CHANNEL_Y);
    if (adc_x > DEADZONE_HIGH)
    {
          return DIR_RIGHT;
    }
    else if (adc_x < DEADZONE_LOW)
    {
           return DIR_LEFT;
    }
    if (adc_y > DEADZONE_HIGH)
    {
          return DIR_UP;
    }
    else if (adc_y < DEADZONE_LOW)
    {
         return DIR_DOWN;
    }
    return DIR_NONE;
}
