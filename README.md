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

## Hardware setup

STM32F411CEU6 Black Pill (flashed and powered over USB-C) and an FT232RL USB-UART adapter, jumper set to 3.3 V. Three wires: adapter RXD to A9 (USART1 TX), adapter TXD to A10 (USART1 RX), GND to G.

![Bench setup](docs/images/01_setup_overview.jpg)

![Wiring between the adapter and the board](docs/images/02_wiring.jpg)

| Black Pill (STM32F411CEU6) | FT232RL adapter |
| --- | --- |
| ![Black Pill close-up](docs/images/03_blackpill_closeup.jpg) | ![FT232RL adapter](docs/images/04_ft232_adapter.jpg) |

![Board running](docs/images/05_blackpill_running.jpg)

![Bench with USB hub](docs/images/06_bench_with_usb_hub.jpg)

## Results on hardware

Tested on an STM32F411CEU6 Black Pill with an FT232RL USB-UART adapter on Fedora Linux.

**Build and flash.** About 13.4 KB of code, flashed over USB DFU.

![Build and DFU flash](docs/images/01_build_and_dfu_flash.png)

**Start-up and logging.** The banner confirms the 100 MHz clock (the baud rate is only right if the PLL is set up correctly). A sample arrives every 500 ms on a fixed schedule, and the software timer posts a status line every 10 s.

![Boot and logging](docs/images/02_boot_and_logging.png)

**`stats` command.** Each task has 1024 B of stack, and 820–900 B of it is still unused. Free heap stays at 10584 B, and the lowest-ever value is the same, so nothing leaks. No received bytes were lost (`rx overruns 0`).

![stats output](docs/images/03_stats_command.png)

**`rate 100` and `pause`.** The sample period changes at run time, and `pause` suspends the sensor task.

![rate set to 100 ms](docs/images/04_rate_100ms.png)

![sampling paused](docs/images/05_pause.png)

### Bug found and fixed: sample burst after resume

The first version showed `dropped 326` after a pause and resume at 100 ms.

![dropped samples before the fix](docs/images/06_bug_dropped_samples.png)

**Cause.** `xTaskDelayUntil` keeps a fixed schedule. After a long suspension, every missed period had already passed, so the task took all the "missed" samples in one burst. The 8-entry log queue overflowed.

**Fix.** `xTaskDelayUntil` returns `pdFALSE` when it did not need to block. In that case the task now restarts its schedule from the current tick instead of catching up:

```c
if (xTaskDelayUntil(&last, pdMS_TO_TICKS(rate_ms)) == pdFALSE)
    last = xTaskGetTickCount();
```

**Result.** The same test now gives `dropped 0`. During the pause, the status lines keep coming every 10 s, which shows that only the sensor task is suspended.

![fix verified](docs/images/07_fix_verified_pause_resume.png)

**Longer run at 100 ms.** 1588 samples, 0 dropped, heap unchanged.

![long run](docs/images/08_long_run_no_drops.png)
