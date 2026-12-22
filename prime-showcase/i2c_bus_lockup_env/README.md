# `i2c-bus-lockup-recovery` (Prime Intellect Environments Hub Showcase)

Public showcase task from the **hw-rl-envs** embedded firmware RL benchmark suite.

## Push to Prime Intellect Environments Hub

```bash
uv tool install prime
prime login
cd prime-showcase/i2c_bus_lockup_env
prime env push
```

## What This Evaluates
- Compile-clean (`-Wall -Wextra -Werror`) bare-metal C firmware that passes nominal smoke tests but fails under 8 injected hardware faults (SDA stuck low, 9-clock GPIO SCL bus-clear waveform verification, permanent SDA short deadlock check, Sensirion CRC-8 validation, NACK recovery, clock-stretch timeout).
- Four more tasks in the same format are not public. See the main README.
