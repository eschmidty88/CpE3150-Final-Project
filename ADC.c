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
#define DEADZONE_LOW   200
#define DEADZONE_HIGH  475

void ADC_Init(void)
{
  ADC_DDR = 0x00;
  ADC_PORT = 0x00;
  ADCSRA |= (1<<ADEN)|(1<<ADPS2)|(1<<ADPS1)|(1<<ADPS0); //ADC prescaler = 128 , ADC Enabled
  ADMUX |= (1<<REFS0); //Use AVcc
}

uint16_t ADC_Read(uint8_t channel)
{
    uint16_t timeout = 0;
    ADMUX = (ADMUX & ~MUX_MASK) | (channel & MUX_MASK);
    ADCSRA |= (1 << ADSC);                              // Start single conversion
    while ((ADCSRA & (1 << ADSC)) && (++timeout != 0));
    return ADC;                                         // Read 10-bit result (ADCL then ADCH)
}

// Current joystick position, with no repeat protection
static Direction read_raw(void)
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

// Returns one direction per push, then DIR_NONE until the stick is re-centered
Direction joystick_read(void)
{
    static uint8_t ready = 1;
    Direction d = read_raw();

    if (d == DIR_NONE)
    {
        ready = 1;
        return DIR_NONE;
    }
    if (!ready)
    {
        return DIR_NONE;
    }
    ready = 0;
    return d;
}
