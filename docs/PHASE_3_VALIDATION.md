# Phase 3 validation — 2026-09-28

Authorized scope: **phase 3 only**, resumed after interrupted credit availability.
Phase 4 has not been started or scaffolded.

## Implemented

- Qt-independent C++20 video analysis: scene and moving-region color, motion,
  timestamp-based 16/33/50/100/250 ms comparisons, actual delays/confidence,
  persistence, signed light changes and onset events, temporal ratios/statistics,
  configurable grids, eight geometric blob slots, learned background/foreground,
  empirical periodicity and optional sparse optical flow.
- PCM analysis: RMS/peak/energy, FFT bands, centroid, rolloff, flux, flatness,
  tonality/noisiness, crest, brightness/warmth/fullness, silence/activity and
  timestamped onset events. Contiguous sample time tolerates delivery jitter.
- Symmetrical indexed Leap A/B semantics, normalized positions with retained raw
  millimeters, derivatives, dwell, hand configurations and discrete gestures,
  plus two-hand distance, midpoint, expansion/convergence, symmetry, clap/cross.
- Optional CPU face detector, 66 landmarks, head/eye/mouth geometry and events.
  It is disabled by default and reports missing dependencies independently.
- ECO/BALANCED/FULL budgets, four independent analysis workers, stale-data
  invalidation, bounded pending audio windows and previews, explicit queue drops
  and source-specific rejection diagnostics.
- Monochrome diagnostic with eight previews and values, validity, confidence,
  observed frequency, age and bounded native-rendered signal histories.
- Corrections discovered during simultaneous live validation: resting GameInput
  readings predating process start, IR metadata with older service time, and
  audio callback jitter. Native data/timestamps remain separately available.

## Builds and automated checks

Toolchain: MSVC 19.50, Visual Studio 18 2026 generator, CMake 4.3.3, Qt 6.8.3,
Windows x64. Debug and optimized Release applications built successfully. Core
and deterministic analysis also built with `INPUTHUB_BUILD_UI=OFF`.

| Check | Result |
|---|---|
| Release CTest suite | 6/6 PASS |
| Debug CTest suite | 6/6 PASS |
| Core-only Debug CTest | 3/3 PASS |
| Deterministic analysis | 5 groups PASS: video, periodicity/flow, audio, Leap, face geometry |
| Asynchronous perception integration | PASS: concurrent publication, profile/grid changes, invalidation of retired cells, stale input, peer isolation, restart, shutdown |
| Optional ONNX CPU test | PASS: local models load, blank frame reports no face, missing models report an exception |
| Existing acquisition regression | PASS; OSC test now waits for actual published data rather than descriptor registration |
| QML lifecycle | PASS with software rendering and optional face disabled |

Deterministic tests include known motion positions, 50 ms source times,
background learning and foreground change, decay, 8×4 grids, approximate
periodicity, translated texture flow, sine RMS/centroid, noise/silence,
audio onset and delivery jitter, indexed schema symmetry, pinch hysteresis,
pair clap, missing hands, dwell, and synthetic blink/mouth geometry.

## Live CPU measurements

Actual computer: **AMD Ryzen 7 6800H, 8 cores / 16 logical processors, integrated
AMD Radeon Graphics**. No dedicated GPU was enumerated. The three final runs
forced `QT_QUICK_BACKEND=software`; inference uses ONNX CPU only.

Each profile ran for 15 seconds with camera, microphone, synthetic peers,
MIDI ports, GameInput, Orion tracking, legacy gestures, video/audio/Leap analysis
and optional face geometry enabled. CPU is the process user+kernel time delta
divided by wall duration, from Windows GetProcessTimes. It includes startup,
UI, acquisition and analysis, not other processes. The last column divides
one-core-equivalent usage by the 16 logical processors; this is an approximate
whole-machine comparison, not an independent Windows Task Manager reading.

| Profile | CPU equivalent to one logical core | Approx. total CPU capacity | Video analysis | Audio analysis | Face analysis |
|---|---:|---:|---:|---:|---:|
| ECO | 70.2% | 4.4% | 14.3 Hz | 93.75 Hz | 2.1 Hz |
| BALANCED | 93.8% | 5.9% | 25.0 Hz | 93.75 Hz | 5.0 Hz |
| FULL | 111.1% | 6.9% | 24.9 Hz | 93.75 Hz | 10.7 Hz |

Rates shown are the last measured windows, not precision long-term averages.
The camera delivered about 25 Hz in all three profiles; FULL cannot invent
30 Hz from that input. Leap acquisition remained around 107–115 Hz, GameInput
around 59 Hz and the synthetic reference around 120 Hz. Analysis received about
50/75/100 Leap frames per second, subject to source cadence and scheduler jitter.
All three final runs: **0 rejected samples, 0 reported source/queue drops**.
MIDI and OSC listeners were available but no external flood/load generator was
used during the CPU runs.

Deterministic video-only benchmark, 120 synthetic frames per profile (flow off):

| Size | CPU ms/frame | Projected single-core cost at profile target |
|---|---:|---:|
| 160×90 | 2.99 | 4.5% |
| 240×135 | 6.51 | 16.3% |
| 320×180 | 11.07 | 33.2% |

These measurements are local acceptance evidence, not guarantees on all machines
or scenes. Optical flow costs extra and is off by default.

## Visual and hardware evidence

Inspected captures show a live Q2n-4K frame, moving-region/persistence/foreground
masks, grayscale grid energy, FFT preview, indexed Leap hand drawing, detected
facial landmarks, measured rates/confidence and changing short histories.
The canonical logo file remains byte-identical to the supplied asset (SHA-256
`5EDE8939055333F601C95801097383CCCB33AA2999E838B858D8049CA817DFD3`).
Its grayscale display is rendered in memory and does not modify the original.

Local artifacts (not source-controlled):

- `artifacts/phase3/profile-0.txt`, `profile-1.txt`, `profile-2.txt`: final CPU-only live logs.
- `artifacts/phase3/profile-0.png`, `profile-1.png`, `profile-2.png`: profile captures.
- `artifacts/phase3/diagnostic-final.png`: live motion/hand/face illustration from
  the earlier run before the final audio clock correction; its rejection counter
  is historical and is superseded by the three final zero-rejection logs.
- `artifacts/phase3/analysis-benchmark.txt`: deterministic cost measurements.
- `artifacts/phase3/final-software.png`: final software-rendered application capture.

## Limits and acceptance boundary

- The 50 ms comparison is a target. At this camera's 25 Hz, the selected frame
  is usually about 40 ms earlier; actual delay and reduced confidence are visible.
- Background calibration is session-local and resets with analysis configuration.
  A fixed camera and stable learning interval are needed.
- Periodicity, optical flow, clap, scribble and face geometry are empirical.
  Face yaw/pitch are 2D ratios, not calibrated 3D angles; brief blinks can be
  missed at low rates. There is no identity or emotion inference.
- New event algorithms have deterministic fixture coverage. This phase does
  not claim that every gesture was manually performed on the hardware. Live
  acquisition/analysis and optional landmark inference were observed; physical
  unplug/replug evidence from phase 2 remains in its separate report. Phase-3
  stale/disconnected input handling is exercised by integration tests.
- Face dependencies/models are optional local development downloads with pinned
  hashes, documented in `PERCEPTION.md`. No Python or TouchDesigner runtime is
  required. This is not the later installer/release packaging phase.
- The UI remains a diagnostic. Interaction, routing, OSC/MIDI outputs, Spout,
  project persistence and record/replay are not implemented here.

## Files changed

- Added `include/inputhub/analysis/{types,video,audio,leap,face,face_inference,perception}.hpp`
  and `src/analysis/{video,audio,leap,face,face_inference,perception}.cpp`.
- Added `tests/analysis_tests.cpp`, `tests/perception_tests.cpp`;
  adjusted `tests/acquisition_tests.cpp` for asynchronous OSC delivery.
- Updated `CMakeLists.txt`, `include/inputhub/ui/diagnostics.hpp`,
  `src/ui/{diagnostics,main}.cpp`, `qml/Main.qml`.
- Updated core channel rejection accounting and source adapters for historical
  video selection, PCM sample-time estimates, GameInput and IR metadata timing.
- Added model-fetch script, perception/validation documentation and third-party
  license notices; updated README, architecture, public API and project status.

Next phase: **Phase 4 — Universal Interaction Engine, modulation, routing and outputs**.

STOPPED — waiting for explicit authorization to start the next phase.
