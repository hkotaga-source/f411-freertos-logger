/*
 * FreeRTOS temperature logger on STM32F411CEU6 (Black Pill)
 *
 * sensor task  : samples the internal temperature sensor at a set rate,
 *                sends each sample to the log queue
 * logger task  : the only task that prints samples; reads the log queue
 * command task : reads lines typed on the UART (bytes come in through the
 *                USART1 interrupt and a queue) and runs simple commands
 * stats timer  : software timer, posts a status message every 10 s
 *
 * All UART output goes through log_lock(), a mutex, so lines never mix.
 */
#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "timers.h"
#include "board.h"
#include "stm32f411.h"

#define RATE_MIN_MS     50
#define RATE_MAX_MS     5000

typedef enum { MSG_SAMPLE, MSG_STATUS } msg_type_t;

typedef struct {
    msg_type_t type;
    TickType_t tick;
    uint16_t   raw;
    int32_t    centi_c;
} log_msg_t;

static QueueHandle_t     log_q;
static QueueHandle_t     rx_q;
static SemaphoreHandle_t uart_mutex;
static TaskHandle_t      sensor_task_h, logger_task_h, cmd_task_h;

static volatile uint32_t rate_ms = 500;
static volatile uint32_t samples, dropped, rx_overruns;

/* ---------- UART output (callers hold the mutex) ---------- */

static void out_str(const char *s)
{
    while (*s)
        uart_putc_raw(*s++);
}

static void out_u32(uint32_t v)
{
    char buf[11];
    int i = 0;
    do {
        buf[i++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (i)
        uart_putc_raw(buf[--i]);
}

/* prints hundredths as e.g. -1.05 or 36.40 */
static void out_centi(int32_t v)
{
    if (v < 0) {
        uart_putc_raw('-');
        v = -v;
    }
    out_u32((uint32_t)v / 100);
    uart_putc_raw('.');
    uart_putc_raw((char)('0' + (v / 10) % 10));
    uart_putc_raw((char)('0' + v % 10));
}

static void log_lock(void)   { xSemaphoreTake(uart_mutex, portMAX_DELAY); }
static void log_unlock(void) { xSemaphoreGive(uart_mutex); }

/* ---------- USART1 receive interrupt ---------- */

void USART1_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    uint32_t sr = USART1_SR;

    if (sr & ((1u << 5) | (1u << 3))) {        /* RXNE or ORE: reading DR clears both */
        char c = (char)(USART1_DR & 0xFF);
        if (sr & (1u << 3))
            rx_overruns++;
        if (xQueueSendFromISR(rx_q, &c, &woken) != pdPASS)
            rx_overruns++;
    }
    portYIELD_FROM_ISR(woken);
}

/* ---------- tasks ---------- */

static void sensor_task(void *arg)
{
    (void)arg;
    TickType_t last = xTaskGetTickCount();

    for (;;) {
        log_msg_t m;
        m.type    = MSG_SAMPLE;
        m.tick    = xTaskGetTickCount();
        m.raw     = adc_temp_read_raw();
        m.centi_c = adc_raw_to_centi_c(m.raw);
        samples++;

        if (xQueueSend(log_q, &m, 0) != pdPASS)
            dropped++;                          /* logger fell behind */

        /* pdFALSE means the deadline had already passed (e.g. after pause/resume):
         * restart the schedule from now instead of firing catch-up samples */
        if (xTaskDelayUntil(&last, pdMS_TO_TICKS(rate_ms)) == pdFALSE)
            last = xTaskGetTickCount();
    }
}

static void logger_task(void *arg)
{
    (void)arg;
    log_msg_t m;

    for (;;) {
        xQueueReceive(log_q, &m, portMAX_DELAY);
        log_lock();
        if (m.type == MSG_SAMPLE) {
            out_str("[");
            out_u32((uint32_t)m.tick);
            out_str(" ms] temp ");
            out_centi(m.centi_c);
            out_str(" C  raw ");
            out_u32(m.raw);
            out_str("\r\n");
        } else {
            out_str("[");
            out_u32((uint32_t)m.tick);
            out_str(" ms] status: samples ");
            out_u32(samples);
            out_str(", dropped ");
            out_u32(dropped);
            out_str(", free heap ");
            out_u32((uint32_t)xPortGetFreeHeapSize());
            out_str(" B\r\n");
        }
        log_unlock();
    }
}

static int str_eq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int starts_with(const char *s, const char *p)
{
    while (*p)
        if (*s++ != *p++)
            return 0;
    return 1;
}

static int parse_u32(const char *s, uint32_t *out)
{
    uint32_t v = 0;
    if (*s < '0' || *s > '9')
        return 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + (uint32_t)(*s++ - '0');
    if (*s)
        return 0;
    *out = v;
    return 1;
}

static void print_stack(const char *name, TaskHandle_t h)
{
    out_str("  ");
    out_str(name);
    out_str(" stack left: ");
    out_u32((uint32_t)uxTaskGetStackHighWaterMark(h) * 4);
    out_str(" B\r\n");
}

static void run_command(const char *line)
{
    uint32_t v;

    log_lock();
    if (str_eq(line, "help")) {
        out_str("commands:\r\n"
                "  rate <ms>  sample period, 50..5000\r\n"
                "  pause      stop sampling\r\n"
                "  resume     start sampling again\r\n"
                "  stats      counters, heap and stack usage\r\n");
    } else if (starts_with(line, "rate ")) {
        if (parse_u32(line + 5, &v) && v >= RATE_MIN_MS && v <= RATE_MAX_MS) {
            rate_ms = v;
            out_str("rate set to ");
            out_u32(v);
            out_str(" ms\r\n");
        } else {
            out_str("rate must be 50..5000 ms\r\n");
        }
    } else if (str_eq(line, "pause")) {
        vTaskSuspend(sensor_task_h);
        out_str("sampling paused\r\n");
    } else if (str_eq(line, "resume")) {
        vTaskResume(sensor_task_h);
        out_str("sampling resumed\r\n");
    } else if (str_eq(line, "stats")) {
        out_str("uptime ");
        out_u32((uint32_t)xTaskGetTickCount());
        out_str(" ms, rate ");
        out_u32(rate_ms);
        out_str(" ms\r\n  samples ");
        out_u32(samples);
        out_str(", dropped ");
        out_u32(dropped);
        out_str(", rx overruns ");
        out_u32(rx_overruns);
        out_str("\r\n  free heap ");
        out_u32((uint32_t)xPortGetFreeHeapSize());
        out_str(" B, lowest ever ");
        out_u32((uint32_t)xPortGetMinimumEverFreeHeapSize());
        out_str(" B\r\n");
        print_stack("sensor", sensor_task_h);
        print_stack("logger", logger_task_h);
        print_stack("cmd   ", cmd_task_h);
    } else if (line[0]) {
        out_str("unknown command, type help\r\n");
    }
    out_str("> ");
    log_unlock();
}

static void cmd_task(void *arg)
{
    (void)arg;
    char line[32];
    unsigned len = 0;
    char c;

    for (;;) {
        xQueueReceive(rx_q, &c, portMAX_DELAY);

        if (c == '\r' || c == '\n') {
            if (c == '\n' && len == 0)
                continue;                       /* second half of CR LF */
            line[len] = '\0';
            log_lock();
            out_str("\r\n");
            log_unlock();
            run_command(line);
            len = 0;
        } else if ((c == 0x7F || c == '\b') && len > 0) {
            len--;
            log_lock();
            out_str("\b \b");
            log_unlock();
        } else if (c >= ' ' && c < 0x7F && len < sizeof(line) - 1) {
            line[len++] = c;
            log_lock();
            uart_putc_raw(c);                   /* echo */
            log_unlock();
        }
    }
}

static void stats_timer_cb(TimerHandle_t t)
{
    (void)t;
    log_msg_t m = { .type = MSG_STATUS, .tick = xTaskGetTickCount() };
    xQueueSend(log_q, &m, 0);                   /* never block in a timer callback */
}

/* ---------- error hooks ---------- */

void fatal_error(const char *msg)
{
    __asm volatile ("cpsid i");
    const char *p = "\r\nFATAL: ";
    while (*p)
        uart_putc_raw(*p++);
    while (*msg)
        uart_putc_raw(*msg++);
    uart_putc_raw('\r');
    uart_putc_raw('\n');
    for (;;)
        ;
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    fatal_error(name);
}

void vApplicationMallocFailedHook(void)
{
    fatal_error("malloc failed");
}

/* ---------- main ---------- */

int main(void)
{
    clock_init();

    /* queues first: the UART interrupt writes to rx_q as soon as it is enabled */
    log_q      = xQueueCreate(8, sizeof(log_msg_t));
    rx_q       = xQueueCreate(64, sizeof(char));
    uart_mutex = xSemaphoreCreateMutex();

    uart_init();
    adc_temp_init();
    configASSERT(log_q && rx_q && uart_mutex);

    out_str("\r\nSTM32F411 FreeRTOS temperature logger, 100 MHz\r\n"
            "type help for commands\r\n> ");

    xTaskCreate(sensor_task, "sensor", 256, NULL, 3, &sensor_task_h);
    xTaskCreate(logger_task, "logger", 256, NULL, 2, &logger_task_h);
    xTaskCreate(cmd_task,    "cmd",    256, NULL, 1, &cmd_task_h);

    TimerHandle_t t = xTimerCreate("stats", pdMS_TO_TICKS(10000), pdTRUE, NULL, stats_timer_cb);
    configASSERT(t);
    xTimerStart(t, 0);

    vTaskStartScheduler();
    fatal_error("scheduler returned");
    return 0;
}
