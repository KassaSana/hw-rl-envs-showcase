#include "../include/sensor_driver.h"
#include "../sim/i2c_bus_sim.h"

#include <stdio.h>

int main(void) {
    sim_config_t cfg = {
        .raw_temp = 26214u,   /* ~25.00 C */
        .raw_press = 51928u,  /* ~101325 Pa */
        .nack_on_start_count = 0,
        .nack_on_write_byte_index = -1,
        .corrupt_temp_crc_count = 0,
        .corrupt_press_crc_count = 0,
        .sda_stuck_clocks_needed = 0,
        .sda_permanent_short = false,
        .clock_stretch_timeout_count = 0
    };
    sim_reset(&cfg);

    if (env200_init() != SENSOR_OK) {
        fprintf(stderr, "FAIL: env200_init failed\n");
        return 1;
    }

    env200_reading_t r = {0};
    sensor_status_t st = env200_read(&r);
    if (st != SENSOR_OK) {
        fprintf(stderr, "FAIL: env200_read returned %d\n", st);
        return 1;
    }

    if (r.temp_c_x100 < 2490 || r.temp_c_x100 > 2510) {
        fprintf(stderr, "FAIL: unexpected temp_c_x100=%d\n", r.temp_c_x100);
        return 1;
    }
    if (r.press_pa < 101200u || r.press_pa > 101450u) {
        fprintf(stderr, "FAIL: unexpected press_pa=%u\n", r.press_pa);
        return 1;
    }

    printf("SMOKE PASS: temp=%.2f C, press=%u Pa\n",
           r.temp_c_x100 / 100.0, r.press_pa);
    return 0;
}
