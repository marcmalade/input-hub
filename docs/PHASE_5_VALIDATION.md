# Phase 5 validation — creative workspace, projects and replay

Status: **complete**, 2026-09-29. The explicitly authorized phase 5 ends here;
phase 6 has not been started.

## What was delivered

- The default dark, grayscale Qt/QML window guides **Sources → Signals → Routes
  & Outputs**. Source cards show connection, measured Hz and drops; the signal
  inspector explains a selected value and shows its live history, validity,
  confidence, raw value and optional technical details. The monitor adds CPU,
  OSC send rate, event badges and nine data/media previews. The prior detailed
  diagnostic remains available through **Advanced Monitor**. A real Windows
  capture of the synthetic demo is [phase5-creative-ui.png](phase5-creative-ui.png).
- Incoming OSC addresses and MIDI controls can be selected with Learn. Users can
  rename signals, learn numeric ranges, normalize, invert and smooth new routes,
  assign recognized interaction roles, and create/remove OSC or MIDI CC routes.
  Camera background, microphone silence, Leap interaction area and generic
  range calibration are available in the inspector.
- Versioned, inspectable `.ihub` projects persist source settings, calibration,
  interaction policies, ordered route processors and outputs, perception
  settings and UI state. Versioned `.ihrec` recordings contain typed values,
  optional raw values, timestamped events and capture-drop accounting. A bounded
  registry tap records without blocking acquisition. Replay uses the same public
  signal paths and supports play, pause, seek, speed and loop.
- `--demo` and [phase5-demo.ihub](phase5-demo.ihub) provide an immediate
  hardware-free experience. [PHASE_5_FORMATS.md](PHASE_5_FORMATS.md) explains
  the user workflow and both file formats. The screen and README provide a
  short path from choosing a source through inspecting motion to routing OSC.

## Verification

| Check | Result |
| --- | --- |
| Windows x64 Debug build | PASS |
| Windows x64 Release build | PASS |
| Debug CTest | **12/12 PASS** |
| Release CTest | **12/12 PASS** |
| Qt-free core Debug build and CTest | **PASS, 4/4** |
| Native Windows Release QML lifecycle and captured demo UI | **PASS** |
| Synthetic workflow: OSC/MIDI Learn, role mapping, saved processors and output, record/replay controls | **PASS** |
| Project-backed hardware-free demo startup | **PASS** |
| Background calibration serialization/restore and recording tap disconnect invalidation | **PASS** |

The integration workflow creates a temporary project and recording inside the
build directory, runs synthetic sources, validates saved samples and event
paths, reloads the project, and exercises replay controls. It also checks
restored route processors and destination details. The native capture verifies
the actual Qt window layout and monochrome palette; it is not a user study.
Core-only testing verifies that non-UI components remain usable without Qt.

The first final CTest attempt failed because this execution session denied the
test process writes to its temporary files. Moving those test files to the
build directory and running the suite with the required file access produced
the passing results above. Concurrent Debug and Release CTest runs can also
contend for the fixed local OSCQuery port; run the configurations separately.

## Scope and known limits

- Phase-5 features were exercised with synthetic input and a real desktop UI.
  The Q2n-4K, Leap, microphone, MIDI and Spout were physically verified in the
  previous phase; no new unplug/replug or reboot was requested here. The
  simultaneous live-output evidence remains in
  [PHASE_4_VALIDATION.md](PHASE_4_VALIDATION.md). A novice operator has not yet
  performed a separate usability study.
- A loaded recording is currently indexed in memory. Very long recordings
  therefore require memory proportional to their sample count. The file keeps
  the original monotonic source times; playback remaps them to the current
  process clock while retaining their relative timing.
- Background calibration restoration requires the same video analysis
  resolution. If the background-learning sequence has not finished when a
  project is saved, the project retains the request and relearns after opening.
- OSC send rate counts local sends; UDP cannot confirm reception at the remote
  application. An unavailable physical destination remains visible through
  route health rather than being treated as a confirmed receiver.
- Recording capture loss is explicitly counted in the `.ihrec` end record.
  The bounded tap preserves acquisition responsiveness under storage pressure.

The user's hardware constraints remain in force: avoid routine PC restarts and
USB unplugging; after a Q2n-4K physical disconnection, the user must turn it on
and select webcam mode manually. No phase-6 work was performed.
