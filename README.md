# hw-rl-envs-showcase

[![ci](https://github.com/KassaSana/hw-rl-envs-showcase/actions/workflows/ci.yml/badge.svg)](https://github.com/KassaSana/hw-rl-envs-showcase/actions/workflows/ci.yml)

A firmware debugging task for coding agents. The agent gets an I2C sensor driver in C that compiles and passes its basic test, but fails when the bus misbehaves. A simulator injects the faults, so no hardware is needed. Packaged for Harbor v1.0 and Prime Intellect `verifiers`.

## Why This Exists

Firmware can compile cleanly and pass a basic test while still failing when a bus locks up or a sensor returns corrupted data. The `i2c-bus-lockup-recovery` task checks for that:
- The starter firmware compiles cleanly (`gcc -std=c11 -Wall -Wextra -Werror -O2`) and **passes** its nominal smoke test (`make smoke`).
- Under a deterministic register-level I2C bus simulator and 8 hidden hardware fault scenarios (SDA stuck low, 9-clock GPIO SCL bus-clear waveform check, permanent SDA short deadlock check, Sensirion CRC-8 validation, transient NACKs, clock-stretching timeouts), the starter scores **0/8 (`reward = 0.00`)** while the reference oracle scores **8/8 (`reward = 1.00`)**.

## Verified Results

| Implementation | `smoke_test` | `hidden_verifier` (8 hardware faults) | Reward |
|---|:---:|:---:|---:|
| Buggy starter (`src/sensor_driver.c`) | PASS | 0/8 | `0.00` |
| Reference oracle (`solution/solve.sh`) | PASS | **8/8** | **`1.00`** |

## Quick Local Verification (No Docker Required)

```bash
python scripts/verify_task1.py
```

## Harbor v1.0 Layout

```text
tasks/i2c-bus-lockup-recovery/
├── instruction.md
├── task.toml
├── environment/
│   ├── Dockerfile
│   └── workspace/
│       ├── Makefile
│       ├── include/          # hal_i2c.h, sensor_driver.h
│       ├── src/              # buggy starter sensor_driver.c
│       ├── sim/              # deterministic I2C bus & fault-injection simulator
│       └── tests/            # nominal smoke_test.c (passes on starter)
├── solution/
│   └── solve.sh              # verified 8/8 oracle patch
└── tests/
    ├── test.sh               # Harbor verifier writing /logs/verifier/reward.{txt,json}
    └── hidden_verifier.c     # 8 hardware fault-injection & waveform assertions
```

## Prime Intellect Environments Hub

```bash
uv tool install prime
prime login
cd prime-showcase/i2c_bus_lockup_env
prime env push
```

## Related tasks

I have four more tasks in the same format that are not public: DMA ring-buffer overrun, RTOS priority inversion with a watchdog, CAN bus-off recovery, and SPI flash power loss. To ask about them, reach out through my GitHub profile.
