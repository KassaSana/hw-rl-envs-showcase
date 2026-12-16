#ifndef HAL_I2C_H
#define HAL_I2C_H

#include <stdbool.h>
#include <stdint.h>

/* I2C controller status register flags */
#define I2C_SR_BUSY     (1u << 0)
#define I2C_SR_NACK     (1u << 1)
#define I2C_SR_ARBLOST  (1u << 2)
#define I2C_SR_TIMEOUT  (1u << 3)
#define I2C_SR_BUS_ERR  (1u << 4)

/* HAL return codes */
typedef enum {
    HAL_OK = 0,
    HAL_ERR_NACK = -1,
    HAL_ERR_TIMEOUT = -2,
    HAL_ERR_BUS = -3,
    HAL_ERR_BUSY = -4
} hal_status_t;

/* Peripheral control */
hal_status_t hal_i2c_init(void);
uint32_t     hal_i2c_get_status(void);
void         hal_i2c_clear_errors(void);

/* Bus transactions (7-bit address, rw=0 for write, rw=1 for read) */
hal_status_t hal_i2c_start(uint8_t addr7, bool is_read);
hal_status_t hal_i2c_write_byte(uint8_t byte);
hal_status_t hal_i2c_read_byte(uint8_t *out_byte, bool send_ack);
hal_status_t hal_i2c_stop(void);

/* GPIO bit-bang override for I2C bus-clear recovery */
void hal_i2c_gpio_mode_enable(bool enable);
void hal_i2c_gpio_set_scl(bool high);
void hal_i2c_gpio_set_sda(bool high);
bool hal_i2c_get_sda(void);
bool hal_i2c_get_scl(void);

/* Deterministic microsecond timing */
void     hal_delay_us(uint32_t us);
uint64_t hal_get_tick_us(void);

#endif /* HAL_I2C_H */
