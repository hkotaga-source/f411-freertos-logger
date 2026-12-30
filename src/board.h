#ifndef BOARD_H
#define BOARD_H
#include <stdint.h>

void clock_init(void);
void uart_init(void);
void uart_putc_raw(char c);
void adc_temp_init(void);
uint16_t adc_temp_read_raw(void);
int32_t adc_raw_to_centi_c(uint16_t raw);

#endif
