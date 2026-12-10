# flrig+

A compact, modern interface and additional metering/remote-control features
built on [stock flrig](https://github.com/w1hkj/flrig). This README describes
the changes in this fork. The existing radio drivers, CAT controls, XML-RPC
interface and original Narrow/Wide/Touch layouts are retained. Hardware testing
has focused on the FT-891; other supported radios still need hardware validation.

![flrig+ Cobalt Glass workspace](docs/screenshots/cobalt-glass.png)

Screenshots show native controls with an isolated FT-891 test profile.

## Modern, movable workspace

- **Cobalt Glass** styling: blue VFO glass, italic frequency digits, segmented
  meters, silver action buttons and clearer configuration menus.
- Separate VFO A, VFO B, signal/transmit, gain/filter and radio-control panels.
  Auto layout reflows them as the window changes size.
- **Arrange** unlocks dragging and resizing. Pane dimensions snap to an 8-pixel
  grid; resizing the window in Arrange mode preserves each pane's geometry.
- **A–E layout memories** beside Auto layout: short press loads, hold for
  0.7 seconds saves. Right-click provides explicit Save/Load actions. Layouts
  are stored separately for each radio and original layout preset.
- **Light, Dark, Custom and Cobalt Glass** themes in the UI settings.
- Radio controls in a responsive grid, with distinct PTT/Tune buttons and
  centered labels. Advanced rig-specific controls remain under **More controls**.
- Blue-filled, labeled sliders with selectable **1, 5 or 10** increments for
  dragging, wheel and keyboard input. Values reported by the radio stay exact.
- A UTC clock, per-VFO mode badges, MHz entry and grouped frequency displays
  such as `14.195.000`, with smaller, baseline-aligned final digits.

## Read the radio at startup

Startup adopts the radio's current VFO frequencies and modes instead of replaying
saved tuning. The FT-891 is read without swapping its VFOs or sending frequency
commands. Other drivers retain their selected-VFO readback and return to the
original VFO. Drivers without hardware readback retain their cached displays
without transmitting saved tuning. Manual tuning, memories and remote CAT
commands remain available. Exit also leaves the current tuning and active VFO
untouched by default. Existing profiles migrate once to disable legacy automatic
frequency/mode/bandwidth/split restoration; those options can still be explicitly
enabled under Config → Restore.

## Four signal/transmit meters

**S, power, ALC and SWR** are visible together. Receive/transmit state,
unsupported capabilities and disabled polling remain explicit. Existing meter
filtering, peak hold, power scales and detailed meter windows are retained.

SWR ratios use model-specific Hamlib calibration data where available, applied
to the original CAT counts. Native ratio-reporting radios retain their ratios;
models without a supported conversion retain relative readings. Estimated
ratios are marked `~`, and calibration limits are marked `+`.
[Calibration coverage and pinned source revision](doxygen/user_src_doc/swr_calibration.txt).

The FT-891 power meter uses its nonlinear Hamlib RM5 calibration curve, fixing
the previous reading of approximately 80 W when the reported count corresponds
to about 100 W. Metered output remains separate from the RF-power setpoint.

## Managed rigctl server

**Config → Server** can start and stop Hamlib's `rigctld`, sharing flrig+'s
existing radio connection through XML-RPC. Other CAT applications select
**Hamlib NET rigctl**, host `127.0.0.1`, port `4532`. The enable state, listen
address, port and executable path are saved across launches.

![flrig+ server configuration](docs/screenshots/rigctl-server.png)

Hamlib's `rigctld` must be installed separately; it is optional for normal CAT
control. The managed process is stopped on app exit, refreshes after rig
initialization, reports failures and keeps its own diagnostic log. On macOS
and Linux it does not inherit flrig+'s serial-port or server descriptors.
[Server details](doxygen/user_src_doc/rigctl_server.txt).

## Packaging changes

The app is named **flrig+**, and the executable is **flrig-plus**. Dedicated
macOS, Linux and Windows build/package targets and a three-platform CI workflow
have been added. Existing stock configuration files remain compatible.
[Build targets and dependencies](BUILDING.md).

Based on flrig by W1HKJ and its contributors; distributed under the existing
[GNU GPL license](COPYING). Hamlib calibration provenance is retained in the
linked coverage audit.
