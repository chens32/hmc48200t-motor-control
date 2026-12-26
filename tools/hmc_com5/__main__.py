"""Desktop front end for the OL1 monitor. The operator initiates every connection."""

import sys

from PySide6.QtCore import QTimer, Qt
from PySide6.QtWidgets import (
    QApplication,
    QFormLayout,
    QHBoxLayout,
    QLabel,
    QPlainTextEdit,
    QPushButton,
    QVBoxLayout,
    QWidget,
)

from .monitor import Com5, Watch, num


class Dashboard(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("HMC48200T | OL1 rev.2 monitor")
        self.resize(600, 470)
        self.port = self.watch = None
        layout = QVBoxLayout(self)
        layout.addWidget(QLabel("COM5  /  XDS110 Application UART  /  115200 8N1"))
        layout.addWidget(
            QLabel(
                "Software disarm is not a hardware stop. Disconnect does not disarm."
            )
        )
        buttons = QHBoxLayout()
        layout.addLayout(buttons)
        self.connect_button = QPushButton("Connect to COM5")
        self.disconnect_button = QPushButton("Disconnect")
        self.disarm_button = QPushButton("Request disarm")
        for button, action in (
            (self.connect_button, self.attach),
            (self.disconnect_button, self.drop),
            (self.disarm_button, self.halt),
        ):
            buttons.addWidget(button)
            button.clicked.connect(action)
            button.setAutoDefault(False)

        self.note = QLabel()
        self.note.setWordWrap(True)
        self.note.setTextFormat(Qt.TextFormat.PlainText)
        layout.addWidget(self.note)
        form = QFormLayout()
        layout.addLayout(form)
        self.values = {}
        for name in (
            "DC bus",
            "Bus current",
            "Phase currents (U / V / W)",
            "Lease",
            "Gate / PWM",
            "Trip flags (U / V / W)",
            "Latched faults",
        ):
            value = QLabel()
            form.addRow(name, value)
            self.values[name] = value
        self.log = QPlainTextEdit()
        self.log.setReadOnly(True)
        self.log.setMaximumBlockCount(150)
        layout.addWidget(self.log)
        self.timer = QTimer(self)
        self.timer.setInterval(25)
        self.timer.timeout.connect(self.poll)
        self.drop()

    def attach(self):
        if self.port is not None:
            return
        self.connect_button.setEnabled(False)
        self.log.clear()
        try:
            self.port = Com5()
            self.watch = Watch(self.port, self.log.appendPlainText)
            self.disconnect_button.setEnabled(True)
            self.note.setText("Checking firmware identity...")
            self.timer.start()
        except Exception as exc:
            self.failure(exc)

    def drop(self):
        self.timer.stop()
        if self.watch is not None:
            self.watch.invalidate()
        if self.port is not None:
            self.port.close()
        self.port = self.watch = None
        self.disarm_button.setEnabled(False)
        self.disconnect_button.setEnabled(False)
        self.connect_button.setEnabled(True)
        for value in self.values.values():
            value.setText("--")
        self.note.setText("Disconnected. Output state unknown.")

    def failure(self, exc):
        self.drop()
        self.log.appendPlainText(f"Session closed: {exc}. Output state unknown.")

    def halt(self):
        self.disarm_button.setEnabled(False)
        try:
            self.watch.halt()
            self.note.setText("Waiting for disarm acknowledgement and readback.")
        except Exception as exc:
            self.failure(exc)

    def poll(self):
        w = self.watch
        if w is None:
            return
        try:
            w.receive(self.port.frames())
            w.tick()
            self.disarm_button.setEnabled(w.phase == "watch")
            if w.phase == "watch":
                self.note.setText(
                    w.proof or "Protocol matched. Monitoring without lease renewal."
                )
            d, t = w.data, w.t
            if d:
                self.values["Lease"].setText(f"{num(d, 'lease_ms')} ms")
                self.values["Gate / PWM"].setText(
                    " / ".join(
                        "On" if num(d, k) else "Off"
                        for k in ("gate_live", "pwm_enable")
                    )
                )
                self.values["Trip flags (U / V / W)"].setText(
                    " / ".join(d["tz_" + k] for k in "uvw")
                )
                self.values["Latched faults"].setText(d["latched"])
            if t:
                self.values["DC bus"].setText(f"{num(t, 'vb') / 1000:.3f} V")
                self.values["Bus current"].setText(f"{num(t, 'ib') / 1000:+.3f} A")
                valid = num(t, "ivd") == num(t, "dv") == 1
                currents = " / ".join(f"{num(t, 'i' + k) / 1000:+.2f}" for k in "uvw")
                self.values["Phase currents (U / V / W)"].setText(
                    currents + " A" if valid else "Sample invalid"
                )
        except Exception as exc:
            self.failure(exc)

    def closeEvent(self, event):
        self.drop()
        event.accept()


def main():
    app = QApplication(sys.argv)
    panel = Dashboard()
    panel.show()
    return app.exec()


if __name__ == "__main__":
    sys.exit(main())
