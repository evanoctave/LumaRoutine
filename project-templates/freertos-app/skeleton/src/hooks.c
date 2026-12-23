/*
 * Called by the kernel when something is wrong. Each one reports and stops: continuing with a
 * corrupted stack or a missing object only moves the failure somewhere harder to find.
 */
#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"

#include "board.h"

/* The signature is fixed by the kernel, so pcTaskName cannot be made const. */
/* cppcheck-suppress constParameterPointer */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName) {
    (void)xTask;
    taskDISABLE_INTERRUPTS();
    board_write("FATAL: stack overflow in task ");
    board_write(pcTaskName);
    board_write("\n");
    board_exit(BOARD_EXIT_STACK_OVERFLOW);
}

void vApplicationMallocFailedHook(void) {
    taskDISABLE_INTERRUPTS();
    board_write("FATAL: kernel heap allocation failed\n");
    board_exit(BOARD_EXIT_MALLOC_FAILED);
}

void app_assert_failed(const char *file, int line) {
    taskDISABLE_INTERRUPTS();
    board_write("FATAL: assertion failed at ");
    board_write(file);
    board_write(":");
    board_write_u32((uint32_t)line);
    board_write("\n");
    board_exit(BOARD_EXIT_ASSERT);
}
