import importlib.util
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest


VERIFIER_PATH = Path(__file__).resolve().parents[1] / "verify_pre_silicon_platform.py"


def load_verifier():
    spec = importlib.util.spec_from_file_location("pre_silicon_verifier", VERIFIER_PATH)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


class PreSiliconApplicationGuardTests(unittest.TestCase):
    def test_accepts_safe_application_sources(self):
        verifier = load_verifier()

        with TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            source = root / "firmware" / "apps" / "safe" / "src" / "main.c"
            source.parent.mkdir(parents=True)
            source.write_text(
                "void safe_startup(void) { /* HMC_DRIVE_STATE_RUNNING */ }\n",
                encoding="utf-8",
            )
            verifier.ROOT = root
            verifier.APPLICATION_ROOT = root / "firmware" / "apps"

            errors = []
            verifier.reject_unsafe_application_state_requests(errors)

        self.assertEqual(errors, [])

    def test_rejects_unsafe_state_request_in_any_application_source(self):
        verifier = load_verifier()

        with TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            source = root / "firmware" / "apps" / "future-profile" / "src" / "main.c"
            source.parent.mkdir(parents=True)
            source.write_text(
                "void unsafe_startup(void)\n"
                "{\n"
                "    hmc_state_machine_request_arm();\n"
                "    state = HMC_DRIVE_STATE_RUNNING;\n"
                "}\n",
                encoding="utf-8",
            )
            verifier.ROOT = root
            verifier.APPLICATION_ROOT = root / "firmware" / "apps"

            errors = []
            verifier.reject_unsafe_application_state_requests(errors)

        self.assertEqual(
            errors,
            [
                "pre-silicon application must not contain request_arm: "
                "firmware/apps/future-profile/src/main.c",
                "pre-silicon application must not contain hmc_drive_state_running: "
                "firmware/apps/future-profile/src/main.c",
            ],
        )


class PreSiliconHardwareGuardTests(unittest.TestCase):
    def test_rejects_hardware_configuration_in_cpp_source(self):
        verifier = load_verifier()

        with TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            source = root / "firmware" / "apps" / "future-profile" / "src" / "output.cpp"
            source.parent.mkdir(parents=True)
            source.write_text(
                "void unsafe_output(void) { GPIO_setPinConfig(1U); }\n",
                encoding="utf-8",
            )
            verifier.ROOT = root
            verifier.FIRMWARE_ROOT = root / "firmware"

            errors = []
            verifier.reject_hardware_configuration_calls(errors)

        self.assertEqual(len(errors), 1)
        self.assertIn("GPIO_", errors[0])
        self.assertIn("firmware/apps/future-profile/src/output.cpp", errors[0])

    def test_rejects_protection_configuration_in_cpp_source(self):
        verifier = load_verifier()

        with TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            source = root / "firmware" / "apps" / "future-profile" / "src" / "trip.cpp"
            source.parent.mkdir(parents=True)
            source.write_text(
                "void unsafe_trip(void) { CMPSS_configHighComparator(0U, 0U); }\n",
                encoding="utf-8",
            )
            verifier.ROOT = root
            verifier.FIRMWARE_ROOT = root / "firmware"

            errors = []
            verifier.reject_hardware_configuration_calls(errors)

        self.assertEqual(len(errors), 1)
        self.assertIn("CMPSS_", errors[0])
        self.assertIn("firmware/apps/future-profile/src/trip.cpp", errors[0])

    def test_rejects_mcan_configuration_in_cpp_source(self):
        verifier = load_verifier()

        with TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            source = root / "firmware" / "apps" / "future-profile" / "src" / "mcan.cpp"
            source.parent.mkdir(parents=True)
            source.write_text(
                "void unsafe_mcan(void) { MCAN_init(0U); }\n",
                encoding="utf-8",
            )
            verifier.ROOT = root
            verifier.FIRMWARE_ROOT = root / "firmware"

            errors = []
            verifier.reject_hardware_configuration_calls(errors)

        self.assertEqual(len(errors), 1)
        self.assertIn("MCAN_", errors[0])
        self.assertIn("firmware/apps/future-profile/src/mcan.cpp", errors[0])


class PreSiliconBoardSafetyGuardTests(unittest.TestCase):
    def test_requires_snapshot_configuration_guard(self):
        verifier = load_verifier()
        board = verifier.BOARD_SOURCE.read_text(encoding="utf-8").lower()
        errors = []

        verifier.verify_hmc48200t_snapshot_configuration_guard(errors, board)

        self.assertEqual(errors, [])

        invalid_board = board.replace(
            "if (!hmc_hmc48200t_rev_a_output_control_available())",
            "if (true)",
            1,
        )
        errors = []

        verifier.verify_hmc48200t_snapshot_configuration_guard(errors, invalid_board)

        self.assertEqual(
            errors,
            ["HMC48200T snapshot fault must reject unavailable output control"],
        )


class PreSiliconFirstBoardTestPackageGuardTests(unittest.TestCase):
    def test_accepts_current_first_board_test_package(self):
        verifier = load_verifier()
        plan = verifier.FIRST_BOARD_TEST_PLAN.read_text(encoding="utf-8").lower()
        record_template = verifier.FIRST_BOARD_RECORD_TEMPLATE.read_text(encoding="utf-8").lower()
        errors = []

        verifier.verify_hmc48200t_first_board_test_package(
            errors,
            plan,
            record_template,
        )

        self.assertEqual(errors, [])

    def test_rejects_missing_controlled_plan_step(self):
        verifier = load_verifier()
        plan = verifier.FIRST_BOARD_TEST_PLAN.read_text(encoding="utf-8").lower()
        record_template = verifier.FIRST_BOARD_RECORD_TEMPLATE.read_text(encoding="utf-8").lower()
        invalid_plan = plan.replace(
            "| 7. driver fault and spi |",
            "| 7. removed |",
            1,
        )
        errors = []

        verifier.verify_hmc48200t_first_board_test_package(
            errors,
            invalid_plan,
            record_template,
        )

        self.assertEqual(
            errors,
            ["first-board test plan is missing required step: 7. driver fault and spi"],
        )

    def test_rejects_missing_per_step_measurement_field(self):
        verifier = load_verifier()
        plan = verifier.FIRST_BOARD_TEST_PLAN.read_text(encoding="utf-8").lower()
        record_template = verifier.FIRST_BOARD_RECORD_TEMPLATE.read_text(encoding="utf-8").lower()
        invalid_record_template = record_template.replace(
            "| measurement points / inspection scope |",
            "| inspection scope |",
            1,
        )
        errors = []

        verifier.verify_hmc48200t_first_board_test_package(
            errors,
            plan,
            invalid_record_template,
        )

        self.assertEqual(
            errors,
            [
                "first-board record template ### step 1: design and assembly review "
                "is missing required field: | measurement points"
            ],
        )


class PreSiliconInterfaceContractTests(unittest.TestCase):
    def test_accepts_current_hmc48200t_v2_contract(self):
        verifier = load_verifier()
        errors = []

        verifier.verify_hmc48200t_interface_contract(
            errors,
            verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8"),
        )

        self.assertEqual(errors, [])

    def test_rejects_signal_configuration_availability(self):
        verifier = load_verifier()
        errors = []
        contract = verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8")
        invalid_contract = contract.replace(
            "    configuration_status: blocked",
            "    configuration_status: available",
            1,
        )

        verifier.verify_hmc48200t_interface_contract(errors, invalid_contract)

        self.assertIn("HMC48200T interface signal gdrv_fault must remain blocked", errors)
        self.assertIn(
            "HMC48200T interface contract must not expose configuration availability",
            errors,
        )

    def test_rejects_signal_without_power_on_default_status(self):
        verifier = load_verifier()
        errors = []
        contract = verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8")
        invalid_contract = contract.replace(
            "    power_on_default: not_applicable\n",
            "",
            1,
        )

        verifier.verify_hmc48200t_interface_contract(errors, invalid_contract)

        self.assertIn(
            "HMC48200T interface signal gdrv_fault is missing power_on_default:",
            errors,
        )

    def test_rejects_claimed_output_power_on_default(self):
        verifier = load_verifier()
        errors = []
        contract = verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8")
        invalid_contract = contract.replace(
            "    power_on_default: unconfirmed\n",
            "    power_on_default: low\n",
            1,
        )

        verifier.verify_hmc48200t_interface_contract(errors, invalid_contract)

        self.assertIn(
            "HMC48200T interface output gdrv_enable must keep power_on_default unconfirmed",
            errors,
        )

    def test_rejects_claimed_input_power_on_default(self):
        verifier = load_verifier()
        errors = []
        contract = verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8")
        invalid_contract = contract.replace(
            "    power_on_default: not_applicable\n",
            "    power_on_default: low\n",
            1,
        )

        verifier.verify_hmc48200t_interface_contract(errors, invalid_contract)

        self.assertIn(
            "HMC48200T interface input gdrv_fault must keep power_on_default not_applicable",
            errors,
        )

    def test_rejects_claimed_mcu_endpoint_status(self):
        verifier = load_verifier()
        errors = []
        contract = verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8")
        invalid_contract = contract.replace(
            "    mcu_endpoint_status: design_derived_unverified\n",
            "    mcu_endpoint_status: verified\n",
            1,
        )

        verifier.verify_hmc48200t_interface_contract(errors, invalid_contract)

        self.assertIn(
            "HMC48200T interface signal gdrv_fault must keep "
            "mcu_endpoint_status design_derived_unverified or blocked",
            errors,
        )

    def test_rejects_confirmed_connector_semantics(self):
        verifier = load_verifier()
        errors = []
        contract = verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8")
        invalid_contract = contract.replace(
            "    connector_semantics: unconfirmed\n",
            "    connector_semantics: confirmed\n",
            1,
        )

        verifier.verify_hmc48200t_interface_contract(errors, invalid_contract)

        self.assertIn(
            "HMC48200T interface connector signal can_primary_tx must keep "
            "connector_semantics unconfirmed",
            errors,
        )

    def test_accepts_current_contract_envelope(self):
        verifier = load_verifier()
        errors = []

        verifier.verify_hmc48200t_contract_envelope(
            errors,
            verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8"),
        )

        self.assertEqual(errors, [])

    def test_rejects_contract_configuration_permission(self):
        verifier = load_verifier()
        errors = []
        invalid_contract = verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8").replace(
            "  configuration_permission: false",
            "  configuration_permission: true",
            1,
        )

        verifier.verify_hmc48200t_contract_envelope(errors, invalid_contract)

        self.assertEqual(
            errors,
            [
                "HMC48200T contract scope must contain exactly one "
                "configuration_permission: false"
            ],
        )

    def test_rejects_missing_canonical_main_source_reference(self):
        verifier = load_verifier()
        errors = []
        invalid_contract = verifier.INTERFACE_CONTRACT.read_text(encoding="utf-8").replace(
            'source_reference: "Main MCP audit 2026-07-16; ODB++ U301 pad 80 and U401 pad 26"',
            'source_reference: "ODB++ U301 pad 80 and U401 pad 26"',
            1,
        )

        verifier.verify_hmc48200t_interface_contract(errors, invalid_contract)

        self.assertIn(
            "HMC48200T interface signal gdrv_fault must retain Main MCP audit evidence",
            errors,
        )


class PreSiliconModuleMetadataGuardTests(unittest.TestCase):
    def test_accepts_current_module_metadata(self):
        verifier = load_verifier()
        errors = []

        verifier.verify_hmc48200t_module_metadata(
            errors,
            verifier.MODULE_METADATA.read_text(encoding="utf-8"),
        )

        self.assertEqual(errors, [])

    def test_rejects_module_output_control_availability(self):
        verifier = load_verifier()
        errors = []
        invalid_module = verifier.MODULE_METADATA.read_text(encoding="utf-8").replace(
            "  output_control_available: false",
            "  output_control_available: true",
            1,
        )

        verifier.verify_hmc48200t_module_metadata(errors, invalid_module)

        self.assertEqual(
            errors,
            [
                "HMC48200T module firmware must contain exactly one "
                "output_control_available: false"
            ],
        )


class PreSiliconJtagPreflightGuardTests(unittest.TestCase):
    def test_accepts_current_low_voltage_jtag_preflight(self):
        verifier = load_verifier()
        errors = []

        verifier.verify_hmc48200t_low_voltage_jtag_preflight(
            errors,
            verifier.LOW_VOLTAGE_JTAG_PREFLIGHT.read_text(encoding="utf-8").lower(),
        )

        self.assertEqual(errors, [])

    def test_rejects_jtag_preflight_that_loses_boot_safety_limit(self):
        verifier = load_verifier()
        errors = []
        invalid_record = verifier.LOW_VOLTAGE_JTAG_PREFLIGHT.read_text(
            encoding="utf-8"
        ).lower().replace(
            "not an output-disabled or no-run state",
            "a verified output-disabled state",
            1,
        )

        verifier.verify_hmc48200t_low_voltage_jtag_preflight(errors, invalid_record)

        self.assertEqual(
            errors,
            [
                "low-voltage JTAG preflight must retain safety boundary: "
                "not an output-disabled or no-run state"
            ],
        )


if __name__ == "__main__":
    unittest.main()
