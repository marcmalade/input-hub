# INPUT HUB architecture — phases 1–6

## Implemented boundaries

| Module | Responsibility |
|---|---|
| inputhub-core | Values, descriptors, steady clock, registry, SPSC queues, dispatcher, events |
| inputhub-sources | Source interface, lifecycle/status, synthetic, OSC/MIDI parsing, Windows multiport MIDI and GameInput workers |
| inputhub-acquisition-qt | Qt camera, audio, UDP OSC workers and bounded raw/temporal histories |
| inputhub-leap-orion | Optional Windows Orion 3.2.1/LeapC adapter; isolated from core |
| inputhub-leap-legacy | Optional Orion 3.2.1 Leap.dll gesture recognizer; independent of LeapC tracking |
| inputhub-ui | Borrowed read-only snapshots and explicit lifecycle commands for QML |
| inputhub-analysis | Qt-free deterministic temporal video, spectrum, indexed-hand and face-landmark geometry |
| inputhub-perception | Independent worker scheduling, dynamic descriptor publication, immutable previews, optional CPU ONNX inference |
| inputhub-interaction / inputhub-routing | Qt-free policies, event processing, modulation and routing |
| inputhub-output-* | Independent OSC, MIDI and Spout adapters |
| inputhub-session | QtCore project/configuration service, asynchronous recorder/replay; no QtQuick dependency |
| inputhub-platform | Console stop requests, CPU/RAM readings, queued logs and native crash diagnostics |

The application composition root owns the engine and source objects. It constructs
them before QML and stops producers before stopping/draining the engine. The UI
adapter borrows references; destroying a view does not create or own acquisition.
Core and common sources compile without Qt, QML, OpenCV, ONNX or any device SDK.
Qt Multimedia/Network and the optional Leap SDK are confined to their adapters.

The recorder/replay service lives in `inputhub-session`; it has separate workers
without creating a second copy of application state for headless execution.

## Data flow and ownership

```text
Synthetic A (120 Hz) ── bounded SPSC channel A ──┐
                                              ├─ dispatcher ─ registry ─ QML snapshot (20 Hz)
Synthetic B (30 Hz)  ── bounded SPSC channel B ──┘                └ event journal + cursors
```

One worker produces each channel; the dispatcher is its sole consumer. Channel
 storage is allocated before acquisition. Samples use a small typed variant;
OSC text/blob values use shared immutable strings. Producers do not acquire registry/UI locks, invoke
observers, log or write files. They sleep on independent interruptible schedules.

The dispatcher drains at most 2048 samples per channel per pass for fairness.
Registry discovery, publish and observation use a mutex. The UI can briefly delay
the dispatcher, but never the producer. A producer encountering a full queue
returns immediately and increments a visible drop counter. This is soft real-time
behavior, not a hard real-time OS guarantee. The scheduling-overrun counter reports
missed worker deadlines; rates are measured, not assumed from configuration.

Channels must be attached while the engine is stopped. Registration of new signal
paths remains thread-safe during operation. Handles are stable for the registry
lifetime; phase 1 does not unregister individual paths. Lifecycle calls are
serialized per source. Configure requires stopped state; start/stop are idempotent;
reconnect stops and starts the same source and handles. Destroying a running source
interrupts its wait and joins its worker.

## Signal contract

Each registered descriptor includes canonical path, friendly name, source id, type,
data level, units, optional physical/normalized ranges and metadata. Samples include
typed value, independent optional raw value, process-local monotonic nanoseconds,
validity and confidence. Snapshots calculate age from the original sample time.
Before the first update, `updates == 0`, `valid == false`, and age is zero/unknown.

Zero is a valid value. Disconnect marks values invalid and confidence zero while
preserving last acquired values, raw samples and timestamps. New samples after
reconnect restore validity. A stopped source's records are invalidated by the
dispatcher after its queue is drained. This becomes visible on a subsequent UI
refresh; disconnect is not a synchronous UI snapshot transaction.

Descriptors reject duplicate/malformed paths and invalid ranges. Publication
rejects wrong types, non-finite values, invalid confidence, future/negative times
and stale continuous updates. Ranges describe data; the registry never clamps or
normalizes samples. Raw data is never overwritten by derived data. The registry
holds the latest raw/value pair, not unlimited historical sensor data; recording
is provided by the separate session recording service.

## Events and bounded retention

Events have a journal sequence, signal handle, original timestamp and payload.
Delayed or same-timestamp events are retained individually; latest-state projection
never moves backward in time. Disconnect does not mutate journal entries.
Independent readers use `events_since(cursor)`, so UI reads cannot consume another
reader's events. The default journal retains 4096 events; lagging readers receive
an explicit missed count. Channel overflow can drop both samples and events and
is counted. This foundation does not promise lossless delivery under overload.

## Synthetic source

Each instance registers sine, triangle, saw, sample-and-hold random, white noise,
pulse, XY circle, fake presence and discrete trigger. Normalized values use 0..1;
signed oscillator/XY raw values remain separately accessible. Random changes four
times per oscillator cycle, noise each sample, pulse is high for 20% of a cycle,
presence is true for three cycles out of four, and trigger fires on observed cycle
crossings. If the OS skips multiple cycles, one observed trigger is emitted;
missed historical triggers are not invented. Seeds make random sequences
repeatable by sample index; real scheduler timing is not deterministic.

Source status exposes id, family, connection, health, measured update rate, last
update, age, errors, drops and overruns. Synthetic latency is unknown (`nullopt`),
not falsely reported as zero. Each source is independently configured and clocked.
The generic source interface accepts typed key/value configuration; each adapter
validates its own options. The synthetic adapter accepts `update_hz` and
`frequency_hz` as doubles and `seed` as an integer. Missing options use defaults;
unknown keys or wrong types are rejected. A typed `SyntheticConfig` convenience
overload keeps oscillator-specific fields out of the generic interface.

## Phase 2 acquisition

Camera, microphone and UDP OSC each run on a dedicated Qt worker thread. Windows
MIDI opens all discoverable WinMM input ports, each with a bounded SPSC callback
queue, and rescans after disconnect. GameInput enumerates connected controllers
and polls their native readings on its own worker. Orion polls LeapC on its own
worker for hands and raw stereo IR image requests; a separate legacy Leap.dll
worker recognizes the four original gesture families. Each worker publishes to its own bounded
channel on the common steady clock; the dispatcher owns registry writes. The
camera callback converts frames for a bounded 64-frame/96 MiB timestamped history
and a read-only preview. `nearest(target)` and `shifted(now, offset)` choose a
frame by its timestamp, not by FPS or index. Camera capture resolution is kept
distinct from the reserved analysis-resolution setting.

Leap IR requests allow one outstanding image, copy both unmodified views and
distortion grids, and retain the most recent 16 pairs. Legacy gestures retain
1024 native records including service time, state and type-specific parameters.
The diagnostic QML is a monochrome view of acquisition and perception. Algorithms
run independently of QML. Interaction and destinations were added in phase 4.

Microphone PCM is retained in 64 fixed 8192-byte slots with sequence cursors and
explicit missed counts; per-channel peak levels are derived without replacing
the raw bytes. OSC retains up to 64 original datagrams and dynamically registers
each address/argument/type. The OSC Learn catalog exposes addresses, type tags,
registered paths, last-seen time and count. MIDI preserves the original WinMM
short word alongside normalized controls and timestamped note/program events.
Orion keeps a deep copy of up to two native hands, including digit/bone data, and
publishes matching indexed HAND A/B schemas. Slot names do not imply anatomical
handedness. The installed LeapC interface contains no legacy gesture event, so
this adapter cannot expose original legacy gestures from that API.

All adapters report running/connected separately, measured update rate, age,
error, drops and latency when measurable. Missing devices retry; one source's
absence never gates another. Stopping a source invalidates its registry samples
after its channel drains. Bounded histories evict old entries; a reader's cursor
reports these as missed history, while actual producer contention is a source
drop. This is soft real time and camera conversion/audio level calculation still
cost CPU on their respective workers.

## Platform scope

Core and common source code use standard C++20. Windows device code is isolated
in WinMM and Orion adapters. There is no TouchDesigner or Python runtime
dependency. Optional face inference is
isolated in the perception adapter and dynamically loads the ONNX CPU runtime.

## Phase 3 analysis

Video, audio, Leap and optional face workers each own an analyzer and a channel.
They consume copied raw snapshots, never altering acquisition buffers. Video
references are selected by timestamp strictly before the current frame. Audio
follows contiguous sample time across callback jitter; a bounded 256-window queue
holds any slightly future estimated windows until the common clock reaches them.
Reported raw-history gaps reset FFT state. Original receipt timestamps and bytes
remain available alongside estimated first-sample times.

UI controls write atomic profile/configuration requests. Only the owning worker
mutates analysis state. Published feature sets are dynamically registered; retired
grid cells are explicitly invalidated. Freshness deadlines invalidate camera/face
after 500 ms and Leap after 300 ms. Immutable image snapshots decouple previews
from computation. Analysis queues expose overflow; engine rejection counters can
also be inspected per source. Profiles change analysis only.

`docs/PERCEPTION.md` describes profile budgets, geometry thresholds, model
dependencies and empirical limits. The five deterministic analysis test families
compile and run without Qt. Separate integration tests exercise worker isolation,
profiles, grid changes, stale data, restart, missing models and shutdown.

Qt integration follows the official [CMake QML application guide](https://doc.qt.io/qt-6/cmake-build-qml-application.html)
and [qt_add_qml_module API](https://doc.qt.io/qt-6.8/qt-add-qml-module.html).

## Phase 4 interaction, routes and outputs

`inputhub-interaction` and `inputhub-routing` are C++20 libraries without Qt.
Their workers read dynamic registry snapshots and the timestamped event journal
on their own clock. Interaction policies are ordered candidate lists; selection
can switch between source order, recency, confidence, extrema and blends. Each
interaction result has validity, confidence and selected source paths. The
interaction worker publishes the 22 public Interaction-level signals through
its own bounded channel. Sensor paths remain configurable strings, so new OSC,
MIDI and future source paths do not require an enum update.

The routing worker owns a separate processor pipeline and monitor for each
route. It never calls a network, MIDI or media API directly. Destination enqueue
is bounded and nonblocking; OSC and MIDI each have independent workers. A full
or stopped destination increments the affected route's drop count while other
routes continue. Events retain source time and are not smoothed. This is soft
real time: registry snapshots and route configuration locks can still introduce
small delays, while acquisition threads do not wait for any destination.

The Qt OSC adapter emits double-precision UDP messages to multiple destinations
and exposes a local OSCQuery HTTP tree from live descriptors. The WinMM MIDI
adapter converts only at its output boundary and sends note-off for generated
notes. The Spout DirectX 11 adapter is in the separate MEDIA domain, with one
worker and device per named image sender; it reads immutable perception images
and native camera frames without pausing acquisition. The media interface is
kept separate so a future Syphon adapter need not alter DATA routes. Session
JSON config and template generation construct ordinary policies/routes before
workers start. Project persistence is owned by the session service.

## Phase 5 creative editor and persistence

The creative Qt/QML adapter presents Sources → Signals → Routes & Outputs.
Routes may now be added or removed under the routing worker's configuration
mutex after startup. Processing remains downstream of the registry; aliases,
learned ranges and semantic-role choices never mutate original source samples.
Recognized semantic roles update the interaction policy for that public role.

The registry has a bounded, nonblocking recording tap. It sees every accepted
sample and a single invalidation on disconnect, then a separate writer emits
versioned JSON Lines. A full tap increments a visible lost-sample counter
without delaying acquisition. Replay uses a pre-attached engine channel and
the recorded public paths; physical sources are stopped in software first.
Replay remaps the preserved relative source times to the current monotonic
clock, so routing and interaction consume it like live data. Project JSON
stores adapter configuration, calibration, policies, processors and outputs
as values, never transient handles. See [phase 5 formats](PHASE_5_FORMATS.md).

## Phase 6 audit and hardening

`SessionController` owns the common project/record/replay workflow. The desktop
passes an observation callback; headless supplies no diagnostic/QML model and
initializes Qt's offscreen platform for multimedia/image annotation without
creating a QML engine or window. Replay has a dedicated worker rather than a UI timer.
Source invalidation runs once per disconnect, so stopped live adapters cannot
invalidate replayed samples repeatedly. A serialized engine drain provides the
handover barrier. Interaction-level records are retained on disk but replay
recomputes them from current policies instead of publishing two competing writers.

Projects validate before mutation and use QSaveFile atomic replacement. Input
limits prevent unbounded registry, OSC discovery, project and recording growth.
Recorder disk failures are reported; complete lines from interrupted files can
be recovered with an explicit unknown-loss warning. OSCQuery buffers fragmented
requests, limits size/connections/time, and closes sockets on stop. MIDI output
retries missing ports, bounds outstanding note-offs and avoids holding its status
mutex during driver close/reset. GameInput is optional at dynamic-load time.

Acquisition owns its worker and bounded channel/history; inference, file I/O,
logging and media transfer use separate workers. Queue capacity and lost-sample
counters are explicit. This is **soft real time**: device drivers, allocation,
dynamic descriptor registration and short shared snapshot/configuration locks
can still introduce scheduling delays. No hard deadline or lossless overload
guarantee is made. The tests check progress while the UI event loop is blocked,
bounded flood behavior, recorded events, failure isolation and safe shutdown.

Windows-specific service helpers moved to `inputhub-platform`; ONNX file paths
use the platform-native string width. WinMM/GameInput/Orion/Spout remain confined
to adapters. No macOS implementation or Phase 7 was added. Further boundaries,
release procedures and extension points are in [DEVELOPMENT.md](DEVELOPMENT.md).

## Live presentation corrections (2026-10-03)

`LiveRows` is a Qt presentation-only `QAbstractListModel`. Rows are keyed by
source ID, public signal path or route/policy ID. Value/health changes emit
`dataChanged`; discovery and search change only the affected rows, preserving
delegate identity and scroll position. Sources carry their original adapter
index so presentation sorting cannot target the wrong adapter. Search and
source filtering affect the displayed model while the inspector keeps access
to the full diagnostic snapshot.

Fresh desktop startup opens the project input chooser with no source running.
Session controls change adapters by stable source ID; saved `sources[].running`
restores these selections, including independent analysis workers. Processing
profiles bound analysis size/rate. Essential data disables video spatial grid
and blob work and invalidates prior derived channels once. Preview FPS is a
separate saved presentation setting; small asynchronous preview requests never
change the acquisition clock. Disabled previews do not request new images.

