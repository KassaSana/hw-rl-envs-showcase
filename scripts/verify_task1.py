"""Local Windows/Linux verifier for Task 1 (i2c-bus-lockup-recovery).

Proves three Harbor quality invariants:
1. Buggy starter firmware compiles cleanly (-Wall -Wextra -Werror) and PASSES smoke_test.
2. Buggy starter firmware FAILS hidden_verifier (reward = 0.0).
3. Oracle solution (extracted from solution/solve.sh) compiles cleanly and PASSES hidden_verifier (reward = 1.0, 8/8).
"""

import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

TASK_DIR = Path(__file__).resolve().parent.parent / "tasks" / "i2c-bus-lockup-recovery"
WS_DIR = TASK_DIR / "environment" / "workspace"
TESTS_DIR = TASK_DIR / "tests"
SOLVE_SH = TASK_DIR / "solution" / "solve.sh"

CFLAGS = ["-std=c11", "-Wall", "-Wextra", "-Werror", "-O2"]


def run_cmd(cmd, cwd=None):
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)


def compile_and_run(driver_c: Path, test_c: Path, out_bin: Path):
    cmd = [
        "gcc",
        *CFLAGS,
        f"-I{WS_DIR}",
        f"-I{WS_DIR / 'include'}",
        f"-I{WS_DIR / 'sim'}",
        "-o",
        str(out_bin),
        str(driver_c),
        str(WS_DIR / "sim" / "i2c_bus_sim.c"),
        str(test_c),
    ]
    comp = run_cmd(cmd)
    if comp.returncode != 0:
        raise RuntimeError(f"Compile failed:\n{comp.stderr}")
    return run_cmd([str(out_bin)])


def extract_oracle_c() -> str:
    text = SOLVE_SH.read_text(encoding="utf-8")
    m = re.search(r"cat <<'EOF' > /app/src/sensor_driver\.c\n(.*?)\nEOF", text, re.S)
    if not m:
        raise RuntimeError("Could not extract oracle C source from solve.sh")
    return m.group(1)


def main():
    exe = ".exe" if os.name == "nt" else ""
    with tempfile.TemporaryDirectory() as td:
        td_path = Path(td)

        # 1. Starter firmware vs smoke test
        smoke_res = compile_and_run(
            WS_DIR / "src" / "sensor_driver.c",
            WS_DIR / "tests" / "smoke_test.c",
            td_path / f"smoke_starter{exe}",
        )
        print("[1] Starter vs smoke_test:", "PASS" if smoke_res.returncode == 0 else "FAIL")
        print("   ", smoke_res.stdout.strip())
        assert smoke_res.returncode == 0, "Starter should pass smoke_test!"

        # 2. Starter firmware vs hidden verifier
        hidden_starter = compile_and_run(
            WS_DIR / "src" / "sensor_driver.c",
            TESTS_DIR / "hidden_verifier.c",
            td_path / f"hidden_starter{exe}",
        )
        starter_json = json.loads(hidden_starter.stdout)
        print(
            f"[2] Starter vs hidden_verifier: {starter_json['passed']}/{starter_json['total']} "
            f"(reward={starter_json['reward']})"
        )
        assert hidden_starter.returncode != 0 and starter_json["reward"] < 1.0, (
            "Starter must fail hidden_verifier!"
        )

        # 3. Oracle firmware vs hidden verifier
        oracle_c = td_path / "sensor_driver_oracle.c"
        oracle_c.write_text(extract_oracle_c(), encoding="utf-8")

        hidden_oracle = compile_and_run(
            oracle_c,
            TESTS_DIR / "hidden_verifier.c",
            td_path / f"hidden_oracle{exe}",
        )
        oracle_json = json.loads(hidden_oracle.stdout)
        print(
            f"[3] Oracle  vs hidden_verifier: {oracle_json['passed']}/{oracle_json['total']} "
            f"(reward={oracle_json['reward']})"
        )
        assert hidden_oracle.returncode == 0 and oracle_json["reward"] == 1.0, (
            f"Oracle must pass 100%! Output:\n{hidden_oracle.stdout}"
        )

    print("\nALL HARBOR TASK INVARIANTS VERIFIED!")


if __name__ == "__main__":
    main()
