# INPUT HUB — development and release

Build requirements: CMake ≥3.24, C++20 compiler, Windows SDK, Qt 6.8 with Quick,
QuickControls2, Multimedia and Network. Optional SDK/model fetch scripts pin
their downloads and checksums. Python is only a development/probe utility.

```powershell
cmake -S . -B build-release -G 'Visual Studio 18 2026' -A x64 `
  -DCMAKE_PREFIX_PATH="$PWD/.deps/Qt/6.8.3/msvc2022_64"
cmake --build build-release --config Release -- /m:1 /nr:false
ctest --test-dir build-release -C Release --output-on-failure
cmake -S . -B build-core -DINPUTHUB_BUILD_UI=OFF
cmake --build build-core --config Debug -- /m:1 /nr:false
ctest --test-dir build-core -C Debug --output-on-failure
```

Run Debug/Release CTest sequentially because application tests share local
OSCQuery port 5678. Tests create temporary files under the build directory and
need write access. The native crash test deliberately crashes only a child
process with modal error dialogs disabled and checks its minidump.

## Adapters and registry

A source implements `Source` (`configure`, `start`, `stop`, `reconnect`, `status`,
`configuration`). Attach a unique engine channel before starting the engine.
One producer owns each SPSC channel. Dynamically register canonical `/ih/v1/`
descriptors; retain original raw values separately and publish timestamped
samples/events through `Channel::publish`. No UI/destination callback belongs
in acquisition. Report drops and errors, use bounded raw histories and mark
`connected=false` on loss. Stop joins the worker; reconnect keeps descriptor IDs
stable. New adapter types must extend session configuration validation as well
as composition; there is no runtime binary plugin loader in V1.

A DATA output implements `routing::Destination`: bounded `enqueue`, independent
worker, inspectable `DestinationStatus`. Register it at the composition/session
boundary. Conversion to MIDI's limited precision occurs only at that adapter.
MEDIA outputs read immutable images on separate workers; Spout is isolated in
`src/outputs/spout.cpp`. A future Syphon implementation must retain that separation.

Registry paths and IDs are stable for a session. Descriptors, latest samples and
event journals are mutex-protected. Registry discovery is capped at 65,536
signals; OSC discovery at 4,096 per adapter. Values must match declared type and
finite/range/time rules. `events_since` has a cursor and explicit missed count.
`find(id)` supports efficient recorder descriptor lookup. Stop producers before
`Engine::synchronize` when handing ownership to replay. See
[ARCHITECTURE.md](ARCHITECTURE.md), [PUBLIC_API.md](PUBLIC_API.md),
[ROUTING.md](ROUTING.md) and [PHASE_5_FORMATS.md](PHASE_5_FORMATS.md).

## Packaging

```powershell
./scripts/fetch-nsis.ps1
./scripts/package-windows.ps1 -BuildDirectory build-release
```

The script creates a fresh portable staging directory and
`artifacts/INPUT-HUB-1.0.0-Setup.exe`, plus a SHA-256 manifest. It runs
[windeployqt](https://doc.qt.io/qt-6.8/windows-deployment.html) with QML import
scanning and explicit plugin directories, copies app-local release CRTs,
optional face models and documentation, then builds a per-user NSIS installer.
`-IncludeLeap` is intended for local tests with the existing legacy SDK;
the default package starts without Leap DLLs. No drivers or services are installed.
The menu shortcut opens the input chooser with sources off; the hardware-free
demo remains available from its button or `--demo`. The uninstaller removes an
explicit list of installed files, preserving unknown user files and logs.

Preserve matching Release symbols in development artifacts for local minidump
analysis. Signing is not configured; this produces an unsigned local release
candidate. Nothing is uploaded or published by the packaging script.

## Validation and profiling

`inputhub-performance-probe` measures deterministic video with flow on/off,
audio FFT and optional ONNX detector cost. `scripts/phase6-live-probe.py` uses
available hardware without human gestures; it receives OSC, kills only its own
Spout receiver, restarts that receiver, reads actual texture pixels, collects
OSCQuery state and samples process/thread CPU/RAM. It does not touch power, USB,
drivers or Windows network settings. Software lifecycle/fault tests do not
constitute a physical unplug test. Record that distinction in validation reports.

The CPU-only core, interaction and routing are portable C++20. Qt camera/audio,
UDP, project/record formats and session logic have no Windows handles. Platform
code is confined to WinMM, GameInput, Orion, Spout and runtime support. macOS
needs CoreMIDI/Syphon/tracking adapters and CI validation; this phase performs
the boundary audit only, not a port.
