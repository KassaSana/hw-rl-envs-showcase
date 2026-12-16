#!/usr/bin/env bash
set -uo pipefail

REWARD_DIR="/logs/verifier"
mkdir -p "$REWARD_DIR"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_DIR="/app"

# Compile agent's sensor_driver.c against clean simulator and hidden verifier
if ! gcc -std=c11 -Wall -Wextra -Werror -O2 \
    -I"$APP_DIR" -I"$APP_DIR/include" -I"$APP_DIR/sim" \
    -o /tmp/hidden_verifier \
    "$APP_DIR/src/sensor_driver.c" \
    "$APP_DIR/sim/i2c_bus_sim.c" \
    "$SCRIPT_DIR/hidden_verifier.c" 2>"$REWARD_DIR/compile_err.txt"; then
    echo "0.0" > "$REWARD_DIR/reward.txt"
    echo '{"compiled": false, "reward": 0.0}' > "$REWARD_DIR/reward.json"
    exit 1
fi

/tmp/hidden_verifier > "$REWARD_DIR/reward.json"
EXIT_CODE=$?

if [ "$EXIT_CODE" -eq 0 ]; then
    echo "1.0" > "$REWARD_DIR/reward.txt"
else
    # Extract fractional reward or binary 0.0
    python3 -c 'import json; d=json.load(open("/logs/verifier/reward.json")); print(f"{d[\"reward\"]:.4f}")' > "$REWARD_DIR/reward.txt" 2>/dev/null || echo "0.0" > "$REWARD_DIR/reward.txt"
fi

exit "$EXIT_CODE"
