"""OL1 revision 2 monitor. No Qt import or device discovery at module load."""

import re
from collections import deque
from time import monotonic

FW = "0.1.0-rc.38.7-ol1"
SPEC = dict(ol1="1", olrev="2", olmin="12", olmax="15", olms="6000")
ID = dict(
    board="HMC48200T",
    rev="A",
    proto="7",
    build="BL5_V2_FLASH",
    storage="flash",
    profile_schema="4",
    run_control="1",
)


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def parse(line, command):
    require(
        0 < len(line) <= 2048 and all(32 <= ord(c) <= 126 for c in line),
        "Invalid serial frame",
    )
    parts = line.split()
    require(len(parts) > 1 and parts[0] == "OK", line[:120])
    d = {}
    for field in parts[1:]:
        k, sep, v = field.partition("=")
        require(
            sep and k and v and "=" not in v and k not in d,
            "Duplicate or incomplete field",
        )
        d[k] = v

    require(d.get("cmd") == command, "Out-of-order response: " + command)
    return d


def num(d, key):
    v = d[key]
    require(
        re.fullmatch(r"-?[0-9]{1,10}|0x[0-9a-fA-F]{1,8}", v),
        "Invalid numeric field: " + key,
    )
    return int(v, 16 if v.startswith("0x") else 10)


def unpack(frame):
    require(
        type(frame) is bytes
        and 3 < len(frame) <= 2050
        and frame.endswith(b"\r\n")
        and all(32 <= x <= 126 for x in frame[:-2]),
        "Invalid or oversized serial frame",
    )
    return frame[:-2].decode("ascii")


class Passive:
    def __init__(self):
        from PySide6.QtCore import QIODevice
        from PySide6.QtSerialPort import QSerialPortInfo, QSerialPort

        hits = [
            p
            for p in QSerialPortInfo.availablePorts()
            if p.portName() == "COM5"
            and p.vendorIdentifier() == 0x451
            and p.productIdentifier() == 0xBEF3
            and "XDS110" in p.description()
            and "Application" in p.description()
        ]
        require(len(hits) == 1, "No unique COM5 XDS110 Application UART")
        self.port = p = QSerialPort(hits[0])
        self.buf = b""
        try:
            require(
                p.setBaudRate(115200)
                and p.setDataBits(QSerialPort.DataBits.Data8)
                and p.setParity(QSerialPort.Parity.NoParity)
                and p.setStopBits(QSerialPort.StopBits.OneStop)
                and p.setFlowControl(QSerialPort.FlowControl.NoFlowControl),
                "Serial configuration failed",
            )
            p.setReadBufferSize(4096)
            require(p.open(QIODevice.OpenModeFlag.ReadWrite), p.errorString())
            require(
                p.setDataTerminalReady(False) and p.setRequestToSend(False),
                "Handshake configuration failed",
            )
        except Exception:
            self.close()
            raise

    def close(self):
        if self.port.isOpen():
            self.port.close()
        self.port.deleteLater()


READS = frozenset((b"hello\r\n", b"status\r\n", b"telemetry\r\n"))
HALT = b"disarm\r\n"


class Com5(Passive):
    source = "COM5 / Monitor and disarm"

    def __init__(self):
        # Construct only after a deliberate operator connection.
        super().__init__()
        self.ident = False

    def send(self, b):
        require(
            type(b) is bytes and (b in READS or (self.ident and b == HALT)),
            "Command not permitted",
        )
        p = self.port
        require(p.isOpen() and p.write(b) == len(b), "Serial write failed")
        p.flush()

    def frames(self):
        p = self.port
        require(
            p.isOpen() and p.error() == type(p).SerialPortError.NoError, p.errorString()
        )
        self.buf += bytes(p.readAll())
        require(len(self.buf) <= 4096, "Receive buffer overflow")
        frames = []
        while b"\n" in self.buf:
            raw, self.buf = self.buf.split(b"\n", 1)
            frames.append(unpack(raw + b"\n"))
        require(len(self.buf) <= 2049, "Oversized partial frame")
        return frames


def off_status(d):
    require(
        all(num(d, k) == 0 for k in ("arm", "gate_live", "pwm_enable"))
        and all(
            0 <= num(d, "tz_" + k) <= 65535 and num(d, "tz_" + k) & 4 for k in "uvw"
        ),
        "Controller does not report all outputs blocked",
    )
    require(
        num(d, "lease_ms") == 0 and num(d, "i_valid") == 0,
        "Lease or current-valid flag still active",
    )
    require(num(d, "state") in (0, 1, 2, 8), "Controller state still active")


def off_sample(d):
    require(
        all(num(d, k) == 0 for k in ("a", "r", "dv", "ivd"))
        and num(d, "rs") in (0, 9)
        and num(d, "st") in (0, 1, 2, 8),
        "Run request, gate drive or sample still active",
    )


class Watch:
    def __init__(self, port, log, clock=monotonic):
        self.port = port
        self.log = log
        self.now = clock
        self.port.ident = False
        self.pending = deque()
        self.due = 0
        self.next = 0
        self.phase = "identify"
        self.proof = ""
        self.data = {}
        self.t = {}
        self.prev = None
        self.checks = deque()
        self.asked = False
        self.count = 0
        self.tx("hello")

    def tx(self, q):
        if q == "disarm":
            require(
                self.port.ident and self.phase == "stopping" and self.asked,
                "Disarm is not authorized for this session",
            )
        if not self.pending:
            self.due = self.now() + 0.8
        self.pending.append(q)
        try:
            self.port.send((q + "\r\n").encode("ascii"))
        except Exception:
            self.invalidate()
            raise
        if q in ("hello", "disarm") or self.phase == "stopping":
            self.log("TX " + q)

    def halt(self):
        require(
            self.phase == "watch" and self.port.ident,
            "Identify the device and wait for any pending disarm",
        )
        self.phase = "stopping"
        self.proof = "Disarm not confirmed"
        self.asked = True
        self.checks = deque(["status", "telemetry", "status"])
        self.tx("disarm")  # Send immediately even if a preceding read is in flight.
        self.due = self.now() + 0.95
        self.log("Disarm requested. Waiting for acknowledgement and readback.")

    def receive(self, lines):
        try:
            self._accept(lines)
        except Exception:
            self.invalidate()
            raise

    def invalidate(self):
        self.port.ident = False
        self.phase = "error"
        self.proof = ""
        self.data = {}
        self.t = {}
        self.pending.clear()
        self.checks.clear()

    def _accept(self, lines):
        require(
            len(lines) <= len(self.pending), "Unexpected frame or controller restart"
        )
        for line in lines:
            require(self.pending and self.now() < self.due, "Expired response")
            q = self.pending.popleft()
            d = parse(line, q)
            if q == "hello":
                require(
                    all(
                        d.get(k) == v
                        for k, v in {**ID, **SPEC, "fw": FW, "power": "1"}.items()
                    ),
                    "Expected HMC48200T Rev A / OL1 rev.2",
                )
                self.port.ident = True
                self.phase = "watch"
                self.log("Protocol match: " + FW + " / rev.2")
            elif q == "disarm":
                require(
                    self.phase == "stopping" and self.asked,
                    "Unexpected disarm response",
                )
                self.asked = False
                self.log("Disarm acknowledged; readback still pending")
            elif q == "status":
                for k in (
                    "gate_live",
                    "pwm_enable",
                    "arm",
                    "lease_ms",
                    "latched",
                    "tz_u",
                    "tz_v",
                    "tz_w",
                    "state",
                    "i_valid",
                ):
                    num(d, k)
                self.data = d
                try:
                    off_status(d)
                except (KeyError, ValueError):
                    self.proof = ""
                    if self.phase == "stopping" and not self.asked:
                        raise
            elif q == "telemetry":
                for k in (
                    "seq",
                    "vb",
                    "ib",
                    "iu",
                    "iv",
                    "iw",
                    "ivd",
                    "dv",
                    "t0",
                    "t1",
                    "rt",
                    "rf",
                    "rs",
                    "a",
                    "r",
                    "l",
                    "c",
                    "f",
                    "st",
                ):
                    num(d, k)
                n = num(d, "seq")
                require(
                    0 <= n <= 0xFFFFFFFF
                    and (
                        self.prev is None or 0 < ((n - self.prev) & 0xFFFFFFFF) < 3500
                    ),
                    "Telemetry sequence error",
                )
                self.prev = n
                self.t = d
                try:
                    off_sample(d)
                except (KeyError, ValueError):
                    self.proof = ""
                    if self.phase == "stopping" and not self.asked:
                        raise
            if self.phase == "stopping" and not self.asked and not self.pending:
                if self.checks:
                    self.tx(self.checks.popleft())
                else:
                    self.phase = "watch"
                    self.proof = "Controller reports outputs blocked and lease cleared. The shaft may still be moving."
                    self.log(self.proof)
                    self.next = self.now() + 0.2

    def tick(self):
        if self.pending:
            if self.now() >= self.due:
                query = self.pending[0]
                self.invalidate()
                raise ValueError("Response timeout: " + query)
            return
        if self.phase == "watch" and self.now() >= self.next:
            self.tx(("status", "telemetry")[self.count % 2])
            self.count += 1
            self.next = self.now() + 0.16
