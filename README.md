# FreeRTOS temperature logger on STM32F411

FreeRTOS application for the STM32F411CEU6 Black Pill, written at register
level (no HAL, no CubeMX). It samples the chip's internal temperature sensor,
logs the readings over UART and takes commands typed in a serial terminal.

## Design

| Part | Priority | Job |
| ---- | -------- | --- |
| sensor task | 3 | reads ADC1 channel 18 (temperature sensor) at a set period with `xTaskDelayUntil`, sends each sample to the log queue |
| logger task | 2 | the only consumer of the log queue; prints samples and status lines |
| command task | 1 | builds a line from received bytes and runs commands |
| stats timer | timer task | software timer, posts a status message to the log queue every 10 s |
| USART1 interrupt | NVIC 6 | puts each received byte into a queue with `xQueueSendFromISR` |

- One mutex guards the UART, so lines from different tasks never mix.
- The sensor task never blocks on a full queue; if the logger falls behind,
  the sample is counted as dropped.
- Stack overflow (method 2) and malloc-failure hooks print a message and stop.

Clock: 16 MHz HSI → PLL → 100 MHz (VOS scale 1, 3 flash wait states),
APB1 50 MHz, APB2 100 MHz. USART1 at 115200 8N1 on PA9/PA10.

Temperature is calculated from the factory calibration values TS_CAL1 (30 °C)
and TS_CAL2 (110 °C). It is the die temperature, so it reads a few degrees
above room temperature.

## Commands

```
help          list commands
rate <ms>     sample period, 50..5000
pause         suspend the sensor task
resume        resume it
stats         uptime, sample and drop counters, heap and stack usage
```

## Wiring (USB-UART adapter at 3.3 V)

| Adapter | Black Pill |
| ------- | ---------- |
| RX      | A9         |
| TX      | A10        |
| GND     | G          |

## Build and flash

Needs `arm-none-eabi-gcc`, `git` and `dfu-util`. The first `make` downloads the
FreeRTOS kernel (V11.1.0) from GitHub.

1. Hold BOOT0, tap NRST, release BOOT0 (USB DFU mode).
2. `make flash`
3. `picocom -b 115200 /dev/ttyUSB0`
