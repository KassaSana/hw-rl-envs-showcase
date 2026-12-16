#include "i2c_bus_sim.h"
#include "../include/hal_i2c.h"
#include "../include/sensor_driver.h"

#include <string.h>

#define SIM_MAX_STATUS_POLLS 20000u

typedef enum {
    TX_IDLE = 0,
    TX_WRITE_CMD,
    TX_READ_DATA
} sim_tx_state_t;

typedef struct {
    sim_config_t cfg;

    /* Bus electrical state */
    bool gpio_mode;
    bool master_scl;
    bool master_sda;
    bool slave_holding_sda_low;
    int  stuck_clocks_remaining;

    /* Peripheral status register */
    uint32_t sr;
    bool     in_transaction;
    sim_tx_state_t tx_state;
    uint8_t  cmd_buf[2];
    uint32_t cmd_len;
    uint8_t  rx_buf[6];
    uint32_t rx_idx;
    bool     measurement_armed;
    int      write_byte_counter;

    /* Timing & telemetry */
    uint64_t tick_us;
    sim_telemetry_t tel;
} sim_state_t;

static sim_state_t g_sim;

static uint8_t sim_crc8(const uint8_t *data, uint32_t len) {
    uint8_t crc = 0xFFu;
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

static void sim_prepare_frame(void) {
    uint8_t t_bytes[2] = {
        (uint8_t)(g_sim.cfg.raw_temp >> 8),
        (uint8_t)(g_sim.cfg.raw_temp & 0xFFu)
    };
    uint8_t p_bytes[2] = {
        (uint8_t)(g_sim.cfg.raw_press >> 8),
        (uint8_t)(g_sim.cfg.raw_press & 0xFFu)
    };

    g_sim.rx_buf[0] = t_bytes[0];
    g_sim.rx_buf[1] = t_bytes[1];
    g_sim.rx_buf[2] = sim_crc8(t_bytes, 2);

    g_sim.rx_buf[3] = p_bytes[0];
    g_sim.rx_buf[4] = p_bytes[1];
    g_sim.rx_buf[5] = sim_crc8(p_bytes, 2);

    if (g_sim.cfg.corrupt_temp_crc_count > 0) {
        g_sim.cfg.corrupt_temp_crc_count--;
        g_sim.rx_buf[0] ^= 0x10u; /* EMI single-bit flip in MSB */
    }
    if (g_sim.cfg.corrupt_press_crc_count > 0) {
        g_sim.cfg.corrupt_press_crc_count--;
        g_sim.rx_buf[3] ^= 0x10u; /* EMI single-bit flip in MSB */
    }
    g_sim.rx_idx = 0;
}

static bool sim_effective_sda(void) {
    if (g_sim.cfg.sda_permanent_short) {
        return false;
    }
    if (g_sim.slave_holding_sda_low) {
        return false;
    }
    return g_sim.master_sda;
}

void sim_reset(const sim_config_t *cfg) {
    memset(&g_sim, 0, sizeof(g_sim));
    if (cfg) {
        g_sim.cfg = *cfg;
    }
    g_sim.master_scl = true;
    g_sim.master_sda = true;
    g_sim.gpio_mode = false;
    g_sim.stuck_clocks_remaining = g_sim.cfg.sda_stuck_clocks_needed;
    g_sim.slave_holding_sda_low = (g_sim.stuck_clocks_remaining > 0) || g_sim.cfg.sda_permanent_short;
    if (g_sim.slave_holding_sda_low) {
        g_sim.sr |= I2C_SR_BUSY;
    }
    g_sim.tel.bus_left_clean = true;
}

void sim_get_telemetry(sim_telemetry_t *out) {
    if (!out) {
        return;
    }
    g_sim.tel.bus_left_clean = (!g_sim.in_transaction && !g_sim.gpio_mode);
    *out = g_sim.tel;
}

/* ---- HAL Implementation ---- */

hal_status_t hal_i2c_init(void) {
    g_sim.tel.bus_init_calls++;
    g_sim.gpio_mode = false;
    g_sim.in_transaction = false;
    g_sim.tx_state = TX_IDLE;
    g_sim.sr &= ~(I2C_SR_NACK | I2C_SR_ARBLOST | I2C_SR_TIMEOUT | I2C_SR_BUS_ERR);
    if (!sim_effective_sda()) {
        g_sim.sr |= I2C_SR_BUSY;
    } else {
        g_sim.sr &= ~I2C_SR_BUSY;
    }
    return HAL_OK;
}

uint32_t hal_i2c_get_status(void) {
    g_sim.tel.status_polls++;
    if (g_sim.tel.status_polls > SIM_MAX_STATUS_POLLS) {
        /* Break infinite polling loops in buggy firmware deterministically */
        g_sim.tel.deadlock_detected = true;
        g_sim.sr &= ~I2C_SR_BUSY;
        g_sim.sr |= I2C_SR_TIMEOUT;
        return g_sim.sr;
    }
    if (!sim_effective_sda()) {
        g_sim.sr |= I2C_SR_BUSY;
    }
    return g_sim.sr;
}

void hal_i2c_clear_errors(void) {
    g_sim.sr &= ~(I2C_SR_NACK | I2C_SR_ARBLOST | I2C_SR_TIMEOUT | I2C_SR_BUS_ERR);
    if (sim_effective_sda() && !g_sim.in_transaction) {
        g_sim.sr &= ~I2C_SR_BUSY;
    }
}

hal_status_t hal_i2c_start(uint8_t addr7, bool is_read) {
    g_sim.tick_us += 20;
    if (g_sim.gpio_mode) {
        g_sim.sr |= I2C_SR_BUS_ERR;
        return HAL_ERR_BUS;
    }
    if (!sim_effective_sda()) {
        g_sim.sr |= I2C_SR_BUSY | I2C_SR_BUS_ERR;
        return HAL_ERR_BUSY;
    }
    g_sim.in_transaction = true;
    g_sim.sr |= I2C_SR_BUSY;

    if (addr7 != ENV200_I2C_ADDR) {
        g_sim.sr |= I2C_SR_NACK;
        return HAL_ERR_NACK;
    }

    if (g_sim.cfg.nack_on_start_count > 0) {
        g_sim.cfg.nack_on_start_count--;
        g_sim.sr |= I2C_SR_NACK;
        return HAL_ERR_NACK;
    }

    if (is_read) {
        if (!g_sim.measurement_armed) {
            g_sim.sr |= I2C_SR_NACK;
            return HAL_ERR_NACK;
        }
        if (g_sim.cfg.clock_stretch_timeout_count > 0) {
            g_sim.cfg.clock_stretch_timeout_count--;
            g_sim.tick_us += SENSOR_BUS_TIMEOUT_US;
            g_sim.sr |= I2C_SR_TIMEOUT;
            return HAL_ERR_TIMEOUT;
        }
        g_sim.tx_state = TX_READ_DATA;
        sim_prepare_frame();
    } else {
        g_sim.tx_state = TX_WRITE_CMD;
        g_sim.cmd_len = 0;
        g_sim.write_byte_counter = 0;
    }
    return HAL_OK;
}

hal_status_t hal_i2c_write_byte(uint8_t byte) {
    g_sim.tick_us += 90;
    if (!g_sim.in_transaction || g_sim.tx_state != TX_WRITE_CMD) {
        g_sim.sr |= I2C_SR_BUS_ERR;
        return HAL_ERR_BUS;
    }
    if (g_sim.cfg.nack_on_write_byte_index == g_sim.write_byte_counter) {
        g_sim.cfg.nack_on_write_byte_index = -1; /* one-shot */
        g_sim.sr |= I2C_SR_NACK;
        return HAL_ERR_NACK;
    }
    g_sim.write_byte_counter++;

    if (g_sim.cmd_len < 2) {
        g_sim.cmd_buf[g_sim.cmd_len++] = byte;
    }
    if (g_sim.cmd_len == 2 &&
        g_sim.cmd_buf[0] == ENV200_CMD_MEASURE_MSB &&
        g_sim.cmd_buf[1] == ENV200_CMD_MEASURE_LSB) {
        g_sim.measurement_armed = true;
    }
    return HAL_OK;
}

hal_status_t hal_i2c_read_byte(uint8_t *out_byte, bool send_ack) {
    (void)send_ack;
    g_sim.tick_us += 90;
    if (!out_byte || !g_sim.in_transaction || g_sim.tx_state != TX_READ_DATA) {
        g_sim.sr |= I2C_SR_BUS_ERR;
        return HAL_ERR_BUS;
    }
    if (g_sim.rx_idx >= 6) {
        g_sim.sr |= I2C_SR_BUS_ERR;
        return HAL_ERR_BUS;
    }
    *out_byte = g_sim.rx_buf[g_sim.rx_idx++];
    return HAL_OK;
}

hal_status_t hal_i2c_stop(void) {
    g_sim.tick_us += 20;
    g_sim.tel.stop_calls++;
    g_sim.in_transaction = false;
    g_sim.tx_state = TX_IDLE;
    if (sim_effective_sda()) {
        g_sim.sr &= ~I2C_SR_BUSY;
    }
    return HAL_OK;
}

void hal_i2c_gpio_mode_enable(bool enable) {
    g_sim.gpio_mode = enable;
    if (enable) {
        g_sim.master_scl = true;
        g_sim.master_sda = true;
    } else {
        if (sim_effective_sda() && !g_sim.in_transaction) {
            g_sim.sr &= ~I2C_SR_BUSY;
        }
    }
}

void hal_i2c_gpio_set_scl(bool high) {
    if (!g_sim.gpio_mode) {
        return;
    }
    bool prev = g_sim.master_scl;
    g_sim.master_scl = high;

    /* Count a complete clock pulse on falling->rising edge */
    if (!prev && high) {
        g_sim.tel.gpio_scl_pulses++;
        if (g_sim.slave_holding_sda_low && !g_sim.cfg.sda_permanent_short) {
            if (g_sim.stuck_clocks_remaining > 0) {
                g_sim.stuck_clocks_remaining--;
                if (g_sim.stuck_clocks_remaining == 0) {
                    g_sim.slave_holding_sda_low = false;
                }
            }
        }
    }
}

void hal_i2c_gpio_set_sda(bool high) {
    if (!g_sim.gpio_mode) {
        return;
    }
    bool prev = g_sim.master_sda;
    g_sim.master_sda = high;

    /* Valid STOP condition in GPIO mode: SDA rising while SCL is high */
    if (!prev && high && g_sim.master_scl && sim_effective_sda()) {
        g_sim.tel.gpio_stop_sequences++;
        g_sim.in_transaction = false;
        g_sim.tx_state = TX_IDLE;
        g_sim.sr &= ~I2C_SR_BUSY;
    }
}

bool hal_i2c_get_sda(void) {
    return sim_effective_sda();
}

bool hal_i2c_get_scl(void) {
    return g_sim.master_scl;
}

void hal_delay_us(uint32_t us) {
    g_sim.tick_us += us;
}

uint64_t hal_get_tick_us(void) {
    return g_sim.tick_us;
}
