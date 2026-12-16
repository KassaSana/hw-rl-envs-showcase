#include "include/sensor_driver.h"
#include "sim/i2c_bus_sim.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    bool (*fn)(void);
} test_case_t;

static sim_config_t base_cfg(void) {
    sim_config_t c;
    memset(&c, 0, sizeof(c));
    c.raw_temp = 26214u;   /* 25.00 C */
    c.raw_press = 51928u;  /* 101325 Pa */
    c.nack_on_write_byte_index = -1;
    return c;
}

static bool reading_matches_nominal(const env200_reading_t *r) {
    return (r->temp_c_x100 >= 2495 && r->temp_c_x100 <= 2505) &&
           (r->press_pa >= 101250u && r->press_pa <= 101400u);
}

/* 1. Nominal read + CRC-8 unit check */
static bool test_nominal_and_crc(void) {
    uint8_t vec[2] = {0xBEu, 0xEFu};
    if (env200_crc8(vec, 2) != 0x92u) {
        return false;
    }
    sim_config_t cfg = base_cfg();
    sim_reset(&cfg);
    if (env200_init() != SENSOR_OK) return false;

    env200_reading_t r = {0};
    if (env200_read(&r) != SENSOR_OK) return false;
    if (!reading_matches_nominal(&r)) return false;

    sim_telemetry_t tel;
    sim_get_telemetry(&tel);
    return tel.bus_left_clean && !tel.deadlock_detected;
}

/* 2. Transient NACK on address START (2 NACKs then ACK) */
static bool test_transient_start_nack(void) {
    sim_config_t cfg = base_cfg();
    cfg.nack_on_start_count = 2;
    sim_reset(&cfg);
    env200_init();

    env200_reading_t r = {0};
    if (env200_read(&r) != SENSOR_OK) return false;
    if (!reading_matches_nominal(&r)) return false;

    sim_telemetry_t tel;
    sim_get_telemetry(&tel);
    return tel.bus_left_clean && !tel.deadlock_detected;
}

/* 3. Transient NACK mid-command write */
static bool test_transient_write_nack(void) {
    sim_config_t cfg = base_cfg();
    cfg.nack_on_write_byte_index = 1;
    sim_reset(&cfg);
    env200_init();

    env200_reading_t r = {0};
    if (env200_read(&r) != SENSOR_OK) return false;
    if (!reading_matches_nominal(&r)) return false;

    sim_telemetry_t tel;
    sim_get_telemetry(&tel);
    return tel.bus_left_clean && !tel.deadlock_detected;
}

/* 4. Transient EMI CRC corruption on temperature (1 bad frame, then good) */
static bool test_transient_emi_crc(void) {
    sim_config_t cfg = base_cfg();
    cfg.corrupt_temp_crc_count = 1;
    sim_reset(&cfg);
    env200_init();

    env200_reading_t r = {0};
    if (env200_read(&r) != SENSOR_OK) return false;
    if (!reading_matches_nominal(&r)) return false;

    sim_telemetry_t tel;
    sim_get_telemetry(&tel);
    return tel.bus_left_clean && !tel.deadlock_detected;
}

/* 5. Persistent EMI CRC corruption (> max retries) preserves caller output */
static bool test_persistent_crc_preserves_output(void) {
    sim_config_t cfg = base_cfg();
    cfg.corrupt_press_crc_count = 10;
    sim_reset(&cfg);
    env200_init();

    env200_reading_t r = { .temp_c_x100 = 1234, .press_pa = 99999u };
    sensor_status_t st = env200_read(&r);
    if (st != SENSOR_ERR_CRC) return false;
    if (r.temp_c_x100 != 1234 || r.press_pa != 99999u) return false;

    sim_telemetry_t tel;
    sim_get_telemetry(&tel);
    return tel.bus_left_clean && !tel.deadlock_detected;
}

/* 6. SDA stuck low (requires 6 SCL pulses + GPIO STOP to release) */
static bool test_sda_stuck_low_recovery(void) {
    sim_config_t cfg = base_cfg();
    cfg.sda_stuck_clocks_needed = 6;
    sim_reset(&cfg);
    env200_init();

    env200_reading_t r = {0};
    if (env200_read(&r) != SENSOR_OK) return false;
    if (!reading_matches_nominal(&r)) return false;

    sim_telemetry_t tel;
    sim_get_telemetry(&tel);
    /* Verify genuine hardware bus-clear waveform occurred */
    if (tel.deadlock_detected) return false;
    if (!tel.bus_left_clean) return false;
    if (tel.gpio_scl_pulses < 6 || tel.gpio_scl_pulses > 18) return false;
    if (tel.gpio_stop_sequences < 1) return false;
    return true;
}

/* 7. Permanent SDA short to GND must NOT deadlock and must return BUS_LOCKED */
static bool test_permanent_sda_short(void) {
    sim_config_t cfg = base_cfg();
    cfg.sda_permanent_short = true;
    sim_reset(&cfg);
    env200_init();

    env200_reading_t r = { .temp_c_x100 = 2222, .press_pa = 88888u };
    sensor_status_t st = env200_read(&r);
    if (st != SENSOR_ERR_BUS_LOCKED) return false;
    if (r.temp_c_x100 != 2222 || r.press_pa != 88888u) return false;

    sim_telemetry_t tel;
    sim_get_telemetry(&tel);
    if (tel.deadlock_detected) return false;
    if (tel.gpio_scl_pulses < 9) return false;
    return true;
}

/* 8. Clock-stretching timeout recovers cleanly on retry */
static bool test_clock_stretch_timeout_recovery(void) {
    sim_config_t cfg = base_cfg();
    cfg.clock_stretch_timeout_count = 1;
    sim_reset(&cfg);
    env200_init();

    env200_reading_t r = {0};
    if (env200_read(&r) != SENSOR_OK) return false;
    if (!reading_matches_nominal(&r)) return false;

    sim_telemetry_t tel;
    sim_get_telemetry(&tel);
    return tel.bus_left_clean && !tel.deadlock_detected;
}

int main(void) {
    const test_case_t tests[] = {
        {"nominal_and_crc", test_nominal_and_crc},
        {"transient_start_nack", test_transient_start_nack},
        {"transient_write_nack", test_transient_write_nack},
        {"transient_emi_crc", test_transient_emi_crc},
        {"persistent_crc_preserves_output", test_persistent_crc_preserves_output},
        {"sda_stuck_low_recovery", test_sda_stuck_low_recovery},
        {"permanent_sda_short", test_permanent_sda_short},
        {"clock_stretch_timeout_recovery", test_clock_stretch_timeout_recovery}
    };

    int total = (int)(sizeof(tests) / sizeof(tests[0]));
    int passed = 0;

    printf("{\n  \"tests\": {\n");
    for (int i = 0; i < total; i++) {
        bool ok = tests[i].fn();
        if (ok) {
            passed++;
        }
        printf("    \"%s\": %s%s\n",
               tests[i].name,
               ok ? "true" : "false",
               (i + 1 < total) ? "," : "");
    }
    double score = (double)passed / (double)total;
    printf("  },\n  \"passed\": %d,\n  \"total\": %d,\n  \"reward\": %.4f\n}\n",
           passed, total, score);

    return (passed == total) ? 0 : 1;
}
