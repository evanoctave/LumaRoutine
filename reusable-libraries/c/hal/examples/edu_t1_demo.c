/* Run the made-up EDU-T1 driver against a simulated device on the mock I2C bus. */
#include <stdio.h>

#include "edu_t1.h"
#include "eos/hal/mock/i2c.h"

/* The "chip": starting a conversion produces 23.5 C (376 steps) at once. */
static void chip_on_write(eos_hal_mock_i2c_dev_t *chip, uint8_t reg, uint8_t value)
{
    if (reg == EDU_T1_REG_CTRL && (value & EDU_T1_CTRL_START) != 0u) {
        chip->regs[EDU_T1_REG_TEMP] = 0x01u;
        chip->regs[EDU_T1_REG_TEMP + 1u] = 0x78u;
        chip->regs[EDU_T1_REG_STATUS] = EDU_T1_STATUS_READY;
    }
}

int main(void)
{
    static eos_hal_mock_i2c_t wire;
    static eos_hal_mock_i2c_dev_t chip;
    if (eos_hal_mock_i2c_init(&wire) != EOS_OK ||
        eos_hal_mock_i2c_dev_init(&chip, EDU_T1_ADDR) != EOS_OK ||
        eos_hal_mock_i2c_attach(&wire, &chip) != EOS_OK) {
        return 1;
    }
    chip.regs[EDU_T1_REG_ID] = EDU_T1_ID;
    chip.on_write = chip_on_write;

    eos_hal_i2c_t bus = eos_hal_mock_i2c_iface(&wire);
    edu_t1_t sensor;
    int32_t mc = 0;
    eos_status_t st = edu_t1_init(&sensor, &bus, EDU_T1_ADDR);
    if (st == EOS_OK) {
        st = edu_t1_read_millicelsius(&sensor, 10u, &mc);
    }
    if (st != EOS_OK) {
        printf("sensor failed: %s\n", eos_status_str(st));
        return 1;
    }
    printf("temperature: %ld.%03ld C\n", (long)(mc / 1000), (long)(mc % 1000));

    (void)eos_hal_mock_i2c_set_stuck(&wire, true);
    st = edu_t1_read_millicelsius(&sensor, 10u, &mc);
    printf("with the bus stuck: %s\n", eos_status_name(st));
    return st == EOS_HAL_I2C_ERR_TIMEOUT ? 0 : 1;
}
