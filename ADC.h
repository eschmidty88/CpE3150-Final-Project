
void ADC_Init(void)
{
  ADC_DDR = 0x00;
  ADC_PORT = 0x00;
  ADCSRA |= (1<<ADEN)|(1<<ADPS2)|(1<<ADPS1)|(1<<ADPS0); //ADC prescaler = 128 , ADC Enabled
  ADMUX |= (1<<REFS0); //Use AVcc
}

void ADC_Read(uint16_t *recvd_val, uint8_t channel)
