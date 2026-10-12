# Phase 6 — final validation and local Windows release

**COMPLETE — 2026-10-02.** Windows 11 x64, Ryzen 7 6800H (8 physical /
16 logical cores), MSVC 19.50.35728, Qt 6.8.3, CMake 4.3.3 / Visual Studio 18.
The V1 local Windows quality gate passes within the evidence and limitations
below. This is an unsigned local release, not a published distribution.

The user authorized phase 6 only and is remote/absent. No reboot, power cycle,
USB unplug, gesture, key press or other physical intervention was requested.
Software lifecycle/fault injection is distinguished from physical validation.
Earlier performed-gesture/USB evidence remains in the phase-2 and phase-4 reports.

## Implemented and audited

- Extracted project/record/replay into `inputhub-session` / `SessionController`.
  Desktop and headless use the same services. Core, analysis, interaction and
  routing remain independent of Qt/QML. The old UI header is a compatibility alias.
- Replay has its own worker, bounded batches and synchronized controls. A drain
  barrier and once-per-disconnect invalidation prevent stopped acquisition from
  invalidating replay. Current interaction policies recompute interaction values;
  recorded interaction samples do not compete with that writer.
- Project validation precedes mutation; adapter configuration failures roll back.
  `QSaveFile` replaces projects atomically. Recording uses a bounded asynchronous
  tap and reports write failures. Interrupted recordings recover complete lines
  with an explicit unknown-final-loss warning. Source timestamps/raw values stay
  separate from playback time and derived values.
- Registry capacity is 65,536 signals, OSC discovery 4,096 per adapter. Projects
  are limited to 16 MiB; recordings to 256 MiB / one million samples / 1 MiB per
  line. OSCQuery bounds request size, connections and request time, handles
  fragmentation and closes clients on stop. No unlimited discovery/file growth.
- Fixed OSC/MIDI destination worker lifetime races; bounded MIDI note-offs and
  unavailable-output retries; moved driver reset/close outside the status lock.
  Stale route state and processor history reset when their input becomes invalid.
- Added queued rotating logs, graceful console/timed shutdown, and Windows native
  minidumps. Release stays optimized and retains matching PDB diagnostics.
  GameInput and Leap are optional at runtime; ONNX/model loading stays optional.
- Headless loads `.ihub`, sources, policies and outputs without a QML engine or
  window. It uses Qt's offscreen **QGuiApplication** for multimedia/image text;
  an initial QCoreApplication-only live test exposed a font-service abort, fixed
  before final validation. Health/source/route/media lines expose errors and drops.
- Packaged Qt/QML/plugins, app-local CRT, Spout, optional CPU inference/models,
  assets and notices. Added per-user NSIS install/uninstall and hardware-free
  first-run shortcut. Offscreen fonts, empty preview rendering and hidden preview
  timers were corrected; final native and packaged screenshots were inspected.

Audit focus included duplicate session state, ownership/lifetimes, shared state,
blocking I/O, UI coupling, platform leakage and unbounded allocation. Stable
algorithms were retained. Snapshot/configuration mutexes and dynamic descriptor
registration remain: this is soft real time, not a hard-deadline or lossless
overload guarantee. Acquisition does not wait for file, UI, inference or output
workers; full queues report loss. Blocked-UI tests verify continued recording and
replay, and perception/failure tests verify independent worker progress.

Windows APIs remain in WinMM, GameInput, Orion, Spout and runtime-support adapters.
Video/audio use Qt adapters; common paths/network/session formats avoid Windows
handles. A future macOS port needs CoreMIDI, Syphon, suitable tracking adapters
and native validation. No macOS port or additional phase was implemented.

## Builds and regression tests

| Check | Result |
|---|---|
| Release directory configured from scratch, optimized x64 build, subsequent correction rebuilds | PASS |
| Debug x64 build | PASS |
| Qt-free core Debug build | PASS |
| Full Debug CTest suite | 15/15 PASS |
| Full Release CTest suite | 15/15 PASS |
| Qt-free core CTest | 4/4 PASS |
| Final display/headless changes: four affected tests rerun in each configuration | Debug 4/4, Release 4/4 PASS |
| Native Windows QML demo, 15-second bounded profile and screenshot | PASS |
| Packaged executable with PATH limited to Windows System32 and SDK overrides removed | PASS |

Full-suite logs are preserved in `artifacts/phase6-debug-15-tests.log` and
`artifacts/phase6-release-15-tests.log`; later affected-test logs in
`artifacts/phase6-debug-final-ui-tests.log` and
`artifacts/phase6-release-final-ui-tests.log`. Core log:
`artifacts/phase6-core-4-tests.log`. Debug and Release tests ran sequentially
because application checks use localhost OSCQuery port 5678.

Coverage includes registry/types/validity, monotonic time/events, processors and
source policies, project roundtrip/rejection, independent record/replay while the
UI loop is blocked, pause/seek/speed/loop, interrupted files, invalid output and
device configurations, source restart isolation and shutdown. MIDI loopback was
available: Note/CC/Pitch Bend/Program Change and note-off tests ran, not skipped.
The deliberate isolated crash child produced a 53,451-byte Release minidump;
queued log flush and SIGTERM shutdown request also passed without a modal popup.

## Failure matrix

| Required situation | Phase-6 evidence / outcome |
|---|---|
| Camera unplug/reconnect | Software stop/reconnect of real Q2n-4K; fresh frames return while peer/microphone continue. Missing device-ID injection reports failure. No new physical unplug. |
| Microphone disconnect | Software stop/reconnect of real camera microphone; video/synthetic peer continue. The headset stream is also validated in the combined live run. |
| Audio-device change | Valid project switches to unavailable device ID, error is visible, synthetic peer continues; original project restores successfully. No Windows default-device change. |
| Leap unplug/reconnect | Real stereo IR frames, software stop/reconnect and fresh IR with peer isolation. No new USB unplug or hand gesture. |
| OSC sender disappears | Sender stops; sample age advances beyond 500 ms; stale routing tests invalidate output state. |
| OSC flood / unknown addresses | 4,600 addresses submitted; 4,096 discovery cap, visible overflow, known address and independent peer still work. |
| MIDI disconnect/reconnect | Unavailable input index then restore/all-input reopen, output stays active. Actual virtual WinMM loopback verifies all supported output kinds. |
| Spout receiver appears/disappears | Own receiver starts late, is killed at 8 s and replaced at 10 s; replacement reads real pixels, other receiver continues. |
| Destination crashes/closes | Above forced Spout receiver termination plus UDP receiver close/rebind; independent destinations continue. |
| Network changes | Unavailable local bind address then localhost recovery, with peer isolation. Host network interface is not disabled during remote work. |
| Project references missing hardware | Camera/audio IDs and missing Leap DLLs produce source errors; synthetic data/output keep running. |
| Malformed/old project | Rejected before modifying active routes/source state. Invalid typed source configuration rolls back. |
| Interrupted recording | Complete lines recovered from a torn ending, warning shown; malformed/headerless recording rejected; unwritable recording does not claim success. |
| Shutdown during acquisition | Combined live timed shutdown stops all sources/destinations/media and exits 0; repeated software lifecycle tests pass. |

Evidence: `build-release/phase6-acquisition-live.txt`,
`build-release/phase6-leap-ir.txt`, the CTest logs and combined runs below.
Software tests cannot prove every driver response to a physical USB/power loss;
historical physical evidence is not presented as new phase-6 evidence.

## Simultaneous real-device and transport validation

The final 35-second packaged run uses
`scripts/phase6-live-probe.py --app <Orion-package>/inputhub.exe --isolated --advanced`.
Q2n-4K is explicitly selected at 864×480 JPEG / requested 15 fps; observed about
12.5 Hz. Headset microphone PCM, APC Key 25 input port, GameInput controller,
Orion and legacy tracking are connected concurrently. Leap service frames run
about 111 Hz in this run; semantic hand processing about 75 Hz. Optional FACE
runs about 5 Hz, FLOW values are present; the default run has both disabled.
Raw stereo Leap IR is independently verified as 640×240, one byte/pixel.

| Delivery | Default build run | Packaged Orion + FACE/FLOW |
|---|---:|---:|
| Webcam motion OSC packets received at 9010 | 424 | 424 |
| Interaction focus OSC packets received at 9011 | 1,668 | 1,669 |
| OSC input → route → output packets received | 5,716 | 5,737 |
| Virtual MIDI CC sends | 4,202 | 4,197 |
| Spout Motion pixels read after receiver restart | 378 | 379 |
| Spout Temporal 50ms pixels read | 379 | 379 |

Both Spout textures are 240×133. Both runs exit 0 with `HEADLESS_STOPPED`, zero
rejected samples, source/route drops or route errors, and zero media failures.
Final status shows stopped sources deliberately. The test's focus and MIDI CC
are driven by synthetic input for unattended repeatability; no physical key,
button, blink or Leap gesture is claimed. The phase-4 report retains the earlier
actual Leap pinch → MIDI proof. Legacy tracking here confirms service frames,
not a newly performed historical gesture.

Full evidence in `build-release/phase6-live/` and
`build-release/phase6-packaged-live/`: project/device list, health/log output,
OSCQuery tree, UDP packet counts, receiver reports and process/thread samples.

## Performance

Short reference-machine measurements, not sustained-load guarantees. Process
CPU is CPU-time delta / wall time; divide the one-core percentage by 16 for the
machine's total logical CPU capacity. Live averages use active samples before
shutdown (about seconds 1–33). No package compression/build ran during profiling.

| Workload | One-core CPU | Total CPU equivalent | Peak working set | Threads |
|---|---:|---:|---:|---:|
| Combined live headless, FACE/FLOW off | 38.8% | 2.42% | 425 MiB | 136–139 active |
| Packaged live headless, FACE/FLOW on | 43.1% | 2.70% | 463 MiB | 136–145 active |
| Native UI synthetic demo, 15 seconds | 56.8% | 3.55% | 261 MiB | 22–54 after startup |

Thread counts include Windows multimedia/DirectX pools. Sampled per-thread CPU
times are retained in the JSON reports; counts alone do not imply CPU saturation.
Packaged source-to-analysis latency snapshots: video about 11–13 ms, audio
about 13–16 ms, Leap semantics 3–5 ms, optional face about 18–60 ms including
startup. These are adapter/processing ages, not end-to-end USB latency. Native
UI capture and measurements: `artifacts/phase6-native-ui/`.

Deterministic Release probe (`build-release/phase6-performance.txt`):

| Work unit | CPU ms/unit | Wall ms/unit |
|---|---:|---:|
| ECO video incl. temporal features, flow off/on | 3.39 / 3.52 | 3.46 / 3.50 |
| BALANCED video, flow off/on | 7.55 / 7.29 | 7.51 / 7.33 |
| FULL video, flow off/on | 12.76 / 13.02 | 12.73 / 13.12 |
| Audio 1,024 samples at 48 kHz | 0.047 | 0.057 |
| Optional AI detector, blank 640×480 image | 6.56 | 6.61 |

Video: 120 iterations/setting; audio: 1,000; detector: 50 after warm-up. Small
flow differences are scheduling/timer noise on the fixture. The blank-image
benchmark measures detection, not the cost of landmarks on a present face.

## Release artifacts and deployment

- Standard installer: `artifacts/INPUT-HUB-1.0.0-Setup.exe`, 38,800,295 bytes.
  SHA-256: `B1A22463ADB180AF6B1525DCC2A44443BF8F54BC6CB1F1CE7010F515B2AD10F0`.
- User's local Orion variant: `artifacts/INPUT-HUB-1.0.0-Setup-with-Orion.exe`,
  39,840,189 bytes.
  SHA-256: `595083989595242A769E2A5E42737D2E175340ED246BDB6F4D6B3F9BEA4DEF35`.
- Portable directories: `artifacts/INPUT-HUB-1.0.0-win64-20261002-141343` and
  `artifacts/INPUT-HUB-1.0.0-win64-with-Orion-20261002-185635`.
- Dependency manifests: `artifacts/manifest.json`, `manifest-with-Orion.json`.
  Matching Release PDBs: `artifacts/symbols/`.

Standard-package regression: version, headless demo, QML smoke/screenshot,
unavailable optional Leap, temporary silent installation and installed headless
run all pass with SDK environment removed. Uninstall removes product files,
registry and shortcuts, while retaining a deliberately added personal project.
Evidence: `artifacts/package-test-logs/results.json`. No user installation was
overwritten. The Orion variant uses the same installer recipe, with its extra
DLLs validated by the packaged real-device run.

Qt offscreen and native Windows platforms are included, as are QML imports,
multimedia plugins and app-local Microsoft CRT. Canonical logo artwork/proportions
are preserved. Deployment emitted an optional D3D12 compiler warning; tested
native D3D11, Spout and software/offscreen rendering work. The package uses no
Python or TouchDesigner runtime and installs no drivers or services.

## Limitations, optional dependencies and future work

- Unsigned local installer; no public upload, signature/reputation, clean-VM
  certification, multi-day soak, multi-PC matrix or macOS build is claimed.
  Dependency isolation was tested on this Windows machine, not a fresh OS image.
- Orion service/driver must already be compatible with Leap Motion Controller 1;
  the local variant includes its existing SDK DLLs, not a driver installer.
  The standard package omits Leap libraries and remains usable without them.
  Distribution of the Orion variant needs separate review of legacy SDK terms.
- Physical USB failure, actual controller actions and face/hand gestures were
  not repeated while the user was absent. Network recovery uses bind/receiver
  injection, not a remote-session-disrupting NIC reset. No reboot was necessary.
- FACE/ONNX and FLOW are independently optional/off by default. No guaranteed
  facial recognition accuracy is claimed; geometry tests and model execution
  are distinct from a new live-user gesture test.
- A 50 ms temporal target uses timestamped available frames. At the measured
  camera cadence, one sampled actual delay was 81.314 ms; it cannot synthesize
  an exact 50 ms camera interval. Foreground requires a learned background.
- Recordings contain signals/events, not raw audio/video media; bounded replay
  indexes reside in RAM. Interrupted files cannot quantify the missing tail.
  Unknown adapter IDs in a build are ignored and not preserved when resaved.
- Device model selection is available through saved configuration/IDs, not a
  camera/microphone model picker in the V1 UI. No novice-user study was performed.
- UDP send success is not acknowledgement; local receiver tests prove only the
  measured transport. Queue overflow is visible, not lossless. Spout in Windows
  service sessions is unverified; use a suitable interactive DirectX session.
- Only one instance should use the configured ports, sender names and log file.
  Drivers and multimedia allocation can still introduce scheduling delays.

User/headless/developer/API/format/third-party documentation is linked from
`README.md`. Relevant implementation groups: `src/session`, `src/platform`,
core registry/engine, acquisition/outputs/perception adapters, `src/ui/main.cpp`,
QML display fixes, tests, packaging/probe scripts and CMake.

All specified phase-6 gate capabilities are implemented and passed within this
documented remote test scope. The six-phase specification defines no next phase.
Any further development requires a new explicit user specification.

STOPPED — waiting for explicit authorization to start the next phase.
