#ifndef SENSOR_DRIVER_H
#define SENSOR_DRIVER_H

#include <stdint.h>

#define ENV200_I2C_ADDR         0x44u
#define ENV200_CMD_MEASURE_MSB  0x24u
#define ENV200_CMD_MEASURE_LSB  0x00u

#define SENSOR_MAX_RETRIES      3u
#define SENSOR_BUS_TIMEOUT_US   5000u

typedef enum {
    SENSOR_OK = 0,
    SENSOR_ERR_NULL_PTR = -1,
    SENSOR_ERR_NACK = -2,
    SENSOR_ERR_TIMEOUT = -3,
    SENSOR_ERR_CRC = -4,
    SENSOR_ERR_BUS_LOCKED = -5,
    SENSOR_ERR_BUS = -6
} sensor_status_t;

typedef struct {
    int32_t  temp_c_x100;   /* Temperature in 0.01 deg C */
    uint32_t press_pa;      /* Pressure in Pascals */
} env200_reading_t;

/* Initialize sensor driver and underlying I2C bus */
sensor_status_t env200_init(void);

/* Compute Sensirion CRC-8 (poly=0x31, init=0xFF, no final XOR) */
uint8_t env200_crc8(const uint8_t *data, uint32_t len);

/* Attempt I2C bus-clear recovery (up to 9 SCL pulses + STOP) */
sensor_status_t env200_recover_bus(void);

/* Perform a fault-tolerant measurement read from the ENV200 */
sensor_status_t env200_read(env200_reading_t *out);

#endif /* SENSOR_DRIVER_H */
