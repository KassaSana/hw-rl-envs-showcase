#ifndef I2C_BUS_SIM_H
#define I2C_BUS_SIM_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t raw_temp;
    uint16_t raw_press;

    /* Fault injection knobs */
    int  nack_on_start_count;       /* Number of initial STARTs to NACK */
    int  nack_on_write_byte_index;  /* -1 = disabled; 0..N = NACK on Nth write byte (one-shot) */
    int  corrupt_temp_crc_count;    /* Number of read frames with flipped bit in temp payload */
    int  corrupt_press_crc_count;   /* Number of read frames with flipped bit in press payload */
    int  sda_stuck_clocks_needed;   /* >0: SDA held low until this many SCL falling->rising pulses */
    bool sda_permanent_short;       /* true: SDA permanently shorted to GND */
    int  clock_stretch_timeout_count; /* Number of reads that suffer clock-stretch timeout */
} sim_config_t;

typedef struct {
    uint32_t gpio_scl_pulses;
    uint32_t gpio_stop_sequences;
    uint32_t bus_init_calls;
    uint32_t stop_calls;
    uint32_t status_polls;
    bool     bus_left_clean;
    bool     deadlock_detected;
} sim_telemetry_t;

void sim_reset(const sim_config_t *cfg);
void sim_get_telemetry(sim_telemetry_t *out);

#endif /* I2C_BUS_SIM_H */
