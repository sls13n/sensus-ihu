# CE Touch Console

Windows Embedded Compact 7 ARM console utility for tapping and sliding on the Sensus IHU touchscreen and pressing its physical Home button through native OEM input interfaces.

Requires the tested OEM firmware interface. Touch commands use the 768 x 1024 screen and require at least one native touch receiver. The tool verifies the firmware interface and sends each gesture to all matching receivers present when the command starts, including projection/video receivers. It works before the first physical touch after boot and does not require installing a driver.

## Build

Requirements:

- Visual Studio 2008 with the Windows CE ARM compiler.
- Toradex CE 7.0 SDK (`Toradex_CE700`).

From the `ce-touch-console` directory, run:

```bat
build-oem.cmd
```

From PowerShell:

```powershell
.\build-oem.cmd
```

The script initializes the compiler environment automatically. Default paths:

```text
VS_ROOT=C:\Program Files (x86)\Microsoft Visual Studio 9.0
SDK_ROOT=C:\Program Files (x86)\Windows CE Tools\SDKs\Toradex_CE700
```

Set `VS_ROOT` and `SDK_ROOT` before building if installed elsewhere. Output: `build\ce-oem-touch.exe`.

## Usage

Copy `build\ce-oem-touch.exe` to the device, for example `\HDD8\ce-touch\`, and run it from the device console or telnet session.

```text
ce-oem-touch.exe tap X Y [hold_ms] [--dry-run]
ce-oem-touch.exe tap-center [hold_ms] [--dry-run]
ce-oem-touch.exe slide X1 Y1 X2 Y2 [duration_ms] [--hold-before MS] [--hold-after MS] [--dry-run]
ce-oem-touch.exe button [hold_ms] [--dry-run]
```

Coordinates are native screen pixels: X = 0-767, Y = 0-1023. `tap-center` uses `(383,511)`.

| Argument | Default | Range |
| --- | --- | --- |
| Tap `hold_ms` | 120 ms | 1-10000 ms |
| Button `hold_ms` | 200 ms | 1-10000 ms |
| Slide `duration_ms` | 500 ms | 1-10000 ms |
| `--hold-before MS` | 0 ms | 0-10000 ms |
| `--hold-after MS` | 0 ms | 0-10000 ms |

A slide presses at the starting point, optionally holds there, moves in a straight line over `duration_ms`, optionally holds at the endpoint, then releases. The contact stays down throughout. Both hold options are optional and independent; their durations are added to the movement duration. Actual timing follows device scheduling.

`button` sends the physical button's native press/release event pair through the OEM remote-control event queues. On the tested firmware this is the Home button. It reads the firmware routing table and verifies all required receivers before sending input. It attempts release even if sending a press fails. The command requires the tested OEM services to be running; it does not install a driver or change the SubCPU. Longer holds follow the current UI's button behavior.

Examples:

```text
ce-oem-touch.exe tap-center
ce-oem-touch.exe tap 384 1010 1
ce-oem-touch.exe tap 384 511 1000
ce-oem-touch.exe slide 384 900 384 300 600
ce-oem-touch.exe slide 384 900 384 300 600 --hold-before 1000 --hold-after 200
ce-oem-touch.exe slide 384 900 384 300 --dry-run
ce-oem-touch.exe button
ce-oem-touch.exe button 500
ce-oem-touch.exe button 200 --dry-run
```

`--dry-run` prints the target and planned timing without injecting input. Put it last for taps and button presses; slide options may appear in any order after the coordinates and optional duration. Run one command at a time and wait for completion.

Results are printed to the console and the device debug output. `NATIVE_RECEIVER` lists touch targets; `NATIVE_BOOTSTRAP` identifies an untouched queue validated against the firmware. `BUTTON_RECEIVER` lists button targets. `END_CONSUMED` means all selected receivers drained the submitted input records; the visible response depends on the current UI. Avoid physical touches or button presses while a synthetic command is running.

Exit codes: `0` completed, `2` invalid arguments, `3` unavailable or incompatible native interface, `4` injection or queue-consumption failure.
