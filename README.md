# `hw-rl-envs-showcase` — Hardware-Backed Embedded Firmware RL Environment

A self-contained **Harbor v1.0** & **Prime Intellect `verifiers`** reinforcement learning environment for bare-metal embedded C firmware debugging under deterministic hardware fault injection.

## Why This Exists

Frontier coding models compile embedded firmware ~99% of the time, yet fail silently at runtime on real hardware faults (bus lockups, clock stretching, EMI corruption, DMA overruns, RTOS priority inversion, flash power-loss).

This public showcase task (**`i2c-bus-lockup-recovery`**) demonstrates our verification methodology:
- The starter firmware compiles cleanly (`gcc -std=c11 -Wall -Wextra -Werror -O2`) and **passes** its nominal smoke test (`make smoke`).
- Under our deterministic register-level I2C bus simulator and 8 hidden hardware fault scenarios (SDA stuck low, 9-clock GPIO SCL bus-clear waveform check, permanent SDA short deadlock check, Sensirion CRC-8 validation, transient NACKs, clock-stretching timeouts), the starter scores **0/8 (`reward = 0.00`)** while the reference oracle scores **8/8 (`reward = 1.00`)**.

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

## Private Commercial Pack (4 Additional Harbor v1.0 Tasks)

Four additional private, non-contaminated Harbor v1.0 embedded firmware environments built to the same verification standard are available for commercial licensing (non-exclusive or exclusive):
1. **`dma-ringbuf-overrun`** — STM32-style circular DMA `NDTR` wrap-around + UART Overrun Error (`ORE`) recovery (8 fault scenarios)
2. **`rtos-priority-inversion-watchdog`** — Preemptive RTOS transitive priority inheritance + hardware watchdog starvation (7 fault scenarios)
3. **`can-busoff-recovery-arb`** — Industrial CAN TX priority queue eviction + ISO 11898 Bus-Off recovery (6 fault scenarios)
4. **`spi-flash-powerloss-atomic`** — 4-sector SPI NOR flash (`1->0` physics, mid-program power-loss torn write, wear budget) (6 fault scenarios)

For evaluation access or custom embedded/RTOS/protocol RL task batches, reach out via GitHub or DataVendor.
