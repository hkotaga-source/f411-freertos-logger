/* Clock, UART and ADC setup for the STM32F411 Black Pill */
#include "stm32f411.h"
#include "board.h"

/* 16 MHz HSI -> PLL -> 100 MHz SYSCLK; APB1 50 MHz, APB2 100 MHz */
void clock_init(void)
{
    RCC_APB1ENR |= (1u << 28);                 /* PWR clock */
    PWR_CR |= (3u << 14);                      /* VOS scale 1 for 100 MHz */

    /* 3 wait states at 100 MHz, prefetch + I/D caches */
    FLASH_ACR = (3u << 0) | (1u << 8) | (1u << 9) | (1u << 10);

    /* PLLM = 16, PLLN = 200, PLLP = 2, source HSI: 16/16*200/2 = 100 MHz */
    RCC_PLLCFGR = (16u << 0) | (200u << 6) | (0u << 16) | (0u << 22) | (4u << 24);
    RCC_CR |= (1u << 24);                      /* PLLON */
    while (!(RCC_CR & (1u << 25)))             /* PLLRDY */
        ;

    /* AHB /1, APB1 /2, APB2 /1, then switch SYSCLK to PLL */
    RCC_CFGR = (RCC_CFGR & ~((0xFu << 4) | (7u << 10) | (7u << 13) | 3u))
             | (4u << 10) | 2u;
    while (((RCC_CFGR >> 2) & 3u) != 2u)       /* SWS = PLL */
        ;
}

void uart_init(void)
{
    RCC_AHB1ENR |= (1u << 0);                  /* GPIOA */
    RCC_APB2ENR |= (1u << 4);                  /* USART1 */

    GPIOA_MODER &= ~((3u << 18) | (3u << 20));
    GPIOA_MODER |=  ((2u << 18) | (2u << 20)); /* PA9, PA10 alternate function */
    GPIOA_PUPDR &= ~(3u << 20);
    GPIOA_PUPDR |=  (1u << 20);                /* pull-up on RX */
    GPIOA_AFRH  &= ~((0xFu << 4) | (0xFu << 8));
    GPIOA_AFRH  |=  ((7u << 4) | (7u << 8));   /* AF7 = USART1 */

    /* USARTDIV = 100 MHz / (16 * 115200) = 54.25 -> mantissa 54, fraction 4 */
    USART1_BRR = (54u << 4) | 4u;

    /* UE, RXNEIE, TE, RE */
    USART1_CR1 = (1u << 13) | (1u << 5) | (1u << 3) | (1u << 2);

    /* Priority 6: below configMAX_SYSCALL_INTERRUPT_PRIORITY (5), so FromISR calls are allowed */
    NVIC_IPR_BYTE(USART1_IRQn) = (6u << 4);
    NVIC_ISER1 = (1u << (USART1_IRQn - 32));
}

void uart_putc_raw(char c)
{
    while (!(USART1_SR & (1u << 7)))           /* TXE */
        ;
    USART1_DR = (uint8_t)c;
}

void adc_temp_init(void)
{
    RCC_APB2ENR |= (1u << 8);                  /* ADC1 */
    ADC_CCR = (ADC_CCR & ~(3u << 16)) | (3u << 16) | (1u << 23);  /* PCLK2/8, TSVREFE */
    ADC1_CR1 = 0;                              /* 12-bit */
    ADC1_SMPR1 = (7u << 24);                   /* channel 18: 480 cycles */
    ADC1_SQR1 = 0;                             /* 1 conversion */
    ADC1_SQR3 = 18;                            /* temperature sensor */
    ADC1_CR2 = (1u << 0);                      /* ADON */
}

uint16_t adc_temp_read_raw(void)
{
    ADC1_CR2 |= (1u << 30);                    /* SWSTART */
    while (!(ADC1_SR & (1u << 1)))             /* EOC */
        ;
    return (uint16_t)(ADC1_DR & 0xFFF);
}

/* Temperature in hundredths of a degree C, from the factory calibration points */
int32_t adc_raw_to_centi_c(uint16_t raw)
{
    int32_t cal1 = TS_CAL1, cal2 = TS_CAL2;
    return 3000 + ((int32_t)raw - cal1) * 8000 / (cal2 - cal1);
}
