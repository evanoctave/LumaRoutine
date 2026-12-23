#include "board.h"
#include "heartbeat.h"

int main(void) {
    heartbeat_t heartbeat;
#ifdef QEMU_SMOKE
    unsigned toggles = 0;
#endif

    board_init();
    heartbeat_init(&heartbeat, 500u, board_millis());
    board_console_write("{{project_slug}}: boot\n");

    for (;;) {
        if (heartbeat_poll(&heartbeat, board_millis())) {
            board_led_set(heartbeat.led_on);
            board_console_write(heartbeat.led_on ? "led on\n" : "led off\n");
#ifdef QEMU_SMOKE
            if (++toggles == 4u) {
                board_exit(0);
            }
#endif
        }
        board_idle();
    }
}
