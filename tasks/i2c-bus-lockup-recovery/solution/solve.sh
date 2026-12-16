#!/usr/bin/env bash
set -euo pipefail

cat <<'EOF' > /app/src/sensor_driver.c
#include "../include/sensor_driver.h"
#include "../include/hal_i2c.h"

#include <stdbool.h>
#include <stddef.h>

sensor_status_t env200_init(void) {
    if (hal_i2c_init() != HAL_OK) {
        return SENSOR_ERR_BUS;
    }
    return SENSOR_OK;
}

uint8_t env200_crc8(const uint8_t *data, uint32_t len) {
    uint8_t crc = 0xFFu;
    if (data == NULL) {
        return crc;
    }
    for (uint32_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            if (crc & 0x80u) {
                crc = (uint8_t)((crc << 1) ^ 0x31u);
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

sensor_status_t env200_recover_bus(void) {
    hal_i2c_gpio_mode_enable(true);
    hal_i2c_gpio_set_sda(true);
    hal_i2c_gpio_set_scl(true);
    hal_delay_us(5);

    /* Clock SCL up to 9 times until SDA is released high */
    for (int pulse = 0; pulse < 9; pulse++) {
        if (hal_i2c_get_sda()) {
            break;
        }
        hal_i2c_gpio_set_scl(false);
        hal_delay_us(5);
        hal_i2c_gpio_set_scl(true);
        hal_delay_us(5);
    }

    if (!hal_i2c_get_sda()) {
        hal_i2c_gpio_mode_enable(false);
        hal_i2c_clear_errors();
        return SENSOR_ERR_BUS_LOCKED;
    }

    /* Generate a compliant STOP condition: SDA low -> high while SCL is high */
    hal_i2c_gpio_set_scl(false);
    hal_delay_us(5);
    hal_i2c_gpio_set_sda(false);
    hal_delay_us(5);
    hal_i2c_gpio_set_scl(true);
    hal_delay_us(5);
    hal_i2c_gpio_set_sda(true);
    hal_delay_us(5);

    hal_i2c_gpio_mode_enable(false);
    hal_i2c_clear_errors();
    if (hal_i2c_init() != HAL_OK) {
        return SENSOR_ERR_BUS;
    }
    return SENSOR_OK;
}

static sensor_status_t map_hal_err(hal_status_t st) {
    switch (st) {
        case HAL_OK:          return SENSOR_OK;
        case HAL_ERR_NACK:    return SENSOR_ERR_NACK;
        case HAL_ERR_TIMEOUT: return SENSOR_ERR_TIMEOUT;
        case HAL_ERR_BUSY:    return SENSOR_ERR_BUS_LOCKED;
        default:              return SENSOR_ERR_BUS;
    }
}

static sensor_status_t env200_read_once(env200_reading_t *out) {
    /* Bounded wait for bus idle; trigger bus recovery if wedged */
    uint64_t start_us = hal_get_tick_us();
    while ((hal_i2c_get_status() & I2C_SR_BUSY) != 0u) {
        if (!hal_i2c_get_sda() || (hal_get_tick_us() - start_us) >= SENSOR_BUS_TIMEOUT_US) {
            sensor_status_t rec = env200_recover_bus();
            if (rec != SENSOR_OK) {
                return rec;
            }
            break;
        }
        hal_delay_us(10);
    }

    /* Phase 1: send measurement command */
    hal_status_t hst = hal_i2c_start(ENV200_I2C_ADDR, false);
    if (hst != HAL_OK) {
        hal_i2c_stop();
        hal_i2c_clear_errors();
        return map_hal_err(hst);
    }

    hst = hal_i2c_write_byte(ENV200_CMD_MEASURE_MSB);
    if (hst != HAL_OK) {
        hal_i2c_stop();
        hal_i2c_clear_errors();
        return map_hal_err(hst);
    }

    hst = hal_i2c_write_byte(ENV200_CMD_MEASURE_LSB);
    if (hst != HAL_OK) {
        hal_i2c_stop();
        hal_i2c_clear_errors();
        return map_hal_err(hst);
    }

    hal_i2c_stop();
    hal_delay_us(500);

    /* Phase 2: read 6-byte frame */
    uint8_t buf[6] = {0};
    hst = hal_i2c_start(ENV200_I2C_ADDR, true);
    if (hst != HAL_OK) {
        hal_i2c_stop();
        hal_i2c_clear_errors();
        return map_hal_err(hst);
    }

    for (int i = 0; i < 6; i++) {
        hst = hal_i2c_read_byte(&buf[i], i < 5);
        if (hst != HAL_OK) {
            hal_i2c_stop();
            hal_i2c_clear_errors();
            return map_hal_err(hst);
        }
    }
    hal_i2c_stop();

    /* Verify Sensirion CRC-8 for temperature and pressure */
    if (env200_crc8(&buf[0], 2) != buf[2] || env200_crc8(&buf[3], 2) != buf[5]) {
        return SENSOR_ERR_CRC;
    }

    uint16_t raw_temp = (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    uint16_t raw_press = (uint16_t)(((uint16_t)buf[3] << 8) | buf[4]);

    /* Commit to caller struct only after full validation */
    out->temp_c_x100 = -4500 + (int32_t)(((uint64_t)raw_temp * 17500ULL) / 65535ULL);
    out->press_pa = 30000u + (uint32_t)(((uint64_t)raw_press * 90000ULL) / 65535ULL);
    return SENSOR_OK;
}

sensor_status_t env200_read(env200_reading_t *out) {
    if (out == NULL) {
        return SENSOR_ERR_NULL_PTR;
    }

    sensor_status_t last_err = SENSOR_ERR_BUS;
    for (uint32_t attempt = 0; attempt < SENSOR_MAX_RETRIES; attempt++) {
        env200_reading_t tmp = {0};
        last_err = env200_read_once(&tmp);
        if (last_err == SENSOR_OK) {
            *out = tmp;
            return SENSOR_OK;
        }
        if (last_err == SENSOR_ERR_BUS_LOCKED) {
            /* Hardware line permanently shorted; no point retrying */
            return last_err;
        }
        hal_delay_us(100);
    }
    return last_err;
}
EOF
