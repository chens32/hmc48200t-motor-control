# OL1 COM5 monitor

This Windows desktop tool displays controller-reported data and offers a single
operator action: **Request disarm**. It is the English version of the COM5
diagnostics from the OL1 project. It does not simulate a motor, flash firmware,
clear faults, arm the controller, start motion, change direction or set speed.

## Open the dashboard

From the repository root, use a Python environment with PySide6 and Qt SerialPort.
For example, in PowerShell:

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install PySide6==6.11.1
.\.venv\Scripts\python.exe -m tools.hmc_com5
```

The dashboard opens disconnected. No device is required to open or close it.
The separate [offline tests](../tests/test_ol1.py) need only the Python standard
library:

```sh
python -m unittest discover -s tools/tests -p test_ol1.py
```

## What the controls do

- **Connect to COM5** looks for one XDS110 Application UART on COM5 (USB
  `0451:bef3`, 115200 baud, 8N1). It checks the `hello` reply against Rev A,
  protocol 7, firmware `0.1.0-rc.38.7-ol1`, and the expected OL1 revision 2
  capabilities. This checks reported fields, not the hardware wiring or binary.
- **Monitoring** alternates `status` and `telemetry` without renewing a run lease.
  The display distinguishes invalid phase samples from zero current. All values
  come from the controller, not independent instruments.
- **Request disarm** sends one real `disarm` command after identification. An
  acknowledgement alone is insufficient. The monitor checks `status`,
  `telemetry` and `status` again for a cleared lease and inactive outputs,
  including all three one-shot trip flags. This is controller readback, **not**
  evidence of a stationary shaft or electrical isolation.
- **Disconnect** closes the port without sending a command. A malformed,
  unexpected or late response closes the session and clears the display.
  There is no automatic reconnect or retry.

Use only within a separately approved bench procedure. The application is not
an emergency stop. See [safety requirements](../../SAFETY.md) and the
[OL1 source inventory](../../ports/ccs-hmc48200t-ol1/).
