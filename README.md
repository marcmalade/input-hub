# INPUT HUB

Seventh Moon Labs — standalone creative sensor/data hub.

## Windows 64-bit · Portable v1.0.0

**[Télécharger INPUT HUB pour Windows x64 sans Orion · Download the portable .exe without Orion](https://github.com/marcmalade/input-hub/releases/download/v1.0.0/INPUT-HUB-1.0.0-win64-portable.exe)** (39 MB)

### Démarrage rapide

1. Double-cliquez sur `INPUT-HUB-1.0.0-win64-portable.exe` et choisissez un dossier vide pour l’extraction.
2. Ouvrez ce dossier et double-cliquez sur **`inputhub.exe`**. Gardez les DLL et les sous-dossiers à côté de l’application.
3. Pour essayer INPUT HUB sans périphérique, cliquez sur **Synthetic demo**.

### Quick start

1. Run `INPUT-HUB-1.0.0-win64-portable.exe` and choose an empty folder for extraction.
2. Open that folder and double-click **`inputhub.exe`**. Keep the DLLs and subfolders alongside the application.
3. To try INPUT HUB without hardware, click **Synthetic demo**.

## Overview

Phases 1–6 implement a C++20 engine, dynamic signal registry, monotonic timing,
timestamped event journal, nine synthetic generators and real video, audio, OSC,
Windows multiport MIDI, GameInput controllers and optional Orion acquisition.
A monochrome Qt 6/QML desktop diagnostic shows source health, video masks,
spatial grids, spectrum, indexed hand geometry, optional face landmarks, events,
signal validity/confidence, measured frequency, short histories, interaction
policies, route values/errors and media-sender health. The phase-4 runtime also
provides OSC/OSCQuery, MIDI output and Spout media senders.

Phase 6 adds project-driven headless operation, bounded failure handling,
independent replay, atomic project saves, interrupted-record recovery, rotating
logs, crash diagnostics and Windows deployment. See the [user guide](docs/USER_GUIDE.md),
[headless guide](docs/HEADLESS.md), [build/release guide](docs/DEVELOPMENT.md) and
[validation report](docs/PHASE_6_VALIDATION.md) for the actual release gate.

The French [Help and detailed tutorial](docs/TUTORIAL.html) explains input/data
selection, individual signal controls, Grid, Optical Flow and other analyses,
with real application screenshots. Open it from **Help / Tutorial** in the app.

The October 4 maintenance update adds per-data Auto highest learning (click to
start, click again to retain the peak), independent video/webcam/still/IR flips,
selectable Leap stereo IR image data and previews, adjustable persistence decay,
and Windows desktop launch without a console window. See the tutorial for use
and the round-5 correction report for validation and deployment evidence.

## Build on Windows

Requirements: CMake 3.24+, a C++20 compiler, Windows SDK, Qt 6.8+ with Quick,
QuickControls2, Multimedia and Network. The verified local toolchain and hardware
are documented in `docs/PHASE_2_VALIDATION.md`. Python can fetch development SDKs
and run the optional live probe; neither executable uses Python.

On Windows, run `./scripts/fetch-spout.ps1` before configuring the phase-4 UI.
It downloads the pinned Spout 2.007.017 development SDK, checks SHA-256 and keeps
it under ignored `.deps/`. The original license is in
`docs/third_party/Spout2-LICENSE.txt`.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 `
  -DCMAKE_PREFIX_PATH="$PWD/.deps/Qt/6.8.3/msvc2022_64"
cmake --build build --config Debug -- /m:1 /nr:false
$env:PATH = "$PWD/.deps/Qt/6.8.3/msvc2022_64/bin;$env:PATH"
ctest --test-dir build -C Debug --output-on-failure
& ./build/Debug/inputhub.exe
```

Use `-G "Visual Studio 17 2022"` with Visual Studio 2022. A serial MSBuild invocation
avoids named-pipe restrictions in the local execution sandbox.
`scripts/run-diagnostics.ps1` starts the local development build with its Qt paths.

To prove core independence, build without Qt:

```powershell
cmake -S . -B build-core -DINPUTHUB_BUILD_UI=OFF
cmake --build build-core --config Debug -- /m:1 /nr:false
ctest --test-dir build-core -C Debug --output-on-failure
```

On other C++20 platforms, select an appropriate CMake generator and pass
`-DCMAKE_BUILD_TYPE=Debug` for a single-configuration build. Those platforms
have not yet been verified. Qt is required when `INPUTHUB_BUILD_UI=ON`.
The Windows MIDI adapter uses WinMM and opens every available input by default.
The gamepad adapter uses Windows GameInput. If the local Orion 3.2.1 SDK is
found, CMake enables the LeapC hand/infrared adapter and the separate legacy
Leap.dll gesture recognizer. The legacy DLL is copied next to the development
executable and delay-loaded; a missing SDK does not prevent the other sources
from starting. Set `INPUTHUB_LEAPC_DLL` when the LeapC runtime is elsewhere.

## Diagnostic use

Run `inputhub --list-devices` to inspect Qt camera and microphone IDs/modes and
Windows MIDI input indices and GameInput controllers. Fresh desktop projects
start with inputs off and a **Project inputs** chooser. **Synthetic demo** enables
test generators; `--live` is the development mode for the available real adapters.
Video and audio select default devices;
OSC listens on UDP port 9000; MIDI listens to all input ports. Unavailable devices
remain visible with an error and retry automatically. Stop or reconnect one source
from the diagnostic without stopping the others. The camera preview shows raw
acquisition frames; the separate Perception view shows derived analysis.

Programmatic `Source::configure` accepts `device_id`, camera `width`/`height`/`fps`,
microphone `sample_rate`/`channels`, OSC `port`/`bind_address`, MIDI `device_index`,
and Orion `dll_path`. Configure before start. The camera stores an independent
`analysis_width`/`analysis_height` setting.
`LeapOrionSource::latest_native_image()` and `image_history()` expose bounded
copies of the two original IR views and their distortion grids. The legacy
adapter retains up to 1024 native swipe, circle, key-tap and screen-tap events
with service timestamps. Phase-4 routes can send their derived signals to
TouchDesigner over OSC or MIDI without requiring TouchDesigner in INPUT HUB.

`TemporalVideoBuffer::shifted` retrieves by timestamp, including the required
50 ms offset. `AudioSource::raw_since` and `OscSource::raw_since` expose bounded
original input histories and missed counts.

`inputhub-diagnostic` is a short hardware-free console acceptance check. It is
not the project-driven `inputhub --headless project.ihub` mode.

See `docs/ARCHITECTURE.md`, `docs/PUBLIC_API.md`, `docs/ROUTING.md`,
`PROJECT_STATUS.md` and the unchanged `docs/INPUT_HUB_CODEX_MASTER_COMMAND.md`.

## Perception

Use ECO / BALANCED / FULL to choose the work-image resolution and Leap/Face
budgets. Video analysis follows fresh input frames by default; the optional
analysis ceiling adds the profile's 15/25/30 Hz limit. Source acquisition is
independent. Learn Background calibrates 20 stable frames. FACE and FLOW are
optional toggles. See `docs/PERCEPTION.md` for algorithms, validity, timing,
limitations, calibration and optional model installation.

For practical live use, build and launch Release:

```powershell
cmake --build build --config Release -- /m:1 /nr:false
./scripts/run-diagnostics.ps1 -Configuration Release
```

Additional checks: `inputhub-analysis-tests`, `inputhub-perception-tests`,
`inputhub-perception-tests --face-models`, and
`inputhub-analysis-tests --benchmark`. `inputhub --perception-probe --profile 1
--face` runs a 15-second live diagnostic and prints per-source rates, errors,
rejections and CPU usage. It is a development test, not project-driven headless mode.
Phase-3 validation evidence is in `docs/PHASE_3_VALIDATION.md`.

## Interaction, routing and outputs

The Routes tab shows live input, processed and output values, update rates,
errors, destination status, media senders and the 22 sensor-independent
interaction policies. Policies can be cycled and candidate priority rotated for
the running session. `--routing-config docs/phase4-routing-example.json` loads
additional policies, routes, processors, destinations and templates at startup.
This file remains a session input; editable `.ihub` projects are described below.

Defaults: webcam motion energy to OSC UDP 9010, interaction focus_x to a second
OSC UDP 9011, Leap HAND A pinch-on to MIDI Note 60, OSCQuery HTTP on localhost
5678, and five named Spout senders. Set `INPUTHUB_MIDI_OUT_PORT` to part of an
output-port name; when unset, the first virtual loopback port is preferred.
No receiver is required to start the app; destination health distinguishes a
sent UDP datagram from a confirmed remote receiver. See `docs/ROUTING.md` for
the exact paths, JSON format, processor parameters and limitations.
Use `inputhub --list-devices --list-device-modes` to inspect camera formats.
The optional `INPUTHUB_CAMERA_WIDTH`, `INPUTHUB_CAMERA_HEIGHT` and
`INPUTHUB_CAMERA_FPS` environment variables select an acquisition mode;
the matching JPEG format is preferred when available to reduce USB bandwidth.
For the tested Q2n-4K, `864`, `480` and `15` with
`QT_MEDIA_BACKEND=windows` select the validated mode. The old Leap Motion
Controller needed a separate direct PC USB port during the simultaneous test.

## Creative workspace, projects and replay

The default view guides a user from **Sources** to **Signals** to **Routes &
Outputs**. Click a signal to inspect its live value and recent history, then
send it to OSC or MIDI CC. OSC/MIDI Learn selects the next incoming control.
Room, microphone, Leap and generic range calibration live in the inspector;
the advanced monitor remains available from the header. The interface uses a
monochrome dark palette and the user-supplied Seventh Moon Labs logo, updated
on 2026-10-03. Starting without arguments opens **Project inputs** with all
sources off. Select inputs/analyses, processing profile, Essential/Full grid/blob
data and 5/15/30 preview FPS, then save these choices in the project. The live
source and signal lists preserve scroll positions while values change.

Start without activating hardware:

```powershell
& ./build/Release/inputhub.exe --demo --project docs/phase5-demo.ihub
```

The on-screen project path accepts `.ihub` JSON files. The session path accepts
`.ihrec` JSON Lines recordings. Record, stop, load, play, pause, seek, adjust
speed or loop from the bottom bar. Playback uses the same public signal paths
as live sources while the physical adapters are stopped in software. The
[format and workflow guide](docs/PHASE_5_FORMATS.md) describes the files,
calibration and limits. No Python or TouchDesigner runtime is required.
