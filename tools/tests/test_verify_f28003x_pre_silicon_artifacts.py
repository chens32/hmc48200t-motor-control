import importlib.util
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest


VERIFIER_PATH = (
    Path(__file__).resolve().parents[1] / "verify_f28003x_pre_silicon_artifacts.py"
)


def load_verifier():
    spec = importlib.util.spec_from_file_location("artifact_verifier", VERIFIER_PATH)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


def write_generated_syscfg(directory: Path, selected_mode: str = "", pinmux_body: str = "") -> None:
    directory.mkdir()
    (directory / "pinmux.csv").write_text(
        "Pin,Name, Selected Mode, Used By,0\n"
        f"1,GPIO0,{selected_mode},,,GPIO0\n"
        "2,XRSn,XRSn,XRSn\n",
        encoding="utf-8",
    )
    (directory / "board.c").write_text(
        "void PinMux_init()\n{\n" + pinmux_body + "\n}\n",
        encoding="utf-8",
    )


class ArtifactVerifierTests(unittest.TestCase):
    def test_accepts_empty_gpio_pinmux_and_clean_map(self):
        verifier = load_verifier()
        with TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            syscfg_dir = root / "syscfg"
            map_file = root / "smoke.map"
            write_generated_syscfg(syscfg_dir)
            map_file.write_text("linked symbols\n", encoding="utf-8")

            errors = verifier.verify(syscfg_dir, [map_file])

        self.assertEqual(errors, [])

    def test_rejects_selected_gpio_mode(self):
        verifier = load_verifier()
        with TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            syscfg_dir = root / "syscfg"
            map_file = root / "smoke.map"
            write_generated_syscfg(syscfg_dir, selected_mode="EPWM1_A")
            map_file.write_text("linked symbols\n", encoding="utf-8")

            errors = verifier.verify(syscfg_dir, [map_file])

        self.assertTrue(any("GPIO0 -> EPWM1_A" in error for error in errors))

    def test_rejects_generated_pinmux_or_linked_output_symbol(self):
        verifier = load_verifier()
        with TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            syscfg_dir = root / "syscfg"
            map_file = root / "smoke.map"
            write_generated_syscfg(syscfg_dir, pinmux_body="GPIO_setPinConfig(1U);")
            map_file.write_text(
                "0000 Board_init\n"
                "0001 SYSCTL_init\n"
                "0002 hmc_state_machine_request_arm\n"
                "0003 CMPSS_configHighComparator\n",
                encoding="utf-8",
            )

            errors = verifier.verify(syscfg_dir, [map_file])

        self.assertTrue(any("PinMux_init is not empty" in error for error in errors))
        self.assertTrue(any("forbidden output symbol Board_init" in error for error in errors))
        self.assertTrue(any("forbidden output symbol SYSCTL_init" in error for error in errors))
        self.assertTrue(
            any("forbidden output symbol hmc_state_machine_request_arm" in error for error in errors)
        )
        self.assertTrue(
            any("forbidden output symbol CMPSS_" in error for error in errors)
        )
