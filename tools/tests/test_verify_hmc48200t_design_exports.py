import importlib.util
from io import BytesIO
from pathlib import Path
import tarfile
from tempfile import TemporaryDirectory
import unittest
import zipfile


VERIFIER_PATH = Path(__file__).resolve().parents[1] / "verify_hmc48200t_design_exports.py"


def load_verifier():
    spec = importlib.util.spec_from_file_location("design_export_verifier", VERIFIER_PATH)
    module = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(module)
    return module


def write_minimal_xlsx(path: Path) -> None:
    workbook = """<?xml version=\"1.0\" encoding=\"UTF-8\"?>
<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">
  <sheetData>
    <row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Designator</t></is></c><c r=\"B1\" t=\"s\"><v>0</v></c></row>
    <row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>U301,U302</t></is></c><c r=\"B2\" t=\"s\"><v>1</v></c></row>
  </sheetData>
</worksheet>"""
    shared_strings = """<?xml version=\"1.0\" encoding=\"UTF-8\"?>
<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><si><t>Comment</t></si><si><t>F280039CSPZ</t></si></sst>"""
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("xl/sharedStrings.xml", shared_strings)
        archive.writestr("xl/worksheets/sheet1.xml", workbook)


def write_minimal_odb(path: Path) -> None:
    components = "\n".join(
        [
            "CMP 35 3.535 4.435 0.0 N U301 F280039CSPZ",
            "PRP Footprint 'LQFP-100_L14.0-W14.0-P0.50-LS16.0-BL'",
            "PRP Device 'F280039CSPZ'",
            "TOP 0 3.0 4.0 0.0 N 0 36 80",
        ]
    )
    netlist = "$0 GDRV_EN\n$1 PWM1P\n\n0 0.0 0.0 0.0\n"
    with tarfile.open(path, "w:gz") as archive:
        for name, content in (
            ("job/steps/pcb/layers/comp_+_top/components", components),
            ("job/steps/pcb/netlists/cadnet/netlist", netlist),
        ):
            data = content.encode("utf-8")
            info = tarfile.TarInfo(name)
            info.size = len(data)
            archive.addfile(info, BytesIO(data))


class DesignExportParserTests(unittest.TestCase):
    def test_reads_inline_and_shared_xlsx_strings(self):
        verifier = load_verifier()
        with TemporaryDirectory() as temporary_directory:
            path = Path(temporary_directory) / "sample.xlsx"
            write_minimal_xlsx(path)
            rows = verifier.read_xlsx_rows(path)

        self.assertEqual(rows, [{"Designator": "U301,U302", "Comment": "F280039CSPZ"}])
        self.assertEqual(verifier.find_bom_row(rows, "U302"), rows[0])

    def test_reads_odb_components_and_named_nets(self):
        verifier = load_verifier()
        with TemporaryDirectory() as temporary_directory:
            path = Path(temporary_directory) / "sample.tgz"
            write_minimal_odb(path)
            components, nets, pad_nets = verifier.read_odb_components_and_nets(path)

        self.assertEqual(components["U301"]["device"], "F280039CSPZ")
        self.assertEqual(
            components["U301"]["footprint"],
            "LQFP-100_L14.0-W14.0-P0.50-LS16.0-BL",
        )
        self.assertEqual(nets, {"GDRV_EN", "PWM1P"})
        self.assertEqual(pad_nets["U301"], {80: "GDRV_EN"})
