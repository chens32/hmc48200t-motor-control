"""Offline tests only. No Qt imports, port enumeration or device I/O."""

import hashlib
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from hmc_com5 import monitor as m  # noqa: E402

HELLO = (
    "OK cmd=hello proto=7 board=HMC48200T rev=A build=BL5_V2_FLASH "
    "fw=0.1.0-rc.38.7-ol1 storage=flash power=1 profile_schema=4 run_control=1 "
    "ol1=1 olrev=2 olmin=12 olmax=15 olms=6000"
)
STATUS = (
    "OK cmd=status gate_live=0 pwm_enable=0 arm=0 lease_ms=0 latched=0 "
    "tz_u=0x0004 tz_v=4 tz_w=4 state=1 i_valid=0"
)
SAMPLE = (
    "OK cmd=telemetry seq=100 vb=24000 ib=-1 iu=0 iv=0 iw=0 ivd=0 dv=0 "
    "t0=0 t1=0 rt=0 rf=0 rs=0 a=0 r=0 l=0 c=0 f=0 st=1"
)
ACK = "OK cmd=disarm"


class Port:
    def __init__(self):
        self.sent = []

    def send(self, data):
        self.sent.append(data)


class MonitorTests(unittest.TestCase):
    def setUp(self):
        self.clock = 0
        self.port = Port()
        self.w = m.Watch(self.port, lambda line: None, lambda: self.clock)

    def test_exact_transport_allowlist(self):
        # Exercise the real send guard without constructing a Qt serial port.
        transport = object.__new__(m.Com5)
        transport.port = Mock()
        transport.port.write.side_effect = len
        for transport.ident in (False, True):
            for frame in (
                b"start\r\n",
                b"disarm\n",
                b"hello\r\nstatus\r\n",
                b"ol1 poll\r\n",
            ):
                with self.assertRaises(ValueError):
                    transport.send(frame)
        transport.port.write.assert_not_called()
        transport.ident = False
        with self.assertRaises(ValueError):
            transport.send(b"disarm\r\n")
        transport.ident = True
        for frame in (b"hello\r\n", b"status\r\n", b"telemetry\r\n", b"disarm\r\n"):
            transport.send(frame)
        self.assertEqual(transport.port.write.call_count, 4)

    def test_bad_frames(self):
        for data in (b"OK\n", b"OK\r\nOK\r\n", b"\x00OK\r\n", b"x" * 2049 + b"\r\n"):
            with self.assertRaises(ValueError):
                m.unpack(data)
        self.assertEqual(m.unpack(b"OK cmd=hello\r\n"), "OK cmd=hello")

    def test_reject_identity_or_duplicate(self):
        for line in (
            HELLO.replace("olrev=2", "olrev=1"),
            HELLO + " rev=A",
            HELLO.replace("rev=A", "rev=B"),
            HELLO.replace("38.7", "38.6"),
        ):
            port = Port()
            w = m.Watch(port, lambda line: None)
            with self.assertRaises(ValueError):
                w.receive([line])
            with self.assertRaises(ValueError):
                w.halt()
            self.assertEqual(port.sent, [b"hello\r\n"])

    def test_no_automatic_disarm_or_renewal(self):
        self.w.receive([HELLO])
        for line in (STATUS, SAMPLE, STATUS, SAMPLE.replace("seq=100", "seq=200")):
            self.clock += 0.2
            self.w.tick()
            self.w.receive([line])
        self.assertEqual(
            self.port.sent, [b"hello\r\n"] + [b"status\r\n", b"telemetry\r\n"] * 2
        )
        self.assertFalse(self.w.proof)

    def test_disarm_does_not_wait_for_pending_query(self):
        self.w.receive([HELLO])
        self.w.tick()
        self.w.halt()
        self.assertEqual(self.port.sent[-2:], [b"status\r\n", b"disarm\r\n"])
        self.w.receive([STATUS.replace("arm=0", "arm=1"), ACK])
        with self.assertRaises(ValueError):
            self.w.halt()
        self.w.receive([STATUS])
        self.w.receive([SAMPLE])
        self.assertEqual(self.w.phase, "stopping")
        self.w.receive([STATUS])
        self.assertEqual(
            self.port.sent[-3:], [b"status\r\n", b"telemetry\r\n", b"status\r\n"]
        )
        self.assertEqual(self.w.phase, "watch")
        self.assertIn("blocked", self.w.proof)
        self.clock += 0.3
        self.w.tick()
        self.w.receive([SAMPLE.replace("seq=100", "seq=300").replace("dv=0", "dv=1")])
        self.assertFalse(self.w.proof)

    def test_bad_readback_invalidates_session(self):
        for replies in (
            [STATUS.replace("tz_w=4", "tz_w=0")],
            [STATUS.replace("lease_ms=0", "lease_ms=1")],
            [STATUS, SAMPLE.replace("dv=0", "dv=1")],
            [STATUS, SAMPLE, STATUS.replace("gate_live=0", "gate_live=1")],
            [SAMPLE],
        ):
            port = Port()
            w = m.Watch(port, lambda line: None)
            w.receive([HELLO])
            w.halt()
            w.receive([ACK])
            for line in replies[:-1]:
                w.receive([line])
            with self.assertRaises(ValueError):
                w.receive(replies[-1:])
            self.assertFalse(port.ident or w.proof)
            self.assertEqual(w.phase, "error")

    def test_timeout_never_retries(self):
        self.w.receive([HELLO])
        self.w.halt()
        self.clock += 1
        with self.assertRaises(ValueError):
            self.w.tick()
        self.w.tick()
        self.assertFalse(self.port.ident or self.w.proof)
        self.assertEqual(self.port.sent, [b"hello\r\n", b"disarm\r\n"])

    def test_repeated_telemetry_is_not_fresh(self):
        self.w.receive([HELLO])
        for line in (STATUS, SAMPLE, STATUS):
            self.clock += 0.2
            self.w.tick()
            self.w.receive([line])
        self.clock += 0.2
        self.w.tick()
        with self.assertRaises(ValueError):
            self.w.receive([SAMPLE])
        self.assertFalse(self.port.ident)


class SourceTests(unittest.TestCase):
    def test_inventory(self):
        ol1 = ROOT / "ports/ccs-hmc48200t-ol1"
        alpha = ROOT / "ports/ccs-hmc48200t-alpha31"
        manifest = json.loads((ol1 / "sources.json").read_text(encoding="utf-8"))
        self.assertEqual(manifest["firmware"], m.FW)
        self.assertEqual(str(manifest["protocol_revision"]), m.SPEC["olrev"])
        files = manifest["files"]
        self.assertEqual(len(files), 26)
        self.assertEqual(
            {p.name for p in (ol1 / "src_board").iterdir()},
            {name for name, entry in files.items() if entry["source"] == "ol1"},
        )
        for name, entry in files.items():
            folder = {"ol1": ol1, "alpha31": alpha}[entry["source"]]
            data = (folder / "src_board" / name).read_bytes().replace(b"\r\n", b"\n")
            self.assertEqual(hashlib.sha256(data).hexdigest(), entry["lf_sha256"], name)
