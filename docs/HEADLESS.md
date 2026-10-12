# INPUT HUB — headless operation

Run a saved project with no QML engine or window:

```powershell
& 'C:/path/to/INPUT HUB/inputhub.exe' --headless 'C:/shows/installation.ihub' | Out-Host
```

The executable initializes Qt's offscreen GUI platform for multimedia and image
annotation services, but creates no QML engine or window. It loads source configuration and routes,
then runs the same acquisition, analysis, interaction, output and session
services as the desktop. Its Qt runtime is included in the installer; development
tools, Python and TouchDesigner are not needed.

```powershell
inputhub --headless examples/demo.ihub --run-seconds 30 --log-dir C:/shows/logs | Out-Host
```

`--run-seconds` accepts 1–86400 and is optional. Ctrl+C/Ctrl+Break in a console
request orderly shutdown. Sources, replay/record workers, destinations and media
senders are stopped before the engine is drained. For unattended deployments,
use a supervisor that allows this graceful stop before forced termination.
This executable is not registered as a Windows service. Spout needs a suitable
interactive Windows/DirectX session; service-session media sharing is untested.

The Windows executable uses the GUI subsystem and never allocates a console.
Headless reuses an existing parent console when available, preserving Ctrl+C.
In PowerShell, the `Out-Host` pipeline above also waits for a GUI executable and
shows its diagnostic output. Redirected stdout and logs remain supported.

`HEADLESS_READY` means the project was accepted, not that every physical source
is connected. Every five seconds, `HEALTH`, `SOURCE`, `ROUTE` and `MEDIA` lines
show RAM, cumulative process CPU seconds, validity-related connection state,
Hz, drops, errors, measured latency where available and delivery counts. These
lines also enter the asynchronous rotating log. `HEADLESS_STOPPED` confirms
normal shutdown. The final source lines show stopped states deliberately.

Defaults: OSC input UDP 9000, OSCQuery HTTP `127.0.0.1:5678`; output ports are
stored per route. Numeric IP addresses are required. OSCQuery is read-only and
local; `http://127.0.0.1:5678/?HOST_INFO` identifies the service and `/ih/v1/`
provides the discovery tree. UDP does not acknowledge receipt. Do not run two
instances using the same listening ports and Spout sender names.

The normal log is `%LOCALAPPDATA%/Seventh Moon Labs/INPUT HUB/logs/inputhub.log`.
At 8 MiB it rotates to `.previous`. A bounded 256-line queue reports lost log
lines as `LOG_QUEUE_DROPS`; no capture worker waits for disk output. On an
unhandled native Windows exception, an `inputhub-<pid>.dmp` minidump is attempted
in the same directory. Keep matching executable/PDB artifacts when investigating
a crash. Dumps can contain process data; they are never uploaded automatically.
Forced process termination/power loss cannot guarantee a dump or flushed log.

Missing peripherals are visible and do not prevent other routes from running.
Invalid project syntax/version returns exit code 2. Successful timed or graceful
stop returns 0. Optional FACE/Leap failures remain source errors. Configuration
and calibration are described in [PHASE_5_FORMATS.md](PHASE_5_FORMATS.md).

Useful environment overrides: `INPUTHUB_LEAPC_DLL`, `INPUTHUB_FACE_MODEL_DIR`,
`INPUTHUB_MIDI_OUT_PORT`, `INPUTHUB_CAMERA_WIDTH/HEIGHT/FPS`. Project values take
precedence when supplied. Windows defaults to `QT_MEDIA_BACKEND=windows` for the
tested compressed webcam modes; an explicit environment override is respected.
