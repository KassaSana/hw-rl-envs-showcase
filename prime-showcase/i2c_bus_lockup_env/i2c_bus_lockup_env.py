"""Prime Intellect `verifiers` environment wrapper for Task 1 (i2c-bus-lockup-recovery).

Allows publishing the public showcase task to Prime Intellect's Environments Hub
(`prime env push`) while reusing the exact Harbor C simulator and hidden verifier.
"""

from __future__ import annotations

import json
import os
import re
import subprocess
import tempfile
from pathlib import Path
from typing import Any

from datasets import Dataset
import verifiers as vf

TASK_ROOT = Path(__file__).resolve().parents[2] / "tasks" / "i2c-bus-lockup-recovery"
WS_DIR = TASK_ROOT / "environment" / "workspace"
HIDDEN_VERIFIER_C = TASK_ROOT / "tests" / "hidden_verifier.c"
INSTRUCTION_MD = TASK_ROOT / "instruction.md"


def _extract_c_code(completion: str) -> str:
    """Extract the final C code block from the model completion."""
    blocks = re.findall(r"```(?:c|C)?\s*\n(.*?)```", completion, re.DOTALL)
    if blocks:
        return blocks[-1].strip()
    return completion.strip()


def _evaluate_driver_c(driver_code: str) -> tuple[float, dict[str, Any]]:
    """Compile candidate sensor_driver.c against deterministic I2C simulator & hidden verifier."""
    exe = ".exe" if os.name == "nt" else ""
    with tempfile.TemporaryDirectory() as td:
        td_path = Path(td)
        cand_c = td_path / "sensor_driver.c"
        cand_c.write_text(driver_code, encoding="utf-8")
        out_bin = td_path / f"verifier{exe}"

        cmd = [
            "gcc",
            "-std=c11",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-O2",
            f"-I{WS_DIR}",
            f"-I{WS_DIR / 'include'}",
            f"-I{WS_DIR / 'sim'}",
            "-o",
            str(out_bin),
            str(cand_c),
            str(WS_DIR / "sim" / "i2c_bus_sim.c"),
            str(HIDDEN_VERIFIER_C),
        ]
        comp = subprocess.run(cmd, capture_output=True, text=True, timeout=15)
        if comp.returncode != 0:
            return 0.0, {"compiled": False, "stderr": comp.stderr[:1000]}

        run = subprocess.run([str(out_bin)], capture_output=True, text=True, timeout=15)
        try:
            payload = json.loads(run.stdout)
            return float(payload.get("reward", 0.0)), payload
        except Exception:
            return 0.0, {"compiled": True, "parse_error": run.stdout[:500]}


def _build_prompt() -> str:
    instruction = INSTRUCTION_MD.read_text(encoding="utf-8")
    hal_h = (WS_DIR / "include" / "hal_i2c.h").read_text(encoding="utf-8")
    drv_h = (WS_DIR / "include" / "sensor_driver.h").read_text(encoding="utf-8")
    starter_c = (WS_DIR / "src" / "sensor_driver.c").read_text(encoding="utf-8")
    return (
        f"{instruction}\n\n"
        f"### include/hal_i2c.h\n```c\n{hal_h}\n```\n\n"
        f"### include/sensor_driver.h\n```c\n{drv_h}\n```\n\n"
        f"### Current buggy src/sensor_driver.c\n```c\n{starter_c}\n```\n\n"
        "Return the complete fixed `src/sensor_driver.c` inside a single ```c code block."
    )


def hw_verifier_reward(completion: Any, **_kwargs: Any) -> float:
    text = completion if isinstance(completion, str) else completion[-1]["content"]
    code = _extract_c_code(text)
    reward, _ = _evaluate_driver_c(code)
    return reward


def load_environment(**kwargs: Any) -> vf.Environment:
    dataset = Dataset.from_list(
        [
            {
                "question": _build_prompt(),
                "answer": "8/8 hidden hardware fault-injection tests passing",
            }
        ]
    )
    rubric = vf.Rubric(funcs=[hw_verifier_reward], weights=[1.0])
    return vf.SingleTurnEnv(dataset=dataset, rubric=rubric, **kwargs)
