/* Tests for the loader's command processor. Do not edit - fix the code under src/. */
#include "harness.h"

#include "loader.h"
#include "proto.h"

static loader_t loader;
static loader_t before;

static uint8_t send(uint8_t cmd, const uint8_t *p, size_t n, reply_t *r)
{
    return loader_dispatch(&loader, cmd, p, n, r);
}

static void load_page(uint8_t fill)
{
    uint8_t chunk[LOADER_CHUNK_MAX + 1u];
    reply_t r;

    memset(chunk, fill, sizeof chunk);
    for (unsigned off = 0; off < LOADER_PAGE_SIZE; off += LOADER_CHUNK_MAX) {
        chunk[0] = (uint8_t)off;
        CHECK_INT(LOADER_OK, send(LOADER_CMD_LOAD, chunk, sizeof chunk, &r));
    }
}

static void program_one_page(void)
{
    const uint8_t page = 2;
    reply_t       r;

    loader_init(&loader);
    CHECK_INT(LOADER_OK, send(LOADER_CMD_ERASE, &page, 1, &r));
    load_page(0x5A);
    CHECK_INT(LOADER_OK, send(LOADER_CMD_COMMIT, &page, 1, &r));
    CHECK_INT(0x5A, loader.flash[2 * LOADER_PAGE_SIZE]);
    CHECK_INT(LOADER_OK, send(LOADER_CMD_CRC, &page, 1, &r));
    CHECK_INT(2, r.len);
    CHECK_INT(LOADER_OK, send(LOADER_CMD_BOOT, NULL, 0, &r));
    CHECK_INT(1, loader.boot_requested);
}

/* Send every code that is not a protocol 2 command and check nothing but counters moved. */
static void sweep_unknown_codes(void)
{
    const uint8_t arg = 0;

    for (unsigned code = 0; code <= 0xFF; code++) {
        reply_t r;

        if (code >= LOADER_CMD_BASE && code < LOADER_CMD_END) {
            continue;
        }
        before = loader;
        if (send((uint8_t)code, &arg, 1, &r) != LOADER_ERR_UNKNOWN || r.len != 0) {
            printf("    command code 0x%02X: wrong reply\n", code);
            CHECK(0);
            return;
        }
        CHECK(memcmp(before.flash, loader.flash, sizeof loader.flash) == 0);
        CHECK(memcmp(before.page_buf, loader.page_buf, sizeof loader.page_buf) == 0);
        CHECK_INT(before.boot_requested, loader.boot_requested);
    }
}

static void unknown_codes_on_a_fresh_loader(void)
{
    loader_init(&loader);
    sweep_unknown_codes();
}

static void unknown_codes_after_a_download(void)
{
    loader_init(&loader);
    load_page(0x41);
    sweep_unknown_codes();
}

static void bad_arguments_are_refused(void)
{
    const uint8_t far_page = 200;
    reply_t       r;

    loader_init(&loader);
    CHECK_INT(LOADER_ERR_RANGE, send(LOADER_CMD_ERASE, &far_page, 1, &r));
    CHECK_INT(LOADER_ERR_LENGTH, send(LOADER_CMD_INFO, &far_page, 1, &r));
    CHECK_INT(2, loader.errors);
}

static void frames_are_checked(void)
{
    const uint8_t good[] = { 0xA5, 0x10, 0x00, 0x10 };
    const uint8_t bad[]  = { 0xA5, 0x10, 0x00, 0x11 };
    frame_t       f;

    CHECK_INT(0, proto_decode(good, sizeof good, &f));
    CHECK_INT(-1, proto_decode(bad, sizeof bad, &f));
}

int main(void)
{
    RUN_CASE(program_one_page);
    RUN_CASE(unknown_codes_on_a_fresh_loader);
    RUN_CASE(unknown_codes_after_a_download);
    RUN_CASE(bad_arguments_are_refused);
    RUN_CASE(frames_are_checked);
    return h_report();
}
