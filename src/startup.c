/* Startup for STM32F411: vector table, Reset_Handler, FPU enable */
#include <stdint.h>

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
extern int main(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void) WEAK;
void HardFault_Handler(void) WEAK;
void MemManage_Handler(void) WEAK;
void BusFault_Handler(void) WEAK;
void UsageFault_Handler(void) WEAK;
void SVC_Handler(void) WEAK;
void DebugMon_Handler(void) WEAK;
void PendSV_Handler(void) WEAK;
void SysTick_Handler(void) WEAK;
void USART1_IRQHandler(void) WEAK;

#define USART1_IRQn 37

__attribute__((section(".isr_vector"), used))
void (* const vector_table[16 + USART1_IRQn + 1])(void) = {
    [0]  = (void (*)(void))&_estack,
    [1]  = Reset_Handler,
    [2]  = NMI_Handler,
    [3]  = HardFault_Handler,
    [4]  = MemManage_Handler,
    [5]  = BusFault_Handler,
    [6]  = UsageFault_Handler,
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,
    [16 + USART1_IRQn] = USART1_IRQHandler,
};

#define SCB_CPACR (*(volatile uint32_t *)0xE000ED88)

void Reset_Handler(void)
{
    /* Full access to CP10/CP11 (FPU) before any float code runs */
    SCB_CPACR |= (0xFu << 20);
    __asm volatile ("dsb\n isb");

    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata)
        *dst++ = *src++;
    for (dst = &_sbss; dst < &_ebss; dst++)
        *dst = 0;

    main();
    for (;;)
        ;
}

void Default_Handler(void)
{
    for (;;)
        ;
}
