/*
 * Kernel configuration for QEMU mps2-an385 (Cortex-M3).
 * Every option is described in the FreeRTOS documentation, "Kernel > Configuration".
 * Options not listed here take the defaults from the kernel's include/FreeRTOS.h.
 */
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/* Clock and tick. The mps2-an385 system clock is 25 MHz; the SysTick reload value is derived
 * from these two numbers, so a wrong clock makes every delay wrong by the same factor. */
#define configCPU_CLOCK_HZ 25000000UL
#define configTICK_RATE_HZ 1000U
#define configTICK_TYPE_WIDTH_IN_BITS TICK_TYPE_WIDTH_32_BITS

/* Scheduler. Preemptive: a task made ready preempts any lower-priority task at once.
 * Keep the number of priorities small; each one costs a ready list in RAM. */
#define configUSE_PREEMPTION 1
#define configUSE_TIME_SLICING 1
#define configMAX_PRIORITIES 5
#define configMAX_TASK_NAME_LEN 16

/* Memory. Stack depths are counted in words (4 bytes here), not bytes. All allocation is from
 * one static array managed by heap_4.c. This project allocates only before the scheduler starts. */
#define configMINIMAL_STACK_SIZE 128U
#define configSUPPORT_DYNAMIC_ALLOCATION 1
#define configSUPPORT_STATIC_ALLOCATION 0
#define configTOTAL_HEAP_SIZE (16U * 1024U)

/* Fault detection, implemented in src/hooks.c. Method 2 checks the saved stack pointer and a
 * fill pattern at the end of the stack on each context switch. It can miss an overflow that
 * comes and goes between two switches, so it is a debugging aid, not a guarantee. */
#define configCHECK_FOR_STACK_OVERFLOW 2
#define configUSE_MALLOC_FAILED_HOOK 1
#define configUSE_IDLE_HOOK 0
#define configUSE_TICK_HOOK 0

/* Optional features that are not used yet. Enabling software timers also needs timers.c in the
 * Makefile; mutexes need only the option. */
#define configUSE_TIMERS 0
#define configUSE_MUTEXES 0

#define INCLUDE_vTaskDelay 1
#define INCLUDE_xTaskDelayUntil 1

/* Interrupt priorities. On Cortex-M a LOWER number is a MORE urgent priority, held in the top
 * bits of an 8-bit field. The kernel runs at the least urgent level. Only interrupts whose
 * number is >= the syscall level (equal or less urgent) may call ...FromISR() functions.
 * The mps2-an385 image implements 3 priority bits (confirm in Arm Application Note AN385). */
#define APP_NVIC_PRIO_BITS 3
#define configKERNEL_INTERRUPT_PRIORITY (7 << (8 - APP_NVIC_PRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY (5 << (8 - APP_NVIC_PRIO_BITS))

/* A failed assertion reports its location and stops. Keep it on until you have a reason not to. */
void app_assert_failed(const char *file, int line);
#define configASSERT(x)                                                                            \
    do {                                                                                           \
        if ((x) == 0) {                                                                            \
            app_assert_failed(__FILE__, __LINE__);                                                 \
        }                                                                                          \
    } while (0)

/* Give the port's exception handlers the CMSIS names used by the vector table. */
#define vPortSVCHandler SVC_Handler
#define xPortPendSVHandler PendSV_Handler
#define xPortSysTickHandler SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
