# Phase 5 projects and recordings

## Creative workflow

The default window is arranged **Sources → Signals → Routes & Outputs**. Select a
source on the left, click a discovered signal in the middle, then choose an OSC
host/port/address or MIDI CC destination on the right. A signal is a measured
value or timestamped action; a route decides where it goes. Source data is not
changed by a route. The signal inspector shows its live value, validity,
confidence, rate and recent history. “Details” reveals the public path, type,
range and raw value. The advanced monitor remains available from the header.

OSC and MIDI Learn wait for the next updated control from those inputs and
select its discovered public path. OSC addresses are registered dynamically;
there is no fixed list of external controls. A friendly name changes the UI
label. A recognized semantic role (for example `energy`, `focus_x` or
`trigger`) also sets the corresponding interaction policy to follow that
signal. Normalize, invert and smooth also update existing routes for that signal. Range Learn
observes a numeric signal for three seconds and stores its min/max.
The Normalize action measures the recent observed peak and immediately remaps
positive amplitudes from 0…peak to 0…1, or signed amplitudes from −peak…+peak
to −1…+1. Binary/state/event controls retain their declared ranges. The selected
range persists in `signal_settings[].learned_range`; optional `signed` preserves
the signed output choice. Set range and Learn range remain explicit alternatives.

Each public path has independent optional `gain` (0…4, default 1), `curve`
(.25…4, default 1), `gate` (bool, default false), `gate_threshold` (0…1, default
.05) and `smooth` (0…5 seconds, default 0). The ordered pipeline is remap,
clamp, gain, clamp, signed power curve, inversion, smoothing, absolute-amplitude
noise gate and final clamp. A closed noise gate sends a valid zero; it does not
suppress delivery. Gain/curve/gate skip original discrete events, as do temporal
state filters. These settings affect only routes for that public path.

Room calibration learns 20 steady video frames. The learned mean/variance
background is saved in the project, compressed and base64-encoded; the rest of
the project remains readable JSON. The camera must deliver the same analysis
resolution when the project is reopened. Silence calibration observes RMS for
three seconds; its maximum becomes a noise floor applied to new microphone RMS
routes. Leap area calibration observes the selected Leap coordinate for three
seconds; normalize uses that saved range on current and new routes. Calibration changes do
not rewrite original raw samples.

## `.ihub` project, version 1

UTF-8 JSON. Top-level `format` is `input-hub-project`, and `version` is `1`.
The `sources` array records IDs, adapter types, running states and typed
configuration values. `signal_settings` holds aliases, semantic roles,
learned ranges and route shaping choices. `calibration` holds the room
background, microphone noise floor and Leap range. `interaction_policies`
records selection modes, candidate paths/weights and maximum ages. Each
`routes` entry records a source public path, address, enabled state, ordered
processors and an OSC or MIDI output specification. `perception` records
profile, flow/face switches, grid and threshold. Optional `perception.detailed_data`
(boolean, defaults to true) disables grid/blob computation and publication when
false. Existing discovered paths receive one invalidation, not repeated values.
Optional `perception.follow_input` (bool, default true, including older projects)
follows fresh available input frames at their source timestamps. Profiles keep
their work-image resolutions and Leap/Face budgets. When false, the profile's
15/25/30 Hz ceiling additionally limits video analysis without changing acquisition.
`ui` records the selected signal, source filter and detail-panel state, plus
optional `preview_fps` (5, 15 or 30; defaults to 30). Older version-1 projects
remain loadable. Every source/analysis ON/OFF selection is stored in the existing
`sources[].running` field.

Maintenance additions preserve version 1: `ui.selected_only` (bool; absent means
unrestricted legacy behavior), `ui.enabled_data` (array of public paths),
`ui.output_hz` (10/20/30/60, default 30), `ui.previews` (ordered stream names),
`ui.floating_previews` and `ui.preview_geometry` (per-stream x/y/width/height).
Optional `ui.sources_folded` (bool, default false) shows only enabled sources in
the creative list, retaining the full catalogue for Project inputs.
Optional `ui.selected_view` (bool, defaults to `ui.selected_only`) filters the
presentation to `ui.enabled_data` in Creative, Advanced monitor and Monitor out.
It is independent of computation restriction. Unchecking a channel pauses its
existing routes (`routes[].enabled=false`); rechecking enables them. Adding a
route retains its channel. When loading older projects, enabled route channels
join `ui.enabled_data`, preserving their operation and visibility. Disabled
routes remain disabled. The full registry and route catalogue remain available.
New desktop projects use selected-only data and 15 preview FPS. Active routes
and interaction/processor dependencies join the computation demand. `video`
configuration accepts `file_path` and `file_loop`; an empty file path selects the
camera. `leap_orion.infrared` defaults to false. No transient SDK handles are saved.

No device handles, QObject pointers, thread state or socket handles are stored.
Loading a project compares source configuration before changing a running
adapter. This avoids an unnecessary camera restart when the saved settings
already match the active camera. Invalid or unsupported versions are rejected.
The sample [hardware-free project](phase5-demo.ihub) can be opened with
`inputhub --demo --project docs/phase5-demo.ihub`.

## Round 5 project additions

Maintenance round 5 keeps project version 1. `perception.persistence_seconds`
is .05…10 seconds (default .7); `perception.image_flips` maps `camera`,
`leap_ir_a`, `leap_ir_b` to boolean `horizontal` / `vertical` members (absent:
both false). `signal_settings[path].highest_value` stores the completed Auto peak;
its working input range is in `learned_range`. Active peak-capture sequences are
transient and cancelled on project replacement, never serialized.
The learned peak must be finite and 1e-12…1e12. Empty / all-zero / invalid capture
keeps the previous range. Auto tracks every accepted numeric sample, separately
from the recording tap and UI observation. Signed amplitudes use symmetric input
ranges while retaining any explicit output-range choice.

IR analysis paths use `/ih/v1/source/leap/orion/infrared/a/` and `/b/`;
event paths use `/ih/v1/event/leap/orion/infrared/a/` and `/b/`.
Source IDs are `leap_ir_a_analysis` and `leap_ir_b_analysis`. Additional preview
names are `leap_ir_a`, `leap_ir_b` and their `_motion`, `_persistence`, `_grid`
variants. Optional `leap_orion.infrared` is the persisted permission; transient
image demand follows selected IR data/routes/previews and is not serialized.
`video.file_path` also accepts a bounded Qt-readable still image. It remains one
RAW frame with its original load timestamp, no playback transport or invented
capture frequency; flips and changed analysis demand may reanalyze that image.

## `.ihrec` recording, version 1

UTF-8 JSON Lines, one object per line:

1. `{"kind":"input-hub-recording","version":1,"clock":"monotonic-nanoseconds-relative"}`
2. One `signal` descriptor before the first sample of each recorded path.
3. `sample` objects with `path`, `time_ns` (decimal string), typed `value`,
   optional typed `raw`, `valid` and `confidence`. Disconnect invalidations
   are included. Event samples retain their original source time in the file.
4. An `end` object with the count of samples dropped by the bounded recording
   tap. Zero means every accepted sample was stored.

Recording uses a 65,536-entry nonblocking tap after registry validation; the
writer runs on a separate thread. Recording cannot delay source acquisition.
The file can be inspected line by line and does not require Python or
TouchDesigner. Loading a recording registers any missing descriptors. Play
stops live sources in software, then publishes through the engine channel on
the **same public paths**. Source times are mapped to the current process
monotonic clock while preserving the recorded relative timing; the original
nanoseconds remain in the file. Pause, seek, speed (0.25×–4×) and loop reset
the replay clock. Routes and interaction policies observe replay as they do
live data. On stop, replayed source values become invalid; users can restart
individual live sources from the Sources column.
Seek while paused restores continuous/state values through the replay worker
without reconstructing discrete events. Stop rewinds to position zero. When a
video file is the selected transport, the same controls act on its native player:
pause/resume, stop/rewind, seek, 0.25×–4× (including 3×), and loop. Media presentation
time remains separate from the common monotonic acquisition time.

Continuous routes keep the last delivered value across invalid/stale inputs,
with a maximum 1 Hz reminder using the original source timestamp. Registry
validity, RAW and time are not changed by the hold. Discrete events are never
held or repeated. Monitor out observes actual delivered output, with fixed
0…1/−1…1 plots and an explicit HELD state. This state is transient, not saved.

Phase 6 limits loaded projects to 16 MiB, recordings to 256 MiB / one million
samples and each JSON line to 1 MiB. Oversized or unsupported files are rejected
before playback. Recordings still index in memory; long captures should be split.
Complete lines from an interrupted recording are recoverable. An absent end
record or torn final line produces an explicit unknown-loss warning; a malformed
middle record is rejected. Disk-write failures are surfaced on stopping recording.
The independent replay worker advances even when the UI is busy. Stored
Interaction-level samples are retained in the file but recalculated from the
current interaction policies during playback.

Projects validate routes, adapter settings, calibration and policies before
applying them. QSaveFile provides atomic replacement. Known absent physical
devices stay visible in source health and retry. Source IDs belonging to an
adapter that this build does not contain are ignored; their routes stay inactive
without invented zero values. Re-saving on that build omits unsupported adapters.

## Hardware-free start

`inputhub --demo` starts only the two synthetic sources. Camera, microphone,
Leap, gamepad, MIDI and Spout acquisition are not started. A synthetic sine
signal and OSC localhost:9010 route are ready. The in-app “Synthetic demo”
button switches to the same software-only mode. Try selecting a sine or pulse,
watching its history, then adding an OSC route. To use a webcam, start it in
the Sources column, move in view, select motion energy, and route that signal.
The Q2n-4K may need its own power/webcam-mode action after a physical
disconnection; the app never requires unplugging it for calibration or replay.
