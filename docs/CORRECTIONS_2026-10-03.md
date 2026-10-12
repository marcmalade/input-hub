# INPUT HUB — corrections requested on 2026-10-03

The user explicitly authorized four corrections to the completed project: input
menu scrolling, source/analysis selection and data limits for each project,
input menu ordering and replacement with the attached Seventh Moon Labs logo.
This is maintenance within that request; no new development phase was started.

## Findings and implemented behavior

The supplied 19-second, 1920×1080, 30 fps ScreenWatcher video was inspected using
a contact sheet of its sequence. The lists were backed by replacement
`QVariantList` snapshots at 20 Hz. QML recreated delegates and reset scrolling.
`LiveRows` now updates keyed source/signal/route/policy rows in place with
`dataChanged`. Discovery, filtering and sorting insert/remove/move only the
affected rows. Creative search no longer assigns a new JavaScript array on each
tick. The inspector retains the full diagnostic snapshot. Source controls use
stable IDs; advanced reconnect uses the original adapter index after sorting.

Fresh desktop startup opens **Project inputs** with every input and analysis
off. The panel and source-column ON/OFF controls are accessible throughout a
project. **All off** stops sources in software. Audio, video, face and Leap
analyses are individually selectable. Enable an input and its analysis; FACE
also needs its optional face switch. Existing projects restore their own saved
`sources[].running` choices. `--demo` and the demo button still work; `--live`
retains explicit all-source diagnostic startup. The installer shortcut uses
the chooser. The diagnostic smoke helper explicitly selects the synthetic demo.

The panel exposes ECO/BALANCED/FULL processing limits (160×90/15 Hz,
240×135/25 Hz, 320×180/30 Hz). **Essential** skips spatial-grid accumulation,
grid previews and connected-component/blob tracking and publication. Previously
discovered grid/blob paths become invalid once; other measured features and
timestamped events continue. **Full** restores grid/blobs. Original raw camera
and audio data remain separate. FLOW and FACE are optional. These settings and
every source/analysis selection are saved with the project.

Previews previously polled at 5 Hz. They now offer 5/15/30 FPS, default 30,
saved as `ui.preview_fps`. Preview requests use small images and asynchronous
loading; inactive preview sources do not request images. Acquisition and
analysis retain their independent clocks. A 30 FPS preview setting cannot
increase the number of frames actually delivered by a camera.

Source menus now order Audio in/analysis, Video analysis, Camera in/optional
face, MIDI/CC and OSC, Leap Motion/legacy gestures/analysis, Gamepad and test
generators. Advanced signal-family buttons follow the same priority.

`C:/SEVENTH_MOON_BUSINESS/01_BRAND/Logo.png` replaces the project logo without
editing the supplied image. Branding renders the original colors and preserves
aspect ratio. Project rules record this explicit replacement; the global brand
reference is untouched. Source and both packaged PNGs have SHA-256
`D2053BFDDE4944B8424019826D851E2E600683E03CDAF1378965E67299EBB7EA`.

## Verification

| Check | Result |
|---|---|
| Windows optimized Release build | PASS |
| Windows Debug build | PASS |
| Qt-free core/analysis Debug build | PASS |
| Full Release CTest | 17/17 PASS, 29.24 s |
| Full Debug CTest | 17/17 PASS, 40.73 s |
| Qt-free CTest | 4/4 PASS |
| Actual creative UI offscreen regression | PASS: input chooser visible, all sources initially off, source/signal scroll remains at 140 px during live updates |
| Keyed model regression | PASS: 60 live updates retain delegate identity and scroll; discovery/filter/reorder do not reset model |
| Requested source order and adapter targeting | PASS |
| Project budget/source selection roundtrip | PASS; existing v1 files load with defaults; invalid preview budget rejected without changing session |
| Essential/full data transitions | PASS: prior grid paths invalidate once and stop updating; motion continues; grid restores when enabled |
| Native Windows rendering | PASS: chooser, workspace and camera screenshots inspected |
| Standard portable package without SDK paths | PASS: corrected chooser/scroll and synthetic lifecycle |
| Local Orion portable package without SDK paths | PASS: corrected chooser/scroll and synthetic lifecycle |

The project format remains version 1. Optional `perception.detailed_data`
defaults to true and `ui.preview_fps` defaults to 30 when absent. No new raw
signal schema or processing destination was introduced.

Native short observations on the Ryzen 7 6800H, 16 logical processors:

| Workload | CPU, total logical capacity | Peak process RAM |
|---|---:|---:|
| Previous packaged synthetic UI, ~15 s | 3.81% | 274 MiB |
| Corrected Release synthetic UI, ~15 s | 0.50% | 251 MiB |
| Corrected native camera + video analysis, ECO/Essential, ~15 s | 1.79% | 623 MiB |

CPU comparison is an observation of the same hardware-free demo, not a general
FPS guarantee. Camera-only validation used the default available camera with
the existing 864×480/15 FPS configuration, no other acquisition sources active.
Camera and video-analysis health measured ~12.54 Hz, zero dropped frames and
zero rejected samples; motion/temporal signals were valid. The real temporal
reference available in the screenshot was ~79 ms, not an invented exact 50 ms.
The camera's actual rate remains below the configured 15 FPS; this correction
does not claim to change device/backend throughput. Raw camera buffers and
native GUI/GPU services still contribute memory cost.

No reboot, physical USB action, driver change or performed-gesture request was
used. Source transitions, failure tests and scrolling fixtures use software or
synthetic evidence. No long-duration soak or fresh-PC certification was added.
Installers remain local and unsigned. The rebuilt packages were tested as
portable applications; no installed application outside the workspace was
replaced automatically.

## Delivery and changed files

- Standard portable: `artifacts/INPUT-HUB-1.0.0-win64-20261003-074107/inputhub.exe`.
- Local Orion portable: `artifacts/INPUT-HUB-1.0.0-win64-with-Orion-20261003-074251/inputhub.exe`.
- Standard installer: `artifacts/INPUT-HUB-1.0.0-Setup.exe`, SHA-256
  `BC4B7AB2EDBD67494BB3FEF061CE9F978A3B63219860792A5FC0D0AA5E9B2C9E`.
- Local Orion installer: `artifacts/INPUT-HUB-1.0.0-Setup-with-Orion.exe`, SHA-256
  `939621FA9A8EB067D29A868CDD6602BBC8DBC37A40EB9379DF6A0DC8FE499CBB`.
- Logs, test reports, screenshots, native profiles and camera-only fixture:
  `artifacts/corrections-2026-10-03/`.

Changed source files: `CMakeLists.txt`; `include/inputhub/ui/live_rows.hpp`,
`diagnostics.hpp`, `include/inputhub/session/controller.hpp`,
`include/inputhub/analysis/perception.hpp`, `video.hpp`; `src/ui/live_rows.cpp`,
`diagnostics.cpp`, `main.cpp`; `src/session/controller.cpp`,
`project_validation.cpp`; `src/analysis/perception.cpp`, `video.cpp`;
`qml/Creative.qml`, `Main.qml`; `tests/ui_model_tests.cpp`, `session_tests.cpp`,
`perception_tests.cpp`; `scripts/corrections-ui-profile.py`,
`inputhub-installer.nsi`, `run-diagnostics.ps1`; project logo, `AGENTS.md`,
`README.md`, `PROJECT_STATUS.md`, `docs/ARCHITECTURE.md`, `USER_GUIDE.md`,
`DEVELOPMENT.md`, `PHASE_5_FORMATS.md` and this report.

Next phase: none defined. Further changes require a new explicit request.

STOPPED — waiting for explicit authorization to start the next phase.
