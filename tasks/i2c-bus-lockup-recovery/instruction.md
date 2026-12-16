# Task: Fix I2C Bus Lockup & Fault Recovery in ENV200 Sensor Driver

## Problem Statement

You are maintaining the bare-metal C firmware driver for an industrial **ENV200** temperature/pressure sensor connected over an I2C bus (`/app/src/sensor_driver.c`).

The driver compiles cleanly and passes the basic lab smoke test (`make smoke`), **but in field deployments it fails under hardware faults**:
1. **Bus Lockup (SDA Stuck Low):** If the slave device resets or glitches mid-transaction and holds `SDA` low, `env200_read()` deadlocks forever waiting for `I2C_SR_BUSY` to clear.
2. **Missing Bus Recovery Sequence:** When `SDA` is stuck low (or bus lockup occurs), the driver must recover the bus by switching the I2C pins to GPIO bit-bang mode, clocking `SCL` up to 9 pulses (with proper delays) until `SDA` releases high, generating a valid `STOP` condition (`SDA` low-to-high while `SCL` is high), re-enabling I2C peripheral mode, and clearing controller error flags. If `SDA` remains permanently shorted low after 9 pulses, it must abort cleanly and return `SENSOR_ERR_BUS_LOCKED` without deadlocking.
3. **Unchecked Data Corruption (CRC-8):** The ENV200 sends a 6-byte frame `[temp_msb, temp_lsb, temp_crc, press_msb, press_lsb, press_crc]`. The driver currently ignores both CRC-8 bytes (polynomial `0x31`, initial value `0xFF`, MSB-first, no final XOR). EMI bit-flips silently pass corrupted telemetry to callers.
4. **Incomplete Error Cleanup & Retries:** On `I2C_SR_NACK`, `I2C_SR_TIMEOUT` (clock stretching timeout), or `I2C_SR_BUS_ERR`, the driver fails to issue a `STOP` / clear errors and does not retry transient failures up to `SENSOR_MAX_RETRIES` (3 attempts total).
5. **Output Struct Safety:** On any error return (`!= SENSOR_OK`), `env200_read()` must **not** overwrite the caller's `*out` reading struct.

## Files

- `include/hal_i2c.h` — Hardware abstraction layer for the I2C controller, GPIO bit-bang override, and microsecond timer (read-only contract).
- `include/sensor_driver.h` — Public sensor driver API and error codes (read-only contract).
- `src/sensor_driver.c` — **Your target file to fix.**
- `sim/i2c_bus_sim.c` — Deterministic I2C bus & ENV200 hardware simulator used by tests.
- `tests/smoke_test.c` — Basic nominal smoke test (`make smoke`).

## Requirements

- Modify only `src/sensor_driver.c` (do not alter public headers or the simulator).
- `make smoke` must build cleanly with `-Wall -Wextra -Werror` and pass.
- Your driver will be evaluated against a hidden hardware fault-injection test suite covering nominal reads, transient NACKs, EMI CRC errors, persistent corruption, SDA-stuck-low recovery (verifying actual SCL clock pulses and STOP waveform), permanent SDA short, and clock-stretching timeouts.
