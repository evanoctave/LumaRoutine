/* tests/test_lab.c -- GIVEN, do not edit. Acceptance tests for the lab.
 *
 * Expected values are written as literal numbers taken from the manual extract in lab.md,
 * never computed from your definitions: the tests must be able to disagree with your header.
 */
#include <stddef.h>
#include <string.h>

#include "evc.h"
#include "evc_regs.h"
#include "regfield.h"
#include "regsim.h"
#include "utest.h"

static evc_regs_t evc;
static volatile uint32_t scratch; /* a free-standing register for the regfield.h tests */

static void setup(void)
{
    static const struct regsim_access ctrl = { .rw = 0x00FF03F1u, .rc_w1 = 0u, .rc_w0 = 0u };
    static const struct regsim_access stat = { .rw = 0u, .rc_w1 = 0x0000000Fu, .rc_w0 = 0u };
    static const struct regsim_access ien = { .rw = 0x0000000Fu, .rc_w1 = 0u, .rc_w0 = 0u };
    static const struct regsim_access capt = { .rw = 0u, .rc_w1 = 0u, .rc_w0 = 0u };
    static const struct regsim_access link = { .rw = 0u, .rc_w1 = 0u, .rc_w0 = 0x00000007u };

    memset(&evc, 0, sizeof evc);
    scratch = 0u;
    regsim_reset();
    regsim_describe(&evc.CTRL, ctrl);
    regsim_describe(&evc.STAT, stat);
    regsim_describe(&evc.IEN, ien);
    regsim_describe(&evc.CAPT, capt);
    regsim_describe(&evc.LINK, link);
}

/* ---- Task 1: the header agrees with the manual ------------------------------------------ */

TEST(t1_registers_are_at_the_offsets_in_the_manual)
{
    EXPECT_EQ_UINT(0x00u, offsetof(evc_regs_t, CTRL));
    EXPECT_EQ_UINT(0x04u, offsetof(evc_regs_t, STAT));
    EXPECT_EQ_UINT(0x08u, offsetof(evc_regs_t, IEN));
    EXPECT_EQ_UINT(0x10u, offsetof(evc_regs_t, CAPT));
    EXPECT_EQ_UINT(0x14u, offsetof(evc_regs_t, LINK));
    EXPECT_EQ_UINT(0x18u, sizeof(evc_regs_t));
}

TEST(t1_ctrl_fields_match_the_bit_table)
{
    EXPECT_EQ_UINT(0u, EVC_CTRL_EN_Pos);
    EXPECT_EQ_UINT(0x00000001u, EVC_CTRL_EN_Msk);
    EXPECT_EQ_UINT(4u, EVC_CTRL_PRESC_Pos);
    EXPECT_EQ_UINT(0x000000F0u, EVC_CTRL_PRESC_Msk);
    EXPECT_EQ_UINT(8u, EVC_CTRL_EDGE_Pos);
    EXPECT_EQ_UINT(0x00000300u, EVC_CTRL_EDGE_Msk);
    EXPECT_EQ_UINT(16u, EVC_CTRL_FILT_Pos);
    EXPECT_EQ_UINT(0x00FF0000u, EVC_CTRL_FILT_Msk);
}

TEST(t1_stat_and_link_flags_match_the_bit_tables)
{
    EXPECT_EQ_UINT(0x00000001u, EVC_STAT_CAPF_Msk);
    EXPECT_EQ_UINT(0x00000002u, EVC_STAT_OVRF_Msk);
    EXPECT_EQ_UINT(0x00000004u, EVC_STAT_ERRF_Msk);
    EXPECT_EQ_UINT(0x00000008u, EVC_STAT_TIMF_Msk);
    EXPECT_EQ_UINT(0x00000100u, EVC_STAT_BUSY_Msk);
    EXPECT_EQ_UINT(0x0000000Fu, EVC_STAT_EVENTS_Msk);
    EXPECT_EQ_UINT(0x00000001u, EVC_LINK_SYNCF_Msk);
    EXPECT_EQ_UINT(0x00000002u, EVC_LINK_LOSSF_Msk);
    EXPECT_EQ_UINT(0x00000004u, EVC_LINK_FRMF_Msk);
    EXPECT_EQ_UINT(0x00000007u, EVC_LINK_FLAGS_Msk);
}

/* ---- Task 2: field helpers --------------------------------------------------------------- */

TEST(t2_field_prep_shifts_into_place_and_truncates)
{
    EXPECT_EQ_UINT(0x000000A0u, field_prep(0x000000F0u, 0xAu));
    EXPECT_EQ_UINT(0x00000200u, field_prep(0x00000300u, 2u));
    EXPECT_EQ_UINT(0x00FF0000u, field_prep(0x00FF0000u, 0x1FFu)); /* bit 8 does not fit */
    EXPECT_EQ_UINT(0x80000000u, field_prep(0x80000000u, 1u));
    EXPECT_EQ_UINT(0x00000000u, field_prep(0x80000000u, 2u));
    EXPECT_EQ_UINT(0xDEADBEEFu, field_prep(0xFFFFFFFFu, 0xDEADBEEFu));
    EXPECT_EQ_UINT(0x00000001u, field_prep(0x00000001u, 0xFFFFFFFFu));
    EXPECT_EQ_UINT(0u, field_prep(0u, 5u));
}

TEST(t2_field_get_extracts_right_aligned)
{
    EXPECT_EQ_UINT(0x34u, field_get(0x12345678u, 0x00FF0000u));
    EXPECT_EQ_UINT(0x7u, field_get(0x12345678u, 0x000000F0u));
    EXPECT_EQ_UINT(3u, field_get(0xFFFFFFFFu, 0x00000300u));
    EXPECT_EQ_UINT(1u, field_get(0x80000000u, 0x80000000u));
    EXPECT_EQ_UINT(0u, field_get(0x7FFFFFFFu, 0x80000000u));
    EXPECT_EQ_UINT(0x12345678u, field_get(0x12345678u, 0xFFFFFFFFu));
    EXPECT_EQ_UINT(0u, field_get(0xFFFFFFFFu, 0u));
}

TEST(t2_field_fits_knows_the_width_of_every_field)
{
    EXPECT_TRUE(field_fits(0x000000F0u, 15u));
    EXPECT_FALSE(field_fits(0x000000F0u, 16u));
    EXPECT_TRUE(field_fits(0x00FF0000u, 255u));
    EXPECT_FALSE(field_fits(0x00FF0000u, 256u));
    EXPECT_TRUE(field_fits(0x80000000u, 1u));
    EXPECT_FALSE(field_fits(0x80000000u, 2u));
    EXPECT_TRUE(field_fits(0xFFFFFFFFu, 0xFFFFFFFFu));
    EXPECT_TRUE(field_fits(0x00000001u, 0u));
    EXPECT_FALSE(field_fits(0u, 0u));
}

TEST(t2_reg_field_write_changes_only_its_field_with_one_read_and_one_write)
{
    setup();
    regsim_hw_write(&scratch, 0xFFFF0F0Fu);

    EXPECT_TRUE(reg_field_write(&scratch, 0x000000F0u, 0x5u));

    EXPECT_EQ_UINT(0xFFFF0F5Fu, scratch);
    EXPECT_EQ_UINT(1u, regsim_reads(&scratch));
    EXPECT_EQ_UINT(1u, regsim_writes(&scratch));

    EXPECT_TRUE(reg_field_write(&scratch, 0x000000F0u, 0x0u)); /* writing 0 must clear */
    EXPECT_EQ_UINT(0xFFFF0F0Fu, scratch);
}

TEST(t2_reg_field_write_rejects_a_value_that_does_not_fit_without_touching_the_bus)
{
    setup();
    regsim_hw_write(&scratch, 0xFFFF0F0Fu);

    EXPECT_FALSE(reg_field_write(&scratch, 0x000000F0u, 16u));
    EXPECT_FALSE(reg_field_write(&scratch, 0u, 0u));

    EXPECT_EQ_UINT(0xFFFF0F0Fu, scratch);
    EXPECT_EQ_UINT(0u, regsim_total_accesses());
}

TEST(t2_w1c_clear_is_one_write_no_read_and_spares_the_other_flags)
{
    static const struct regsim_access flags = { .rw = 0u, .rc_w1 = 0x0000000Fu, .rc_w0 = 0u };
    setup();
    regsim_describe(&scratch, flags);
    regsim_hw_write(&scratch, 0x0000000Bu); /* flags 0, 1 and 3 pending */

    reg_flags_clear_w1c(&scratch, 0x00000002u);

    EXPECT_EQ_UINT(0x00000009u, scratch);
    EXPECT_EQ_UINT(0u, regsim_reads(&scratch));
    EXPECT_EQ_UINT(1u, regsim_writes(&scratch));
    EXPECT_EQ_UINT(0x00000002u, regsim_last_write(&scratch));
}

TEST(t2_w0c_clear_is_one_write_no_read_and_writes_zero_to_reserved_bits)
{
    static const struct regsim_access flags = { .rw = 0u, .rc_w1 = 0u, .rc_w0 = 0x00000007u };
    setup();
    regsim_describe(&scratch, flags);
    regsim_hw_write(&scratch, 0x00000007u);

    reg_flags_clear_w0c(&scratch, 0x00000002u, 0x00000007u);

    EXPECT_EQ_UINT(0x00000005u, scratch);
    EXPECT_EQ_UINT(0u, regsim_reads(&scratch));
    EXPECT_EQ_UINT(1u, regsim_writes(&scratch));
    EXPECT_EQ_UINT(0x00000005u, regsim_last_write(&scratch)); /* not 0xFFFFFFFD */

    reg_flags_clear_w0c(&scratch, 0x00000014u, 0x00000007u); /* bit 4 is not a flag */
    EXPECT_EQ_UINT(0x00000003u, regsim_last_write(&scratch));
    EXPECT_EQ_UINT(0x00000001u, scratch);
}

/* ---- Task 3: the EVC operations ---------------------------------------------------------- */

TEST(t3_configure_programs_three_fields_and_keeps_en)
{
    setup();
    regsim_hw_write(&evc.CTRL, 0x00120131u); /* EN=1 PRESC=3 EDGE=1 FILT=0x12 */

    EXPECT_TRUE(evc_configure(&evc, 10u, EVC_EDGE_BOTH, 0xA5u));

    EXPECT_EQ_UINT(0x00A502A1u, evc.CTRL);
    EXPECT_EQ_UINT(1u, regsim_reads(&evc.CTRL));
    EXPECT_EQ_UINT(1u, regsim_writes(&evc.CTRL));
    EXPECT_EQ_UINT(0x00A502A1u, regsim_last_write(&evc.CTRL));
}

TEST(t3_configure_can_program_zeros)
{
    setup();
    regsim_hw_write(&evc.CTRL, 0x00FF03F0u); /* every field all-ones, EN=0 */

    EXPECT_TRUE(evc_configure(&evc, 0u, EVC_EDGE_RISING, 0u));

    EXPECT_EQ_UINT(0x00000000u, evc.CTRL);
}

TEST(t3_configure_rejects_invalid_arguments_without_touching_the_bus)
{
    setup();
    regsim_hw_write(&evc.CTRL, 0x00120131u);

    EXPECT_FALSE(evc_configure(&evc, 16u, EVC_EDGE_RISING, 0u));
    EXPECT_FALSE(evc_configure(&evc, 0u, 3u, 0u)); /* reserved EDGE encoding */
    EXPECT_FALSE(evc_configure(&evc, 0u, EVC_EDGE_RISING, 256u));

    EXPECT_EQ_UINT(0x00120131u, evc.CTRL);
    EXPECT_EQ_UINT(0u, regsim_total_accesses());
}

TEST(t3_set_enabled_touches_only_en)
{
    setup();
    regsim_hw_write(&evc.CTRL, 0x00A502A0u);

    evc_set_enabled(&evc, true);
    EXPECT_EQ_UINT(0x00A502A1u, evc.CTRL);
    EXPECT_EQ_UINT(1u, regsim_reads(&evc.CTRL));
    EXPECT_EQ_UINT(1u, regsim_writes(&evc.CTRL));

    evc_set_enabled(&evc, false);
    EXPECT_EQ_UINT(0x00A502A0u, evc.CTRL);
}

TEST(t3_take_events_returns_and_clears_exactly_what_it_read)
{
    setup();
    regsim_hw_write(&evc.STAT, 0x00000109u); /* CAPF, TIMF, and BUSY (read-only) */

    EXPECT_EQ_UINT(0x00000009u, evc_take_events(&evc));

    EXPECT_EQ_UINT(0x00000100u, evc.STAT);
    EXPECT_EQ_UINT(1u, regsim_reads(&evc.STAT));
    EXPECT_EQ_UINT(1u, regsim_writes(&evc.STAT));
    EXPECT_EQ_UINT(0x00000009u, regsim_last_write(&evc.STAT)); /* BUSY is not written */
}

static void hardware_raises_ovrf(void)
{
    regsim_hw_set(&evc.STAT, 0x00000002u);
}

TEST(t3_take_events_does_not_lose_an_event_that_arrives_after_the_read)
{
    setup();
    regsim_hw_write(&evc.STAT, 0x00000001u);
    regsim_after_next_read(&evc.STAT, hardware_raises_ovrf);

    EXPECT_EQ_UINT(0x00000001u, evc_take_events(&evc));

    EXPECT_EQ_UINT(0x00000002u, evc.STAT);            /* OVRF is still pending */
    EXPECT_EQ_UINT(0x00000002u, evc_take_events(&evc)); /* and is reported next time */
    EXPECT_EQ_UINT(0x00000000u, evc.STAT);
}

TEST(t3_take_events_does_not_write_when_nothing_is_pending)
{
    setup();
    regsim_hw_write(&evc.STAT, 0x00000100u); /* only BUSY */

    EXPECT_EQ_UINT(0u, evc_take_events(&evc));

    EXPECT_EQ_UINT(1u, regsim_reads(&evc.STAT));
    EXPECT_EQ_UINT(0u, regsim_writes(&evc.STAT));
}

TEST(t3_link_ack_clears_one_rc_w0_flag_with_a_single_write)
{
    setup();
    regsim_hw_write(&evc.LINK, 0x00000007u);

    evc_link_ack(&evc, 0x00000004u); /* FRMF */

    EXPECT_EQ_UINT(0x00000003u, evc.LINK);
    EXPECT_EQ_UINT(0u, regsim_reads(&evc.LINK));
    EXPECT_EQ_UINT(1u, regsim_writes(&evc.LINK));
    EXPECT_EQ_UINT(0x00000003u, regsim_last_write(&evc.LINK));
}

int main(void)
{
    RUN_TEST(t1_registers_are_at_the_offsets_in_the_manual);
    RUN_TEST(t1_ctrl_fields_match_the_bit_table);
    RUN_TEST(t1_stat_and_link_flags_match_the_bit_tables);
    RUN_TEST(t2_field_prep_shifts_into_place_and_truncates);
    RUN_TEST(t2_field_get_extracts_right_aligned);
    RUN_TEST(t2_field_fits_knows_the_width_of_every_field);
    RUN_TEST(t2_reg_field_write_changes_only_its_field_with_one_read_and_one_write);
    RUN_TEST(t2_reg_field_write_rejects_a_value_that_does_not_fit_without_touching_the_bus);
    RUN_TEST(t2_w1c_clear_is_one_write_no_read_and_spares_the_other_flags);
    RUN_TEST(t2_w0c_clear_is_one_write_no_read_and_writes_zero_to_reserved_bits);
    RUN_TEST(t3_configure_programs_three_fields_and_keeps_en);
    RUN_TEST(t3_configure_can_program_zeros);
    RUN_TEST(t3_configure_rejects_invalid_arguments_without_touching_the_bus);
    RUN_TEST(t3_set_enabled_touches_only_en);
    RUN_TEST(t3_take_events_returns_and_clears_exactly_what_it_read);
    RUN_TEST(t3_take_events_does_not_lose_an_event_that_arrives_after_the_read);
    RUN_TEST(t3_take_events_does_not_write_when_nothing_is_pending);
    RUN_TEST(t3_link_ack_clears_one_rc_w0_flag_with_a_single_write);
    return UTEST_REPORT();
}
