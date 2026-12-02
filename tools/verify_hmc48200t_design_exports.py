"""Read-only cross-check for the dated HMC48200T Rev A design exports.

The source artifacts intentionally remain outside this repository. Supply the
directory containing the three dated files to re-run the audit without copying
manufacturing data or workstation paths into version control.
"""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import re
import sys
import tarfile
import xml.etree.ElementTree as etree
import zipfile


EXPECTED_HASHES = {
    "odb++_pcb_2026-07-15.tgz": "FB280EB3E7B68133E3E2A035300CF874260BC3C1CA0D5896A63CAF585A2CF7DE",
    "BOM_Board1_main_2026-07-15.xlsx": "2A4B88F423D77F13CE97A54524E9AF594F52DD70E6D296965CB736F26F4DFE43",
    "PickAndPlace_main_2026_07_15.xlsx": "698174390418947722D446DB004D26B0D363A25D003B8A2C81E4DC04879846CA",
}

EXPECTED_COMPONENTS = {
    "U301": {
        "device": "F280039CSPZ",
        "footprint": "LQFP-100_L14.0-W14.0-P0.50-LS16.0-BL",
        "pins": "100",
        "supplier_part": "C5218667",
    },
    "U401": {
        "device": "DRV8353SRTAT",
        "footprint": "WQFN-40_L6.0-W6.0-P0.50-TL-EP4.2",
        "pins": "41",
        "supplier_part": "C2150480",
    },
    "U302": {
        "device": "SIT1042AQT/3",
        "footprint": "SOIC-8_L4.9-W3.9-P1.27-LS6.0-BL",
        "pins": "8",
        "supplier_part": "C5382542",
    },
    "U303": {
        "device": "SIT1042AQT/3",
        "footprint": "SOIC-8_L4.9-W3.9-P1.27-LS6.0-BL",
        "pins": "8",
        "supplier_part": "C5382542",
    },
    "U304": {
        "device": "SP3485EEN(UMW)",
        "footprint": "SOP-8_L5.0-W4.0-P1.27-LS6.0-BL",
        "pins": "8",
        "supplier_part": "C668205",
    },
    "P301": {
        "footprint": "IDC-TH_14P-P2.54-V-R2-C7-S2.54",
        "pins": "14",
        "supplier_part": "C11215",
    },
}

EXPECTED_ODB_NETS = {
    "GDRV_FAULT",
    "GDRV_EN",
    "GDRV_SPI_CS",
    "GDRV_SPI_CLK",
    "GDRV_SPI_MOSI",
    "GDRV_SPI_MISO",
    "PWM1P",
    "PWM1N",
    "PWM2P",
    "PWM2N",
    "PWM3P",
    "PWM3N",
    "ISNS_U_OUT",
    "ISNS_V_OUT",
    "ISNS_W_OUT",
    "VBUS_SNS_OUT",
    "VSNS_DCLINK",
    "TEMP_NTC0",
    "TEMP_NTC1",
    "CAN_TX",
    "CAN_RX",
    "CAN_STB",
    "FDCAN_TX",
    "FDCAN_RX",
    "FDCAN_STB",
    "SCIB_TX_RS485",
    "SCIB_RX_RS485",
    "RS485_DE",
    "SCIA_TX",
    "SCIA_RX",
    "EQEP1_A/HALL_A",
    "EQEP1_B/HALL_B",
    "EQEP1_STROBE/HALL_C",
    "EQEP1_INDEX",
    "JTAG_TCK",
    "JTAG_TMS",
    "JTAG_TDI",
    "JTAG_TDO",
}

EXPECTED_ODB_PAD_NETS = {
    "U301": {
        1: "SCIA_RX",
        6: "MCU_GPIO47",
        7: "MCU_GPIO48",
        9: "EQEP1_A/HALL_A",
        10: "EQEP1_B/HALL_B",
        11: "EQEP1_STROBE/HALL_C",
        12: "EQEP1_INDEX",
        14: "TEMP_NTC0",
        15: "TEMP_NTC1",
        17: "VBUS_SNS_OUT",
        18: "VSNS_DCLINK",
        19: "ISNS_U_OUT",
        20: "ISNS_V_OUT",
        21: "ISNS_W_OUT",
        48: "FDCAN_TX",
        49: "FDCAN_RX",
        50: "CAN_TX",
        51: "CAN_RX",
        52: "CAN_STB",
        53: "FDCAN_STB",
        65: "SCIB_TX_RS485",
        66: "SCIB_RX_RS485",
        67: "RS485_DE",
        80: "GDRV_FAULT",
        82: "GDRV_EN",
        95: "GDRV_SPI_CS",
        97: "GDRV_SPI_MISO",
        98: "GDRV_SPI_MOSI",
        100: "SCIA_TX",
        60: "JTAG_TCK",
        61: "JTAG_TDO",
        62: "JTAG_TMS",
        63: "JTAG_TDI",
    },
    "U302": {1: "CAN_TX", 4: "CAN_RX", 8: "CAN_STB"},
    "U303": {1: "FDCAN_TX", 4: "FDCAN_RX", 8: "FDCAN_STB"},
    "U304": {1: "SCIB_RX_RS485", 2: "RS485_DE", 3: "RS485_DE", 4: "SCIB_TX_RS485"},
    "U401": {
        21: "ISNS_W_OUT",
        22: "ISNS_V_OUT",
        23: "ISNS_U_OUT",
        26: "GDRV_FAULT",
        27: "GDRV_SPI_MISO",
        28: "GDRV_SPI_MOSI",
        29: "GDRV_SPI_CLK",
        30: "GDRV_SPI_CS",
        31: "GDRV_EN",
        32: "PWM1P",
        33: "PWM1N",
        34: "PWM2P",
        35: "PWM2N",
        36: "PWM3P",
        37: "PWM3N",
    },
    "P301": {
        1: "JTAG_TMS",
        3: "JTAG_TDI",
        7: "JTAG_TDO",
        11: "JTAG_TCK",
    },
}

SHEET_NAMESPACE = "{http://schemas.openxmlformats.org/spreadsheetml/2006/main}"
CELL_REFERENCE = re.compile(r"([A-Z]+)")
ODB_FOOTPRINT = re.compile(r"^PRP Footprint '(?P<value>.*)'$")
ODB_DEVICE = re.compile(r"^PRP Device '(?P<value>.*)'$")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest().upper()


def column_index(reference: str) -> int:
    match = CELL_REFERENCE.match(reference)
    if match is None:
        raise ValueError(f"invalid XLSX cell reference: {reference}")

    value = 0
    for character in match.group(1):
        value = value * 26 + ord(character) - ord("A") + 1
    return value - 1


def text_content(element: etree.Element) -> str:
    return "".join(node.text or "" for node in element.iter(f"{SHEET_NAMESPACE}t"))


def xlsx_cell_value(cell: etree.Element, shared_strings: list[str]) -> str:
    cell_type = cell.attrib.get("t")
    if cell_type == "inlineStr":
        return text_content(cell)

    value = cell.find(f"{SHEET_NAMESPACE}v")
    if value is None or value.text is None:
        return ""
    if cell_type == "s":
        return shared_strings[int(value.text)]
    return value.text


def read_xlsx_rows(path: Path) -> list[dict[str, str]]:
    with zipfile.ZipFile(path) as workbook:
        shared_strings: list[str] = []
        if "xl/sharedStrings.xml" in workbook.namelist():
            root = etree.fromstring(workbook.read("xl/sharedStrings.xml"))
            shared_strings = [text_content(item) for item in root]

        sheets = sorted(
            name
            for name in workbook.namelist()
            if name.startswith("xl/worksheets/sheet") and name.endswith(".xml")
        )
        if len(sheets) != 1:
            raise ValueError(f"expected exactly one worksheet, found {len(sheets)}")

        root = etree.fromstring(workbook.read(sheets[0]))
        rows = root.findall(f".//{SHEET_NAMESPACE}sheetData/{SHEET_NAMESPACE}row")
        if not rows:
            raise ValueError("worksheet has no rows")

        parsed_rows: list[dict[int, str]] = []
        for row in rows:
            parsed: dict[int, str] = {}
            for cell in row.findall(f"{SHEET_NAMESPACE}c"):
                reference = cell.attrib.get("r", "")
                parsed[column_index(reference)] = xlsx_cell_value(cell, shared_strings)
            parsed_rows.append(parsed)

    headers = parsed_rows[0]
    result: list[dict[str, str]] = []
    for row in parsed_rows[1:]:
        result.append(
            {
                header: row.get(index, "")
                for index, header in headers.items()
                if header
            }
        )
    return result


def split_designators(value: str) -> set[str]:
    return {item.strip() for item in value.split(",") if item.strip()}


def find_bom_row(rows: list[dict[str, str]], designator: str) -> dict[str, str] | None:
    for row in rows:
        if designator in split_designators(row.get("Designator", "")):
            return row
    return None


def find_pnp_row(rows: list[dict[str, str]], designator: str) -> dict[str, str] | None:
    for row in rows:
        if row.get("Designator") == designator:
            return row
    return None


def read_odb_components_and_nets(
    path: Path,
) -> tuple[dict[str, dict[str, str]], set[str], dict[str, dict[int, str]]]:
    components_name = "job/steps/pcb/layers/comp_+_top/components"
    netlist_name = "job/steps/pcb/netlists/cadnet/netlist"
    components: dict[str, dict[str, str]] = {}
    component_pad_net_ids: dict[str, dict[int, int]] = {}

    with tarfile.open(path, "r:gz") as archive:
        component_file = archive.extractfile(components_name)
        netlist_file = archive.extractfile(netlist_name)
        if component_file is None or netlist_file is None:
            raise ValueError("ODB++ archive is missing required component or netlist data")

        current: dict[str, str] | None = None
        for raw_line in component_file.read().decode("utf-8", errors="replace").splitlines():
            if raw_line.startswith("CMP "):
                fields = raw_line.split(maxsplit=7)
                if len(fields) < 7:
                    current = None
                    continue
                current = {"designator": fields[6], "device": ""}
                components[fields[6]] = current
                component_pad_net_ids[fields[6]] = {}
                continue
            if current is None:
                continue
            footprint = ODB_FOOTPRINT.match(raw_line)
            if footprint is not None:
                current["footprint"] = footprint.group("value")
                continue
            device = ODB_DEVICE.match(raw_line)
            if device is not None:
                current["device"] = device.group("value")
                continue
            if raw_line.startswith("TOP "):
                fields = raw_line.split()
                if len(fields) >= 9 and fields[-4] == "N":
                    component_pad_net_ids[current["designator"]][int(fields[-1])] = int(fields[-3])

        net_names: dict[int, str] = {}
        reading_net_definitions = False
        for raw_line in netlist_file.read().decode("utf-8", errors="replace").splitlines():
            if raw_line.startswith("$"):
                reading_net_definitions = True
                fields = raw_line.split(maxsplit=1)
                if len(fields) == 2:
                    net_names[int(fields[0][1:])] = fields[1]
                continue
            if reading_net_definitions and not raw_line:
                break

    pad_nets = {
        designator: {
            pad: net_names.get(net_id, f"${net_id}")
            for pad, net_id in pad_net_ids.items()
        }
        for designator, pad_net_ids in component_pad_net_ids.items()
    }
    return components, set(net_names.values()), pad_nets


def verify_export_directory(hardware_root: Path) -> list[str]:
    errors: list[str] = []
    paths = {name: hardware_root / name for name in EXPECTED_HASHES}

    for name, expected_hash in EXPECTED_HASHES.items():
        path = paths[name]
        if not path.is_file():
            errors.append(f"missing export: {name}")
        elif sha256(path) != expected_hash:
            errors.append(f"SHA-256 mismatch for {name}")
    if errors:
        return errors

    bom_rows = read_xlsx_rows(paths["BOM_Board1_main_2026-07-15.xlsx"])
    pnp_rows = read_xlsx_rows(paths["PickAndPlace_main_2026_07_15.xlsx"])
    odb_components, odb_nets, odb_pad_nets = read_odb_components_and_nets(
        paths["odb++_pcb_2026-07-15.tgz"]
    )

    for designator, expected in EXPECTED_COMPONENTS.items():
        bom = find_bom_row(bom_rows, designator)
        pnp = find_pnp_row(pnp_rows, designator)
        odb = odb_components.get(designator)
        if bom is None:
            errors.append(f"BOM is missing {designator}")
        else:
            if "device" in expected and bom.get("Comment") != expected["device"]:
                errors.append(f"BOM device mismatch for {designator}")
            if "footprint" in expected and bom.get("Footprint") != expected["footprint"]:
                errors.append(f"BOM footprint mismatch for {designator}")
            if "supplier_part" in expected and bom.get("Supplier Part") != expected["supplier_part"]:
                errors.append(f"BOM supplier part mismatch for {designator}")
        if pnp is None:
            errors.append(f"Pick-and-place is missing {designator}")
        else:
            if "device" in expected and pnp.get("Device") != expected["device"]:
                errors.append(f"Pick-and-place device mismatch for {designator}")
            if "footprint" in expected and pnp.get("Footprint") != expected["footprint"]:
                errors.append(f"Pick-and-place footprint mismatch for {designator}")
            if "pins" in expected and pnp.get("Pins") != expected["pins"]:
                errors.append(f"Pick-and-place pin count mismatch for {designator}")
        if odb is None:
            errors.append(f"ODB++ component data is missing {designator}")
        else:
            if "device" in expected and odb.get("device") != expected["device"]:
                errors.append(f"ODB++ device mismatch for {designator}")
            if "footprint" in expected and odb.get("footprint") != expected["footprint"]:
                errors.append(f"ODB++ footprint mismatch for {designator}")

    for net in sorted(EXPECTED_ODB_NETS):
        if net not in odb_nets:
            errors.append(f"ODB++ netlist is missing {net}")

    for designator, expected_pads in EXPECTED_ODB_PAD_NETS.items():
        actual_pads = odb_pad_nets.get(designator, {})
        for pad, expected_net in expected_pads.items():
            if actual_pads.get(pad) != expected_net:
                errors.append(
                    f"ODB++ pad-to-net mismatch for {designator}.{pad}: "
                    f"expected {expected_net}, found {actual_pads.get(pad, '<missing>')}"
                )

    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--hardware-root",
        required=True,
        type=Path,
        help="directory containing the dated BOM, pick-and-place, and ODB++ exports",
    )
    args = parser.parse_args()

    errors = verify_export_directory(args.hardware_root)
    if errors:
        print("HMC48200T design export verification failed:")
        for error in errors:
            print(f"- {error}")
        return 1

    print("HMC48200T design export verification passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
