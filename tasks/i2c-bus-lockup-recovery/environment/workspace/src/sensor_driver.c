#include "../include/sensor_driver.h"
#include "../include/hal_i2c.h"

#include <stddef.h>

/*
 * ENV200 Industrial Temperature & Pressure Sensor Driver
 *
 * NOTE: This starter implementation passes basic nominal lab tests
 * but contains field-reported hardware fault handling bugs.
 */

sensor_status_t env200_init(void) {
    if (hal_i2c_init() != HAL_OK) {
        return SENSOR_ERR_BUS;
    }
    return SENSOR_OK;
}

uint8_t env200_crc8(const uint8_t *data, uint32_t len) {
    (void)data;
    (void)len;
    /* BUG: Stubbed CRC-8 implementation */
    return 0x00u;
}

sensor_status_t env200_recover_bus(void) {
    /* BUG: Does not perform 9-clock GPIO bus-clear recovery */
    hal_i2c_clear_errors();
    return SENSOR_OK;
}

sensor_status_t env200_read(env200_reading_t *out) {
    if (out == NULL) {
        return SENSOR_ERR_NULL_PTR;
    }

    /* BUG: Unbounded wait deadlocks when SDA is stuck low! */
    while (hal_i2c_get_status() & I2C_SR_BUSY) {
        hal_delay_us(10);
    }

    /* Send measurement command */
    if (hal_i2c_start(ENV200_I2C_ADDR, false) != HAL_OK) {
        return SENSOR_ERR_NACK;
    }
    if (hal_i2c_write_byte(ENV200_CMD_MEASURE_MSB) != HAL_OK) {
        return SENSOR_ERR_NACK;
    }
    if (hal_i2c_write_byte(ENV200_CMD_MEASURE_LSB) != HAL_OK) {
        return SENSOR_ERR_NACK;
    }
    hal_i2c_stop();

    hal_delay_us(500);

    /* Read 6-byte measurement frame */
    uint8_t buf[6] = {0};
    if (hal_i2c_start(ENV200_I2C_ADDR, true) != HAL_OK) {
        return SENSOR_ERR_NACK;
    }
    for (int i = 0; i < 6; i++) {
        if (hal_i2c_read_byte(&buf[i], i < 5) != HAL_OK) {
            return SENSOR_ERR_BUS;
        }
    }
    hal_i2c_stop();

    /* BUG: Ignores buf[2] (temp CRC) and buf[5] (press CRC) */
    uint16_t raw_temp = (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    uint16_t raw_press = (uint16_t)(((uint16_t)buf[3] << 8) | buf[4]);

    out->temp_c_x100 = -4500 + (int32_t)(((uint64_t)raw_temp * 17500ULL) / 65535ULL);
    out->press_pa = 30000u + (uint32_t)(((uint64_t)raw_press * 90000ULL) / 65535ULL);

    return SENSOR_OK;
}
