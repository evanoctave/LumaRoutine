/* The made-up sensor driver, tested with nothing but the mock I2C bus. */
#include "edu_t1.h"
#include "eos/hal/mock/i2c.h"
#include "utest.h"

static eos_hal_mock_i2c_t wire;
static eos_hal_mock_i2c_dev_t chip;
static eos_hal_i2c_t bus;
static unsigned ready_after; /* status reads before the result is ready */
static uint16_t next_result;

static void chip_on_write(eos_hal_mock_i2c_dev_t *c, uint8_t reg, uint8_t value)
{
    if (reg == EDU_T1_REG_CTRL && value == EDU_T1_CTRL_START) {
        c->regs[EDU_T1_REG_TEMP] = (uint8_t)(next_result >> 8);
        c->regs[EDU_T1_REG_TEMP + 1u] = (uint8_t)(next_result & 0xFFu);
        c->regs[EDU_T1_REG_STATUS] = ready_after == 0u ? EDU_T1_STATUS_READY : 0u;
    }
}

static void setup(void)
{
    (void)eos_hal_mock_i2c_init(&wire);
    (void)eos_hal_mock_i2c_dev_init(&chip, EDU_T1_ADDR);
    (void)eos_hal_mock_i2c_attach(&wire, &chip);
    chip.regs[EDU_T1_REG_ID] = EDU_T1_ID;
    chip.on_write = chip_on_write;
    bus = eos_hal_mock_i2c_iface(&wire);
    ready_after = 0u;
}

TEST(converts_positive_negative_and_extremes)
{
    static const struct { uint16_t raw; int32_t mc; } cases[] = {
        { 0x0000u, 0 }, { 0x0178u, 23500 }, { 0xFFFFu, -62 }, { 0xFD80u, -40000 },
        { 0x7FFFu, 2047937 }, { 0x8000u, -2048000 },
    };
    setup();
    edu_t1_t dev;
    ASSERT_EQ_INT(EOS_OK, edu_t1_init(&dev, &bus, EDU_T1_ADDR));
    for (size_t i = 0u; i < sizeof cases / sizeof cases[0]; i++) {
        int32_t mc = 1;
        next_result = cases[i].raw;
        EXPECT_EQ_INT(EOS_OK, edu_t1_read_millicelsius(&dev, 1u, &mc));
        EXPECT_EQ_INT(cases[i].mc, mc);
    }
    EXPECT_EQ_INT(EOS_HAL_MOCK_I2C_WRITE_READ, wire.log[0].kind); /* repeated start used */
}

TEST(rejects_wrong_or_missing_device)
{
    setup();
    edu_t1_t dev;
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_ADDR_NACK, edu_t1_init(&dev, &bus, 0x49u));
    chip.regs[EDU_T1_REG_ID] = 0x00u;
    EXPECT_EQ_INT(EOS_ERR_UNSUPPORTED, edu_t1_init(&dev, &bus, EDU_T1_ADDR));
    int32_t mc = 7;
    EXPECT_EQ_INT(EOS_ERR_STATE, edu_t1_read_millicelsius(&dev, 1u, &mc));
    EXPECT_EQ_INT(7, mc);
}

TEST(validates_arguments)
{
    setup();
    edu_t1_t dev;
    int32_t mc;
    EXPECT_EQ_INT(EOS_ERR_ARG, edu_t1_init(NULL, &bus, EDU_T1_ADDR));
    EXPECT_EQ_INT(EOS_ERR_ARG, edu_t1_init(&dev, NULL, EDU_T1_ADDR));
    EXPECT_EQ_INT(EOS_ERR_ARG, edu_t1_init(&dev, &bus, 0x80u));
    ASSERT_EQ_INT(EOS_OK, edu_t1_init(&dev, &bus, EDU_T1_ADDR));
    EXPECT_EQ_INT(EOS_ERR_ARG, edu_t1_read_millicelsius(NULL, 1u, &mc));
    EXPECT_EQ_INT(EOS_ERR_ARG, edu_t1_read_millicelsius(&dev, 0u, &mc));
    EXPECT_EQ_INT(EOS_ERR_ARG, edu_t1_read_millicelsius(&dev, 1u, NULL));
}

TEST(times_out_and_propagates_bus_faults)
{
    setup();
    edu_t1_t dev;
    int32_t mc = 7;
    ASSERT_EQ_INT(EOS_OK, edu_t1_init(&dev, &bus, EDU_T1_ADDR));
    ready_after = 1000u;
    EXPECT_EQ_INT(EOS_ERR_TIMEOUT, edu_t1_read_millicelsius(&dev, 3u, &mc));
    EXPECT_EQ_UINT(5, wire.log_count); /* id, start, 3 polls */
    (void)eos_hal_mock_i2c_nack_after(&wire, 1u);
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_DATA_NACK, edu_t1_read_millicelsius(&dev, 3u, &mc));
    (void)eos_hal_mock_i2c_fail_next(&wire, EOS_HAL_I2C_ERR_BUS);
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_BUS, edu_t1_read_millicelsius(&dev, 3u, &mc));
    (void)eos_hal_mock_i2c_set_stuck(&wire, true);
    EXPECT_EQ_INT(EOS_HAL_I2C_ERR_TIMEOUT, edu_t1_read_millicelsius(&dev, 3u, &mc));
    EXPECT_EQ_INT(7, mc);
}

int main(void)
{
    RUN_TEST(converts_positive_negative_and_extremes);
    RUN_TEST(rejects_wrong_or_missing_device);
    RUN_TEST(validates_arguments);
    RUN_TEST(times_out_and_propagates_bus_faults);
    return UTEST_REPORT();
}
