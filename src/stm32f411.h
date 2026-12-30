/* Register definitions used by this project (RM0383) */
#ifndef STM32F411_H
#define STM32F411_H
#include <stdint.h>

#define REG(addr)       (*(volatile uint32_t *)(addr))

/* RCC */
#define RCC_BASE        0x40023800
#define RCC_CR          REG(RCC_BASE + 0x00)
#define RCC_PLLCFGR     REG(RCC_BASE + 0x04)
#define RCC_CFGR        REG(RCC_BASE + 0x08)
#define RCC_AHB1ENR     REG(RCC_BASE + 0x30)
#define RCC_APB1ENR     REG(RCC_BASE + 0x40)
#define RCC_APB2ENR     REG(RCC_BASE + 0x44)

/* PWR and FLASH */
#define PWR_CR          REG(0x40007000)
#define FLASH_ACR       REG(0x40023C00)

/* GPIOA */
#define GPIOA_BASE      0x40020000
#define GPIOA_MODER     REG(GPIOA_BASE + 0x00)
#define GPIOA_PUPDR     REG(GPIOA_BASE + 0x0C)
#define GPIOA_AFRH      REG(GPIOA_BASE + 0x24)

/* USART1 */
#define USART1_BASE     0x40011000
#define USART1_SR       REG(USART1_BASE + 0x00)
#define USART1_DR       REG(USART1_BASE + 0x04)
#define USART1_BRR      REG(USART1_BASE + 0x08)
#define USART1_CR1      REG(USART1_BASE + 0x0C)

/* ADC1 */
#define ADC1_BASE       0x40012000
#define ADC1_SR         REG(ADC1_BASE + 0x00)
#define ADC1_CR1        REG(ADC1_BASE + 0x04)
#define ADC1_CR2        REG(ADC1_BASE + 0x08)
#define ADC1_SMPR1      REG(ADC1_BASE + 0x0C)
#define ADC1_SQR1       REG(ADC1_BASE + 0x2C)
#define ADC1_SQR3       REG(ADC1_BASE + 0x34)
#define ADC1_DR         REG(ADC1_BASE + 0x4C)
#define ADC_CCR         REG(0x40012304)

/* Factory temperature calibration (VDDA = 3.3 V) */
#define TS_CAL1         (*(volatile uint16_t *)0x1FFF7A2C)   /* 30 C  */
#define TS_CAL2         (*(volatile uint16_t *)0x1FFF7A2E)   /* 110 C */

/* NVIC */
#define NVIC_ISER1      REG(0xE000E104)
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400 + (n)))
#define USART1_IRQn     37

#endif
