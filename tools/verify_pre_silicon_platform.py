from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[1]
SYSCFG = ROOT / "firmware/platforms/ti-c2000-f28003x/hmc_f28003x_minimal.syscfg"
TARGET_CMAKE = ROOT / "firmware/platforms/ti-c2000-f28003x/CMakeLists.txt"
PLATFORM_SOURCE = ROOT / "firmware/platforms/ti-c2000-f28003x/src/hmc_f28003x_platform.c"
SMOKE_SOURCE = ROOT / "firmware/apps/hmc48200t-pre-silicon-smoke/src/main.c"
APPLICATION_ROOT = ROOT / "firmware/apps"
BOARD_SOURCE = ROOT / "firmware/boards/hmc48200t-rev-a/src/hmc_hmc48200t_rev_a.c"
BOARD_HEADER = ROOT / "firmware/boards/hmc48200t-rev-a/include/hmc_board/hmc_hmc48200t_rev_a.h"
INTERFACE_CONTRACT = ROOT / "interfaces/hmc-if-hmc48200t-rev-a-pre-silicon-v2.yaml"
MODULE_METADATA = ROOT / "modules/integrated-drives/hmc-drive-hmc48200t-rev-a/module.yaml"
MODULE_ROOT = MODULE_METADATA.parent
MODULE_REGISTRY = ROOT / "ai_context/module-registry.md"
FIRST_BOARD_TEST_PLAN = ROOT / "verification/hmc48200t-rev-a-first-board-test-plan.md"
FIRST_BOARD_RECORD_TEMPLATE = (
    ROOT / "verification/hmc48200t-rev-a-first-board-test-record-template.md"
)
LOW_VOLTAGE_JTAG_PREFLIGHT = (
    ROOT / "verification/hmc48200t-rev-a-low-voltage-jtag-preflight-2026-08-01.md"
)
CODESTART_SOURCE = ROOT / "firmware/platforms/ti-c2000-f28003x/src/hmc_f28003x_codestart.asm"
ARTIFACT_VERIFIER = ROOT / "tools/verify_f28003x_pre_silicon_artifacts.py"
FIRMWARE_ROOT = ROOT / "firmware"
SOURCE_SUFFIXES = {".asm", ".c", ".cc", ".cpp", ".cxx", ".h", ".hpp"}
HMC48200T_REQUIRED_SIGNAL_NAMES = (
    "gdrv_fault",
    "gdrv_enable",
    "gdrv_spi_chip_select",
    "gdrv_spi_miso",
    "gdrv_spi_mosi",
    "gdrv_spi_clock",
    "phase_u_current",
    "phase_v_current",
    "phase_w_current",
    "bus_voltage",
    "dclink_voltage",
    "temperature_ntc0",
    "temperature_ntc1",
    "can_primary_tx",
    "can_primary_rx",
    "can_primary_standby",
    "can_fd_tx",
    "can_fd_rx",
    "can_fd_standby",
    "rs485_tx",
    "rs485_rx",
    "rs485_driver_enable",
    "scia_tx",
    "scia_rx",
    "jtag_tck",
    "jtag_tms",
    "jtag_tdi",
    "jtag_tdo",
    "eqep_hall_a",
    "eqep_hall_b",
    "eqep_strobe_hall_c",
    "eqep_index",
    "pwm1p",
    "pwm1n",
    "pwm2p",
    "pwm2n",
    "pwm3p",
    "pwm3n",
)
HMC48200T_INPUT_DIRECTIONS = (
    "driver_to_mcu",
    "analog_to_mcu",
    "transceiver_to_mcu",
    "connector_to_mcu",
)
HMC48200T_OUTPUT_DIRECTIONS = (
    "mcu_to_driver",
    "mcu_to_transceiver",
    "mcu_to_connector",
)
HMC48200T_CONNECTOR_SIGNAL_NAMES = (
    "can_primary_tx",
    "can_primary_rx",
    "can_primary_standby",
    "can_fd_tx",
    "can_fd_rx",
    "can_fd_standby",
    "rs485_tx",
    "rs485_rx",
    "rs485_driver_enable",
    "scia_tx",
    "scia_rx",
    "jtag_tck",
    "jtag_tms",
    "jtag_tdi",
    "jtag_tdo",
    "eqep_hall_a",
    "eqep_hall_b",
    "eqep_strobe_hall_c",
    "eqep_index",
)
HMC48200T_FIRST_BOARD_PLAN_STEP_LABELS = (
    "1. design and assembly review",
    "2. unpowered continuity",
    "3. limited bus and precharge",
    "4. low-voltage rails",
    "5. jtag, reset, and mcu clock",
    "6. output-disabled firmware",
    "7. driver fault and spi",
    "8. fault response and clear",
    "9. analog and feedback baseline",
)
HMC48200T_FIRST_BOARD_TEMPLATE_STEP_HEADINGS = (
    "### step 1: design and assembly review",
    "### step 2: unpowered continuity",
    "### step 3: limited bus and precharge",
    "### step 4: low-voltage rails",
    "### step 5: jtag, reset, and mcu clock",
    "### step 6: output-disabled ram firmware",
    "### step 7: driver fault and read-only spi",
    "### step 8: fault response and clear",
    "### step 9: analog and feedback baseline",
)
HMC48200T_FIRST_BOARD_TEMPLATE_STEP_FIELDS = (
    "| preconditions evidence |",
    "| measurement points",
    "| pass criterion",
    "| decision | `not started / pass / fail / stopped` |",
    "| stop / recovery |",
    "| raw evidence ids |",
)


def fail(errors: list[str], message: str) -> None:
    errors.append(message)


def require_file(errors: list[str], path: Path) -> str:
    if not path.is_file():
        fail(errors, f"missing required pre-silicon file: {path.relative_to(ROOT)}")
        return ""
    return path.read_text(encoding="utf-8")


def strip_comments(text: str) -> str:
    without_block_comments = re.sub(r"/\*.*?\*/", "", text, flags=re.DOTALL)
    return re.sub(r"//.*", "", without_block_comments)


def function_returns_only_false(text: str, name: str) -> bool:
    match = re.search(
        rf"bool\s+{re.escape(name)}\s*\([^)]*\)\s*\{{(?P<body>.*?)\}}",
        text,
        flags=re.DOTALL,
    )
    if match is None:
        return False

    body = match.group("body")
    return "return false;" in body and "return true;" not in body


def verify_hmc48200t_snapshot_configuration_guard(errors: list[str], board: str) -> None:
    snapshot_fault_signature = "hmc_fault_code_t hmc_hmc48200t_rev_a_snapshot_fault"
    snapshot_event_signature = "hmc_hmc48200t_rev_a_snapshot_event"
    start = board.find(snapshot_fault_signature)
    end = board.find(snapshot_event_signature, start)

    if (start < 0) or (end < 0):
        fail(errors, "HMC48200T board binding must expose a snapshot fault classifier")
        return

    snapshot_fault = board[start:end]
    if "if (!hmc_hmc48200t_rev_a_output_control_available())" not in snapshot_fault:
        fail(
            errors,
            "HMC48200T snapshot fault must reject unavailable output control",
        )


def verify_hmc48200t_first_board_test_package(
    errors: list[str],
    plan: str,
    record_template: str,
) -> None:
    for label in HMC48200T_FIRST_BOARD_PLAN_STEP_LABELS:
        if f"| {label} |" not in plan:
            fail(errors, f"first-board test plan is missing required step: {label}")

    for heading in HMC48200T_FIRST_BOARD_TEMPLATE_STEP_HEADINGS:
        start = record_template.find(heading)
        if start < 0:
            fail(errors, f"first-board record template is missing required step: {heading}")
            continue

        next_start = record_template.find("\n### step ", start + len(heading))
        section = record_template[start:] if next_start < 0 else record_template[start:next_start]
        for field in HMC48200T_FIRST_BOARD_TEMPLATE_STEP_FIELDS:
            if field not in section:
                fail(
                    errors,
                    f"first-board record template {heading} is missing required field: {field}",
                )


def yaml_scalar_values(text: str, indentation: str, field: str) -> list[str]:
    return [
        match.group("value").strip().strip('"')
        for match in re.finditer(
            rf"^{re.escape(indentation)}{re.escape(field)}:[ \t]*(?P<value>[^#\r\n]+?)[ \t]*$",
            text,
            flags=re.MULTILINE,
        )
    ]


def require_single_yaml_scalar(
    errors: list[str],
    text: str,
    description: str,
    indentation: str,
    field: str,
    expected: str,
) -> None:
    values = yaml_scalar_values(text, indentation, field)
    if (len(values) != 1) or (values[0].casefold() != expected.casefold()):
        fail(
            errors,
            f"{description} must contain exactly one {field}: {expected}",
        )


def verify_hmc48200t_contract_envelope(errors: list[str], contract: str) -> None:
    required_scalars = (
        ("HMC48200T contract root", "", "id", "hmc-if-hmc48200t-rev-a-pre-silicon-v2"),
        ("HMC48200T contract root", "", "version", "2"),
        ("HMC48200T contract root", "", "status", "draft_unverified"),
        ("HMC48200T contract scope", "  ", "canonical_source", "jlc-eda-main"),
        ("HMC48200T contract scope", "  ", "configuration_permission", "false"),
        ("HMC48200T contract scope", "  ", "output_control_available", "false"),
        ("HMC48200T contract configuration boundary", "  ", "current_state", "blocked"),
        ("HMC48200T contract connector", "  ", "physical_pinout_status", "blocked"),
    )
    for description, indentation, field, expected in required_scalars:
        require_single_yaml_scalar(
            errors,
            contract,
            description,
            indentation,
            field,
            expected,
        )


def verify_hmc48200t_module_metadata(errors: list[str], module_metadata: str) -> None:
    required_scalars = (
        ("HMC48200T module root", "", "id", "hmc-drive-hmc48200t-rev-a"),
        ("HMC48200T module root", "", "type", "integrated_drive"),
        ("HMC48200T module root", "", "hardware_rev", "A"),
        ("HMC48200T module root", "", "status", "concept"),
        ("HMC48200T module interfaces", "  ", "pre_silicon_io", "hmc-if-hmc48200t-rev-a-pre-silicon-v2"),
        ("HMC48200T module interfaces", "  ", "physical_connector_status", "blocked"),
        ("HMC48200T module interfaces", "  ", "external_connector_set", "blocked"),
        ("HMC48200T module firmware", "  ", "output_control_available", "false"),
        ("HMC48200T module firmware", "  ", "configuration_permission", "false"),
        ("HMC48200T module verification", "  ", "status", "unverified"),
    )
    for description, indentation, field, expected in required_scalars:
        require_single_yaml_scalar(
            errors,
            module_metadata,
            description,
            indentation,
            field,
            expected,
        )


def verify_hmc48200t_low_voltage_jtag_preflight(errors: list[str], record: str) -> None:
    normalized_record = re.sub(r"\s+", " ", record.casefold()).replace("`", "")
    required_tokens = (
        "status: observed, out-of-sequence, and non-gating",
        "not a pass of any step",
        "boot24=1",
        "boot32=1",
        "flash_boot",
        "not an output-disabled or no-run state",
        "does not authorize a reset, debug server attachment, ram-image load, flash operation, or output configuration",
        "dbgjtag.exe only",
        "does not use the ti debug server",
        "does not authorize dss attachment",
        "does not change the hmc48200t module from",
        "concept",
    )
    for token in required_tokens:
        if token not in normalized_record:
            fail(errors, f"low-voltage JTAG preflight must retain safety boundary: {token}")


def source_files() -> list[Path]:
    return sorted(
        path
        for path in FIRMWARE_ROOT.rglob("*")
        if path.is_file() and path.suffix.lower() in SOURCE_SUFFIXES
    )


def application_source_files() -> list[Path]:
    return sorted(
        path
        for path in APPLICATION_ROOT.rglob("*")
        if path.is_file() and path.suffix.lower() in SOURCE_SUFFIXES
    )


def reject_unsafe_application_state_requests(
    errors: list[str],
    application_sources: list[Path] | None = None,
) -> None:
    sources = (
        application_source_files()
        if application_sources is None
        else sorted(application_sources)
    )
    if not sources:
        fail(errors, "pre-silicon application source tree must not be empty")
        return

    forbidden_tokens = (
        "request_arm",
        "request_start",
        "hmc_drive_state_armed",
        "hmc_drive_state_running",
    )
    for path in sources:
        text = strip_comments(require_file(errors, path)).lower()
        for token in forbidden_tokens:
            if token in text:
                fail(
                    errors,
                    "pre-silicon application must not contain "
                    f"{token}: {path.relative_to(ROOT).as_posix()}",
                )


def reject_hardware_configuration_calls(errors: list[str]) -> None:
    forbidden_patterns = (
        r"\bBoard_init\s*\(",
        r"\bDevice_init\s*\(",
        r"\bPinMux_init\s*\(",
        r"\bGPIO_[A-Za-z0-9_]*\s*\(",
        r"\bEPWM_[A-Za-z0-9_]*\s*\(",
        r"\bADC_[A-Za-z0-9_]*\s*\(",
        r"\bSPI_[A-Za-z0-9_]*\s*\(",
        r"\bCAN_[A-Za-z0-9_]*\s*\(",
        r"\bMCAN_[A-Za-z0-9_]*\s*\(",
        r"\bSCI_[A-Za-z0-9_]*\s*\(",
        r"\bEQEP_[A-Za-z0-9_]*\s*\(",
        r"\bXBAR_[A-Za-z0-9_]*\s*\(",
        r"\bINPUTXBAR_[A-Za-z0-9_]*\s*\(",
        r"\bOUTPUTXBAR_[A-Za-z0-9_]*\s*\(",
        r"\bCMPSS_[A-Za-z0-9_]*\s*\(",
        r"\bSDFM_[A-Za-z0-9_]*\s*\(",
        r"\bDAC_[A-Za-z0-9_]*\s*\(",
        r"\bSysCtl_enablePeripheral\s*\(",
        r"\bSysCtl_setPeripheralAccessControl\s*\(",
        r"\bHWREG(?:H|BP)?\s*\(",
        r"\bGpio(?:Ctrl|Data)Regs\b",
        r"\b(?:EPwm|Adc|Spia|Spib|Scia|Scib|Cana|Eqep)[A-Za-z0-9_]*Regs\b",
        r"\bEALLOW\b",
        r"\bEDIS\b",
    )
    for path in source_files():
        text = strip_comments(path.read_text(encoding="utf-8")).lower()
        for pattern in forbidden_patterns:
            if re.search(pattern.lower(), text):
                fail(
                    errors,
                    "pre-silicon firmware must not configure hardware through "
                    f"{pattern}: {path.relative_to(ROOT).as_posix()}",
                )


def hmc48200t_contract_signal_records(contract: str) -> dict[str, str]:
    match = re.search(r"^signals:[ \t]*$\n(?P<body>.*)\Z", contract, flags=re.MULTILINE | re.DOTALL)
    if match is None:
        return {}

    return {
        record.group("name"): record.group("body")
        for record in re.finditer(
            r"^  - name: (?P<name>[a-z0-9_]+)\s*$\n(?P<body>.*?)(?=^  - name: |\Z)",
            match.group("body"),
            flags=re.MULTILINE | re.DOTALL,
        )
    }


def hmc48200t_contract_record_value(record: str, field: str) -> str | None:
    match = re.search(
        rf"^    {re.escape(field)}:[ \t]*(?P<value>.+?)[ \t]*$",
        record,
        flags=re.MULTILINE,
    )
    if match is None:
        return None

    return match.group("value").strip().strip('"')


def verify_hmc48200t_interface_contract(errors: list[str], contract: str) -> None:
    records = hmc48200t_contract_signal_records(contract)

    if set(records) != set(HMC48200T_REQUIRED_SIGNAL_NAMES):
        missing = sorted(set(HMC48200T_REQUIRED_SIGNAL_NAMES) - set(records))
        unexpected = sorted(set(records) - set(HMC48200T_REQUIRED_SIGNAL_NAMES))
        if missing:
            fail(errors, "HMC48200T interface contract is missing signals: " + ", ".join(missing))
        if unexpected:
            fail(errors, "HMC48200T interface contract has unexpected signals: " + ", ".join(unexpected))

    for name in HMC48200T_REQUIRED_SIGNAL_NAMES:
        record = records.get(name)
        if record is None:
            continue

        required_fields = (
            "net",
            "direction",
            "mcu_package_pad",
            "mcu_endpoint_status",
            "polarity",
            "power_on_default",
            "voltage_domain",
            "safe_failure_state",
            "configuration_status",
            "source_reference",
        )
        values = {
            field: hmc48200t_contract_record_value(record, field)
            for field in required_fields
        }

        for field, value in values.items():
            if value is None:
                fail(errors, f"HMC48200T interface signal {name} is missing {field}:")

        if any(value is None for value in values.values()):
            continue

        if not values["net"]:
            fail(errors, f"HMC48200T interface signal {name} must retain a net name")
        if not values["source_reference"]:
            fail(errors, f"HMC48200T interface signal {name} must retain source evidence")
        elif "main mcp audit" not in values["source_reference"].casefold():
            fail(
                errors,
                f"HMC48200T interface signal {name} must retain Main MCP audit evidence",
            )

        direction = values["direction"]
        if direction not in (HMC48200T_INPUT_DIRECTIONS + HMC48200T_OUTPUT_DIRECTIONS):
            fail(errors, f"HMC48200T interface signal {name} has unsupported direction: {direction}")

        endpoint_status = values["mcu_endpoint_status"]
        if endpoint_status not in ("design_derived_unverified", "blocked"):
            fail(
                errors,
                "HMC48200T interface signal "
                f"{name} must keep mcu_endpoint_status design_derived_unverified or blocked",
            )

        package_pad = values["mcu_package_pad"]
        if package_pad == "unresolved":
            if endpoint_status != "blocked":
                fail(
                    errors,
                    f"HMC48200T interface signal {name} has unresolved MCU pad without blocked endpoint status",
                )
        elif not package_pad.isdecimal() or not (1 <= int(package_pad) <= 100):
            fail(errors, f"HMC48200T interface signal {name} has invalid MCU package pad: {package_pad}")
        elif endpoint_status != "design_derived_unverified":
            fail(
                errors,
                f"HMC48200T interface signal {name} has a claimed MCU pad without design-derived status",
            )

        if values["polarity"] not in ("unconfirmed", "non_boolean"):
            fail(errors, f"HMC48200T interface signal {name} must keep polarity unconfirmed or non_boolean")
        if values["voltage_domain"] not in ("mcu_logic_unverified", "analog_unverified"):
            fail(errors, f"HMC48200T interface signal {name} has unsupported voltage domain")

        if direction in HMC48200T_OUTPUT_DIRECTIONS:
            if values["power_on_default"] != "unconfirmed":
                fail(
                    errors,
                    f"HMC48200T interface output {name} must keep power_on_default unconfirmed",
                )
        elif direction in HMC48200T_INPUT_DIRECTIONS:
            if values["power_on_default"] != "not_applicable":
                fail(
                    errors,
                    f"HMC48200T interface input {name} must keep power_on_default not_applicable",
                )

        if values["configuration_status"] != "blocked":
            fail(errors, f"HMC48200T interface signal {name} must remain blocked")
        if values["safe_failure_state"] != "no_configuration":
            fail(errors, f"HMC48200T interface signal {name} must fail as no_configuration")

        if name in HMC48200T_CONNECTOR_SIGNAL_NAMES:
            if hmc48200t_contract_record_value(record, "connector_semantics") != "unconfirmed":
                fail(
                    errors,
                    "HMC48200T interface connector signal "
                    f"{name} must keep connector_semantics unconfirmed",
                )

    if "configuration_status: available" in contract:
        fail(errors, "HMC48200T interface contract must not expose configuration availability")


def main() -> int:
    errors: list[str] = []
    syscfg = strip_comments(require_file(errors, SYSCFG)).lower()
    target_cmake = require_file(errors, TARGET_CMAKE)
    platform = strip_comments(require_file(errors, PLATFORM_SOURCE)).lower()
    require_file(errors, SMOKE_SOURCE)
    board = require_file(errors, BOARD_SOURCE).lower()
    board_header = require_file(errors, BOARD_HEADER)
    interface_contract = require_file(errors, INTERFACE_CONTRACT).lower()
    module_metadata = require_file(errors, MODULE_METADATA).lower()
    module_registry = require_file(errors, MODULE_REGISTRY).lower()
    first_board_test_plan = require_file(errors, FIRST_BOARD_TEST_PLAN).lower()
    first_board_record_template = require_file(errors, FIRST_BOARD_RECORD_TEMPLATE).lower()
    low_voltage_jtag_preflight = require_file(errors, LOW_VOLTAGE_JTAG_PREFLIGHT).lower()
    codestart = strip_comments(require_file(errors, CODESTART_SOURCE)).lower()

    require_file(errors, ARTIFACT_VERIFIER)
    for relative_path in (
        "README.md",
        "CHANGELOG.md",
        "hardware/README.md",
        "firmware/README.md",
        "verification/README.md",
        "manufacturing/README.md",
    ):
        require_file(errors, MODULE_ROOT / relative_path)

    for token in ("epwm", "adc", "gpio", "pwm"):
        if token in syscfg:
            fail(errors, f"minimal SysConfig must not configure {token}")

    if syscfg.count("scripting.addmodule(") != 1:
        fail(errors, "minimal SysConfig must declare only one module")
    if 'scripting.addmodule("/driverlib/device_support.js")' not in syscfg:
        fail(errors, "minimal SysConfig must contain only device support")

    for token in (
        'set(hmc_f28003x_target_device "tms320f280039c")',
        "hmc_f28003x_target_config",
    ):
        if token not in target_cmake.lower():
            fail(errors, f"F280039C target evidence missing from platform CMake: {token}")

    reject_unsafe_application_state_requests(errors)

    for token in ("epwm", "adc", "gpio_set", "gpio_write"):
        if token in platform:
            fail(errors, f"platform source must not configure {token}")

    if "sysctl_disablewatchdog" in platform or "wd_disable" in codestart:
        fail(errors, "pre-silicon startup must not disable the watchdog")
    for token in (
        "sysctl_setwatchdogmode",
        "sysctl_setwatchdogpredivider",
        "sysctl_setwatchdogprescaler",
        "sysctl_enablewatchdog",
        "sysctl_servicewatchdog",
    ):
        if token not in platform:
            fail(errors, f"pre-silicon platform watchdog configuration missing: {token}")
    if "src/hmc_f28003x_codestart.asm" not in target_cmake:
        fail(errors, "F28003x target must use the project-owned watchdog-preserving codestart")
    if "f28003x_codestartbranch.asm" in target_cmake.lower():
        fail(errors, "F28003x target must not use the vendor watchdog-disabling codestart")
    for token in (
        "verify_f28003x_pre_silicon_artifacts.py",
        "post_build",
        "--syscfg-dir",
        "--map-file",
        "--gen_func_subsections=on",
        "--unused_section_elimination=on",
    ):
        if token not in target_cmake.lower():
            fail(errors, f"F28003x target artifact verification missing: {token}")

    reject_hardware_configuration_calls(errors)

    for name in (
        "hmc_hmc48200t_rev_a_signal_configuration_available",
        "hmc_hmc48200t_rev_a_output_control_available",
    ):
        if not function_returns_only_false(board, name):
            fail(errors, f"board binding must keep {name} unavailable")
    verify_hmc48200t_snapshot_configuration_guard(errors, board)
    for token in (
        "hmc_board_evidence_design_derived_unverified",
        "hmc_board_configuration_blocked",
        "hmc_board_safe_level_unconfirmed",
    ):
        if token not in board:
            fail(errors, f"board binding must retain strict evidence boundary: {token}")
    if "hmc_hmc48200t_rev_a_peripheral_diagnostics" not in board:
        fail(errors, "board binding must expose mockable peripheral diagnostics")
    for token in ("jtag_tck", "jtag_tms", "jtag_tdi", "jtag_tdo"):
        if token not in board:
            fail(errors, f"board binding must retain blocked JTAG evidence: {token}")

    for token in (
        "HMC_HMC48200T_REV_A_INTERFACE_ID",
        "HMC_BOARD_VOLTAGE_DOMAIN_UNCONFIRMED",
        "HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION",
        "HMC_BOARD_EVIDENCE_DESIGN_DERIVED_UNVERIFIED",
        "HMC_BOARD_CONFIGURATION_BLOCKED",
        "HMC_BOARD_SAFE_LEVEL_UNCONFIRMED",
    ):
        if token not in board_header:
            fail(errors, f"board contract metadata missing from header: {token}")

    for token in (
        "id: hmc-if-hmc48200t-rev-a-pre-silicon-v2",
        "version: 2",
        "supersedes: hmc-if-hmc48200t-rev-a-pre-silicon-v1",
        "module_id: hmc-drive-hmc48200t-rev-a",
        "status: draft_unverified",
        "configuration_permission: false",
        "output_control_available: false",
        "current_state: blocked",
        "physical_pinout_status: blocked",
        "id: jtag_p301",
        "- name: jtag_tck",
        "connector_semantics: unconfirmed",
    ):
        if token not in interface_contract:
            fail(errors, f"pre-silicon interface contract missing: {token}")
    verify_hmc48200t_interface_contract(errors, interface_contract)
    verify_hmc48200t_contract_envelope(errors, interface_contract)

    for token in (
        "id: hmc-drive-hmc48200t-rev-a",
        "type: integrated_drive",
        "hardware_rev: a",
        "status: concept",
        "pre_silicon_io: hmc-if-hmc48200t-rev-a-pre-silicon-v2",
        "output_control_available: false",
        "configuration_permission: false",
        "status: unverified",
    ):
        if token not in module_metadata:
            fail(errors, f"HMC48200T concept module metadata missing: {token}")
    verify_hmc48200t_module_metadata(errors, module_metadata)

    if "| hmc-drive-hmc48200t-rev-a | integrated_drive | a | concept |" not in module_registry:
        fail(errors, "module registry must retain the HMC48200T concept module")

    for token in (
        "current-limited",
        "jtag",
        "p301",
        "gdrv_en",
        "spi",
        "adc",
        "fault response and clear",
        "50 a / 200 a",
    ):
        if token not in first_board_test_plan:
            fail(errors, f"first-board test plan missing: {token}")

    for token in (
        "blank template, not executed",
        "output-disabled",
        "raw evidence",
        "stop / recovery",
        "50 a / 200 a",
    ):
        if token not in first_board_record_template:
            fail(errors, f"first-board record template missing: {token}")
    verify_hmc48200t_first_board_test_package(
        errors,
        first_board_test_plan,
        first_board_record_template,
    )
    verify_hmc48200t_low_voltage_jtag_preflight(errors, low_voltage_jtag_preflight)

    if errors:
        print("Pre-silicon platform verification failed:")
        for error in errors:
            print(f"- {error}")
        return 1

    print("Pre-silicon platform verification passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
