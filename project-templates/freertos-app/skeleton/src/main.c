/*
 * Example application: a producer sends numbered messages through a queue, a consumer prints
 * them. After MESSAGE_COUNT messages the program exits so that a test can check it. Replace
 * the loop bound with for (;;) in a real product.
 */
#include <stddef.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "board.h"
#include "sequence.h"

#define QUEUE_LENGTH 4U
#define SEND_PERIOD_MS 100U
#define RECEIVE_TIMEOUT_MS 1000U
#define MESSAGE_COUNT 10U

/* The consumer is more urgent, so the queue is drained as soon as something arrives. */
#define PRODUCER_PRIORITY (tskIDLE_PRIORITY + 1U)
#define CONSUMER_PRIORITY (tskIDLE_PRIORITY + 2U)

static void producer_task(void *parameters) {
    QueueHandle_t queue = parameters;
    TickType_t last_wake = xTaskGetTickCount();

    for (uint32_t sequence = 0U;; sequence++) {
        /* Never block the periodic task: a full queue drops the message, and the consumer
         * sees the gap in the numbering. */
        (void)xQueueSend(queue, &sequence, 0U);
        (void)xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SEND_PERIOD_MS));
    }
}

static void consumer_task(void *parameters) {
    QueueHandle_t queue = parameters;
    struct sequence_tracker tracker = {0};
    uint32_t total_missed = 0U;

    /* This is the only task that writes to the console, so no lock is needed. */
    for (uint32_t count = 0U; count < MESSAGE_COUNT; count++) {
        uint32_t sequence = 0U;

        if (xQueueReceive(queue, &sequence, pdMS_TO_TICKS(RECEIVE_TIMEOUT_MS)) != pdPASS) {
            board_panic("no message within the timeout");
        }
        total_missed += sequence_update(&tracker, sequence);
        board_write("received ");
        board_write_u32(sequence);
        board_write(" at tick ");
        board_write_u32((uint32_t)xTaskGetTickCount());
        board_write("\n");
    }
    board_write("done: ");
    board_write_u32(MESSAGE_COUNT);
    board_write(" messages, ");
    board_write_u32(total_missed);
    board_write(" missed\n");
    board_exit(total_missed == 0U ? BOARD_EXIT_OK : BOARD_EXIT_PANIC);
}

#if defined(APP_FAULT_STACK)
/* Test only: uses more stack than it was given, then blocks so that the kernel checks it. */
static void overflowing_task(void *parameters) {
    volatile uint8_t too_big[configMINIMAL_STACK_SIZE * sizeof(StackType_t)];

    (void)parameters;
    too_big[sizeof too_big - 1U] = 1U;
    vTaskDelay(1U);
    (void)too_big[sizeof too_big - 1U];
    board_panic("stack overflow was not detected");
}
#endif

int main(void) {
    board_init();
    board_write("{{project_slug}}: starting\n");

    QueueHandle_t queue = xQueueCreate(QUEUE_LENGTH, sizeof(uint32_t));
    configASSERT(queue != NULL);

    BaseType_t created = xTaskCreate(producer_task, "producer", configMINIMAL_STACK_SIZE, queue,
                                     PRODUCER_PRIORITY, NULL);
    configASSERT(created == pdPASS);
    created = xTaskCreate(consumer_task, "consumer", 2U * configMINIMAL_STACK_SIZE, queue,
                          CONSUMER_PRIORITY, NULL);
    configASSERT(created == pdPASS);

#if defined(APP_FAULT_MALLOC)
    (void)pvPortMalloc(configTOTAL_HEAP_SIZE); /* Test only: cannot succeed. */
#elif defined(APP_FAULT_STACK)
    created = xTaskCreate(overflowing_task, "overflow", configMINIMAL_STACK_SIZE, NULL,
                          CONSUMER_PRIORITY + 1U, NULL);
    configASSERT(created == pdPASS);
#endif

    vTaskStartScheduler();
    board_panic("scheduler returned"); /* Only if the idle task could not be created. */
}
