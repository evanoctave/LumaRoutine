/* Acceptance tests for lab task A (src/pins.c). DO NOT EDIT: make the code pass, not the tests. */
#include "mock_mmio.h"
#include "pins.h"
#include "utest.h"

enum { MODER = 0x00, OTYPER = 0x04, OSPEEDR = 0x08, PUPDR = 0x0C, IDR = 0x10, ODR = 0x14,
       BSRR = 0x18, AFRL = 0x20, AFRH = 0x24 };

#define OUT_PP(port_, pin_, high_) \
    { .port = (port_), .pin = (pin_), .mode = PIN_OUTPUT, .otype = PIN_PUSH_PULL, \
      .speed = PIN_SPEED_LOW, .pull = PIN_PULL_NONE, .alternate = 0u, .initial_high = (high_) }
#define IN(port_, pin_, pull_) \
    { .port = (port_), .pin = (pin_), .mode = PIN_INPUT, .otype = PIN_PUSH_PULL, \
      .speed = PIN_SPEED_LOW, .pull = (pull_), .alternate = 0u, .initial_high = false }
#define AF(port_, pin_, otype_, speed_, pull_, af_) \
    { .port = (port_), .pin = (pin_), .mode = PIN_ALTERNATE, .otype = (otype_), \
      .speed = (speed_), .pull = (pull_), .alternate = (af_), .initial_high = false }

/* The checks every well-behaved run must satisfy. */
static void expect_clean_bus(void)
{
    EXPECT_EQ_UINT(0u, mock_bad_address_count());
    EXPECT_EQ_UINT(0u, mock_unclocked_access_count());
    EXPECT_EQ_UINT(0u, mock_odr_write_count());
    EXPECT_EQ_UINT(0u, mock_readonly_write_count());
}

/* ---- R1: validate everything before touching anything ---------------------------------- */
TEST(r1_empty_table_is_ok_and_writes_nothing)
{
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(NULL, 0u));
    EXPECT_EQ_UINT(0u, mock_write_count());
}

TEST(r1_null_table_with_count_is_rejected)
{
    mock_reset();
    EXPECT_EQ_INT(PINS_ERR_ARG, pins_apply(NULL, 3u));
    EXPECT_EQ_UINT(0u, mock_write_count());
}

TEST(r1_out_of_range_fields_are_rejected_without_any_write)
{
    const pin_desc_t bad_port[] = { OUT_PP('A', 5u, false), OUT_PP('I', 0u, false) };
    const pin_desc_t bad_lower[] = { OUT_PP('a', 5u, false) };
    const pin_desc_t bad_pin[]  = { IN('C', 13u, PIN_PULL_NONE), OUT_PP('B', 16u, false) };
    const pin_desc_t bad_af[]   = { AF('A', 2u, PIN_PUSH_PULL, PIN_SPEED_LOW, PIN_PULL_NONE, 16u) };
    pin_desc_t bad_enum[]       = { OUT_PP('A', 5u, false) };
    bad_enum[0].pull = (pin_pull_t)3;          /* the reserved PUPDR encoding */

    mock_reset();
    EXPECT_EQ_INT(PINS_ERR_ARG, pins_apply(bad_port, 2u));
    EXPECT_EQ_INT(PINS_ERR_ARG, pins_apply(bad_lower, 1u));
    EXPECT_EQ_INT(PINS_ERR_ARG, pins_apply(bad_pin, 2u));
    EXPECT_EQ_INT(PINS_ERR_ARG, pins_apply(bad_af, 1u));
    EXPECT_EQ_INT(PINS_ERR_ARG, pins_apply(bad_enum, 1u));
    EXPECT_EQ_UINT(0u, mock_write_count());    /* the valid first rows were NOT applied either */
    EXPECT_EQ_UINT(0u, mock_ahb1enr());
}

TEST(r1_alternate_number_is_ignored_unless_mode_is_alternate)
{
    pin_desc_t t[] = { OUT_PP('A', 5u, false) };
    t[0].alternate = 99u;                      /* meaningless for an output: not an error */
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 1u));
    EXPECT_EQ_UINT(0u, mock_reg('A', AFRL));
}

TEST(r1_duplicate_pin_is_rejected_without_any_write)
{
    const pin_desc_t t[] = { OUT_PP('A', 5u, false), IN('C', 13u, PIN_PULL_NONE), IN('A', 5u, PIN_PULL_UP) };
    mock_reset();
    EXPECT_EQ_INT(PINS_ERR_DUPLICATE, pins_apply(t, 3u));
    EXPECT_EQ_UINT(0u, mock_write_count());
}

TEST(r1_same_pin_number_on_two_ports_is_not_a_duplicate)
{
    const pin_desc_t t[] = { OUT_PP('A', 5u, false), OUT_PP('B', 5u, false) };
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 2u));
}

/* ---- R2, R3: clocks --------------------------------------------------------------------- */
TEST(r2_enables_exactly_the_ports_in_the_table_and_keeps_other_bits)
{
    const pin_desc_t t[] = { OUT_PP('A', 5u, false), IN('C', 13u, PIN_PULL_NONE) };
    mock_reset();
    mock_set_ahb1enr(0x00200000u);             /* DMA1EN was already on: it must stay on */
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 2u));
    EXPECT_EQ_UINT(0x00200005u, mock_ahb1enr());   /* + GPIOAEN (bit 0) + GPIOCEN (bit 2), not GPIOB */
}

TEST(r3_never_touches_a_port_before_its_clock_is_on)
{
    const pin_desc_t t[] = { OUT_PP('H', 1u, true), AF('D', 8u, PIN_PUSH_PULL, PIN_SPEED_MEDIUM, PIN_PULL_NONE, 7u) };
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 2u));
    EXPECT_EQ_UINT(0x00000088u, mock_ahb1enr());
    EXPECT_EQ_UINT(0x00000004u, mock_reg('H', MODER));
    EXPECT_EQ_UINT(0x00020000u, mock_reg('D', MODER));
    expect_clean_bus();
}

/* ---- R4: only the fields of the listed pins change -------------------------------------- */
TEST(r4_other_pins_keep_their_configuration)
{
    const pin_desc_t t[] = { OUT_PP('A', 5u, false) };
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 1u));
    EXPECT_EQ_UINT(0xA8000400u, mock_reg('A', MODER));     /* PA13/14/15 still the debug port */
    EXPECT_EQ_UINT(0x0C000000u, mock_reg('A', OSPEEDR));
    EXPECT_EQ_UINT(0x64000000u, mock_reg('A', PUPDR));
    EXPECT_EQ_UINT(0u, mock_reg('A', OTYPER));
    EXPECT_EQ_UINT(0u, mock_reg('B', MODER) ^ 0x00000280u); /* port B untouched */
    expect_clean_bus();
}

TEST(r4_old_field_contents_are_replaced_not_ored)
{
    const pin_desc_t t[] = { IN('C', 13u, PIN_PULL_NONE), OUT_PP('C', 0u, false) };
    mock_reset();
    mock_set_reg('C', MODER, 0x0C000002u);     /* PC13 analog (11), PC0 alternate (10) */
    mock_set_reg('C', PUPDR, 0x08000001u);     /* PC13 pull-down, PC0 pull-up */
    mock_set_reg('C', OTYPER, 0x00000001u);    /* PC0 open-drain */
    mock_set_reg('C', OSPEEDR, 0x00000003u);   /* PC0 high speed */
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 2u));
    EXPECT_EQ_UINT(0x00000001u, mock_reg('C', MODER));
    EXPECT_EQ_UINT(0x00000000u, mock_reg('C', PUPDR));
    EXPECT_EQ_UINT(0x00000000u, mock_reg('C', OTYPER));
    EXPECT_EQ_UINT(0x00000000u, mock_reg('C', OSPEEDR));
}

TEST(r4_all_sixteen_pins_of_a_port)
{
    pin_desc_t t[16];
    for (unsigned i = 0u; i < 16u; i++) {
        t[i] = (pin_desc_t)IN('E', (uint8_t)i, (i % 2u) ? PIN_PULL_UP : PIN_PULL_DOWN);
    }
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 16u));
    EXPECT_EQ_UINT(0x00000000u, mock_reg('E', MODER));
    EXPECT_EQ_UINT(0x66666666u, mock_reg('E', PUPDR));     /* odd pins 01, even pins 10 */
    for (unsigned i = 0u; i < 16u; i++) {
        EXPECT_EQ_INT((int)(i % 2u), mock_pad('E', i));
    }
}

/* ---- R5: alternate functions ------------------------------------------------------------ */
TEST(r5_alternate_function_fields_and_order)
{
    const pin_desc_t t[] = {
        AF('A', 2u, PIN_PUSH_PULL, PIN_SPEED_MEDIUM, PIN_PULL_NONE, 7u),   /* USART2_TX */
        AF('A', 3u, PIN_PUSH_PULL, PIN_SPEED_MEDIUM, PIN_PULL_UP, 7u),     /* USART2_RX */
        AF('B', 8u, PIN_OPEN_DRAIN, PIN_SPEED_LOW, PIN_PULL_UP, 4u),       /* I2C1_SCL  */
        AF('B', 9u, PIN_OPEN_DRAIN, PIN_SPEED_LOW, PIN_PULL_UP, 4u),       /* I2C1_SDA  */
    };
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 4u));
    EXPECT_EQ_UINT(0x00007700u, mock_reg('A', AFRL));
    EXPECT_EQ_UINT(0x00000000u, mock_reg('A', AFRH));
    EXPECT_EQ_UINT(0xA80000A0u, mock_reg('A', MODER));
    EXPECT_EQ_UINT(0x0C000050u, mock_reg('A', OSPEEDR));
    EXPECT_EQ_UINT(0x64000040u, mock_reg('A', PUPDR));
    EXPECT_EQ_UINT(0x00000000u, mock_reg('B', AFRL));
    EXPECT_EQ_UINT(0x00000044u, mock_reg('B', AFRH));
    EXPECT_EQ_UINT(0x000A0280u, mock_reg('B', MODER));
    EXPECT_EQ_UINT(0x00000300u, mock_reg('B', OTYPER));
    EXPECT_EQ_UINT(0x00050100u, mock_reg('B', PUPDR));
    /* The AF number must already be in AFR when MODER hands the pin to the multiplexer. */
    EXPECT_EQ_INT(7, mock_af_when_entering_alternate('A', 2u));
    EXPECT_EQ_INT(7, mock_af_when_entering_alternate('A', 3u));
    EXPECT_EQ_INT(4, mock_af_when_entering_alternate('B', 8u));
    EXPECT_EQ_INT(4, mock_af_when_entering_alternate('B', 9u));
    expect_clean_bus();
}

/* ---- R6, R7: outputs start at the requested level, with no glitch ----------------------- */
TEST(r6_output_starting_high_is_never_driven_low)
{
    const pin_desc_t t[] = { OUT_PP('B', 6u, true) };       /* think: active-low chip select */
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 1u));
    EXPECT_EQ_INT(1, mock_pad('B', 6u));
    EXPECT_EQ_UINT(0u, mock_ever_driven_low('B') & (1u << 6));
    expect_clean_bus();
}

TEST(r6_output_starting_low_is_never_driven_high_even_if_the_latch_was_set)
{
    const pin_desc_t t[] = { OUT_PP('B', 7u, false) };      /* think: a MOSFET gate */
    mock_reset();
    mock_set_reg('B', ODR, 0x0080u);                        /* left over from earlier code */
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 1u));
    EXPECT_EQ_INT(0, mock_pad('B', 7u));
    EXPECT_EQ_UINT(0u, mock_ever_driven_high('B') & (1u << 7));
    expect_clean_bus();
}

TEST(r7_open_drain_output_starting_released_never_drives_the_line)
{
    const pin_desc_t t[] = {
        { .port = 'B', .pin = 10u, .mode = PIN_OUTPUT, .otype = PIN_OPEN_DRAIN,
          .speed = PIN_SPEED_LOW, .pull = PIN_PULL_UP, .alternate = 0u, .initial_high = true }
    };
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 1u));
    EXPECT_EQ_INT(1, mock_pad('B', 10u));                   /* through the pull-up */
    EXPECT_EQ_UINT(0u, mock_ever_driven_low('B') & (1u << 10));
    EXPECT_EQ_UINT(0u, mock_ever_driven_high('B') & (1u << 10));   /* never push-pull, not for an instant */
}

/* ---- R8, R9: run-time access ------------------------------------------------------------- */
TEST(r8_pin_set_is_one_bsrr_write_and_no_read)
{
    const pin_desc_t t[] = { OUT_PP('A', 5u, false), OUT_PP('A', 7u, true) };
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 2u));
    const unsigned before = mock_write_count();
    pin_set('A', 5u, true);
    EXPECT_EQ_UINT(before + 1u, mock_write_count());
    EXPECT_EQ_UINT(0x00A0u, mock_reg('A', ODR));
    pin_set('A', 7u, false);
    EXPECT_EQ_UINT(0x0020u, mock_reg('A', ODR));
    EXPECT_EQ_UINT(before + 2u, mock_write_count());
    expect_clean_bus();
}

TEST(r8_pin_toggle_touches_only_its_own_pin)
{
    const pin_desc_t t[] = { OUT_PP('A', 5u, false), OUT_PP('A', 7u, true) };
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 2u));
    pin_toggle('A', 5u);
    EXPECT_EQ_UINT(0x00A0u, mock_reg('A', ODR));
    pin_toggle('A', 5u);
    EXPECT_EQ_UINT(0x0080u, mock_reg('A', ODR));
    pin_toggle('A', 7u);
    EXPECT_EQ_UINT(0x0000u, mock_reg('A', ODR));
    expect_clean_bus();
}

TEST(r9_pin_get_reads_the_pad_not_the_latch)
{
    const pin_desc_t t[] = {
        IN('C', 13u, PIN_PULL_NONE),
        { .port = 'B', .pin = 9u, .mode = PIN_OUTPUT, .otype = PIN_OPEN_DRAIN,
          .speed = PIN_SPEED_LOW, .pull = PIN_PULL_UP, .alternate = 0u, .initial_high = true }
    };
    mock_reset();
    EXPECT_EQ_INT(PINS_OK, pins_apply(t, 2u));
    mock_drive('C', 13u, 1);
    EXPECT_TRUE(pin_get('C', 13u));
    mock_drive('C', 13u, 0);
    EXPECT_FALSE(pin_get('C', 13u));
    EXPECT_TRUE(pin_get('B', 9u));             /* released, pulled up */
    mock_drive('B', 9u, 0);                    /* another device holds the line low */
    EXPECT_FALSE(pin_get('B', 9u));            /* latch is 1, wire is 0 */
    expect_clean_bus();
}

int main(void)
{
    RUN_TEST(r1_empty_table_is_ok_and_writes_nothing);
    RUN_TEST(r1_null_table_with_count_is_rejected);
    RUN_TEST(r1_out_of_range_fields_are_rejected_without_any_write);
    RUN_TEST(r1_alternate_number_is_ignored_unless_mode_is_alternate);
    RUN_TEST(r1_duplicate_pin_is_rejected_without_any_write);
    RUN_TEST(r1_same_pin_number_on_two_ports_is_not_a_duplicate);
    RUN_TEST(r2_enables_exactly_the_ports_in_the_table_and_keeps_other_bits);
    RUN_TEST(r3_never_touches_a_port_before_its_clock_is_on);
    RUN_TEST(r4_other_pins_keep_their_configuration);
    RUN_TEST(r4_old_field_contents_are_replaced_not_ored);
    RUN_TEST(r4_all_sixteen_pins_of_a_port);
    RUN_TEST(r5_alternate_function_fields_and_order);
    RUN_TEST(r6_output_starting_high_is_never_driven_low);
    RUN_TEST(r6_output_starting_low_is_never_driven_high_even_if_the_latch_was_set);
    RUN_TEST(r7_open_drain_output_starting_released_never_drives_the_line);
    RUN_TEST(r8_pin_set_is_one_bsrr_write_and_no_read);
    RUN_TEST(r8_pin_toggle_touches_only_its_own_pin);
    RUN_TEST(r9_pin_get_reads_the_pad_not_the_latch);
    return UTEST_REPORT();
}
