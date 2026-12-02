"""Verify generated SysConfig and target maps remain output-disabled."""

from __future__ import annotations

import argparse
import csv
from pathlib import Path
import re
import sys


FORBIDDEN_LINKED_SYMBOLS = (
    "Board_init",
    "Device_init",
    "SYSCTL_init",
    "PinMux_init",
    "GPIO_",
    "EPWM_",
    "ADC_",
    "SPI_",
    "CAN_",
    "SCI_",
    "EQEP_",
    "XBAR_",
    "INPUTXBAR_",
    "OUTPUTXBAR_",
    "CMPSS_",
    "SDFM_",
    "DAC_",
    "hmc_state_machine_request_arm",
    "hmc_state_machine_request_start",
    "hmc_state_machine_pwm_permitted",
)


def strip_comments(text: str) -> str:
    without_block_comments = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//.*", "", without_block_comments)


def verify(syscfg_dir: Path, map_files: list[Path]) -> list[str]:
    errors: list[str] = []
    pinmux_path = syscfg_dir / "pinmux.csv"
    board_source_path = syscfg_dir / "board.c"

    if not pinmux_path.is_file():
        errors.append(f"missing SysConfig pinmux report: {pinmux_path}")
    else:
        with pinmux_path.open(encoding="utf-8", newline="") as handle:
            reader = csv.DictReader(handle)
            for row in reader:
                normalized = {
                    key.strip(): value.strip()
                    for key, value in row.items()
                    if key is not None and isinstance(value, str)
                }
                name = normalized.get("Name", "")
                selected_mode = normalized.get("Selected Mode", "")
                if (("GPIO" in name) or ("AIO" in name)) and selected_mode:
                    errors.append(
                        "generated SysConfig selects a GPIO or analog mode: "
                        f"{name} -> {selected_mode}"
                    )

    if not board_source_path.is_file():
        errors.append(f"missing generated SysConfig board source: {board_source_path}")
    else:
        board_source = strip_comments(board_source_path.read_text(encoding="utf-8"))
        pinmux_init = re.search(
            r"void\s+PinMux_init\s*\(\s*\)\s*\{(?P<body>.*?)^\}",
            board_source,
            flags=re.DOTALL | re.MULTILINE,
        )
        if pinmux_init is None:
            errors.append("generated SysConfig board source has no PinMux_init function")
        elif pinmux_init.group("body").strip():
            errors.append("generated SysConfig PinMux_init is not empty")

    for map_file in map_files:
        if not map_file.is_file():
            errors.append(f"missing target map: {map_file}")
            continue
        map_text = map_file.read_text(encoding="utf-8", errors="replace")
        for symbol in FORBIDDEN_LINKED_SYMBOLS:
            if symbol in map_text:
                errors.append(f"target map links forbidden output symbol {symbol}: {map_file}")

    return errors


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--syscfg-dir", required=True, type=Path)
    parser.add_argument("--map-file", required=True, action="append", type=Path)
    return parser.parse_args()


def main() -> int:
    arguments = parse_args()
    errors = verify(arguments.syscfg_dir, arguments.map_file)
    if errors:
        print("F28003x pre-silicon artifact verification failed:")
        for error in errors:
            print(f"- {error}")
        return 1

    print("F28003x pre-silicon artifact verification passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
