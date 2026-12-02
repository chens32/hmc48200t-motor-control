import importlib.util
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest


VALIDATOR_PATH = Path(__file__).resolve().parents[1] / "validate_repo.py"


def load_validator():
    spec = importlib.util.spec_from_file_location("repo_validator", VALIDATOR_PATH)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


class VendorReferenceImportGuardTests(unittest.TestCase):
    def test_rejects_known_umcl_directory(self):
        validator = load_validator()

        with TemporaryDirectory() as temporary_directory:
            validator.ROOT = Path(temporary_directory)
            (validator.ROOT / "vendor" / "universal_motorcontrol_lab").mkdir(
                parents=True
            )
            errors = []
            validator.check_forbidden_vendor_reference_imports(errors)

        self.assertEqual(
            errors,
            [
                "vendor reference SDK or lab import is prohibited: "
                "vendor/universal_motorcontrol_lab"
            ],
        )

    def test_allows_project_owned_directory(self):
        validator = load_validator()

        with TemporaryDirectory() as temporary_directory:
            validator.ROOT = Path(temporary_directory)
            (validator.ROOT / "firmware" / "platforms" / "ti-c2000").mkdir(
                parents=True
            )
            errors = []
            validator.check_forbidden_vendor_reference_imports(errors)

        self.assertEqual(errors, [])


if __name__ == "__main__":
    unittest.main()
