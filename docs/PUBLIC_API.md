# INPUT HUB public signal namespace v1

Stable paths start with `/ih/v1/`. Current accepted paths contain lowercase ASCII
letters, digits, underscores, hyphens and slash separators; no empty segments or
trailing slash. Friendly display names and metadata may use descriptive text.

| Family | Meaning |
|---|---|
| `/ih/v1/source/<family>/<id>/<signal>` | Data attributable to one source |
| `/ih/v1/event/<family>/<id>/<event>` | True timestamped discrete events |
| `/ih/v1/interaction/...` | Reserved hardware-independent vocabulary |
| `/ih/v1/system/...` | System diagnostics |

Runtime discovery returns descriptors plus current samples; there is no enumeration
of all possible paths. `SignalType` enumerates data types only: continuous (`double`),
state (`int64`), event (typed payload), boolean, integer, vector2, vector3 and
immutable text (also used to retain OSC blob bytes; the `b` tag distinguishes them).

Synthetic instances `a` and `b` each expose:

| Path suffix | Type | Value / retained raw |
|---|---|---|
| `sine` | continuous | 0..1 / -1..1 |
| `triangle` | continuous | 0..1 / -1..1 |
| `saw` | continuous | 0..1 / -1..1 |
| `random` | continuous | 0..1 / held -1..1 |
| `noise` | continuous | 0..1 / white noise -1..1 |
| `pulse` | boolean | true/false / original boolean |
| `xy_circle` | vector2 | each 0..1 / signed unit circle |
| `presence` | boolean | true/false / original boolean |

Example: `/ih/v1/source/synthetic/a/sine`.
Trigger path: `/ih/v1/event/synthetic/a/trigger`, payload is the observed cycle
number (`int64`), with original monotonic timestamp. It is a journal event, not
a one-frame float. Source B uses the identical schema with id `b`.

Times are signed 64-bit nanoseconds from a shared process-local steady epoch.
They are not wall clock, not a camera-frame index, and not comparable between
independent processes. Samples must use `Clock::now()` or that same established
time base. Consumers should inspect validity, confidence and age before using
a value. Physical ranges remain optional when there is no physical measurement.

## Phase 2 acquisition paths

IR image-derived data is discoverable under
`/ih/v1/source/leap/orion/infrared/a/` and `/b/`, including `motion/energy`,
`motion/x`, `motion/y`, `scene/luminance`, `grid/<row>/<col>/energy` and
`temporal/persistence`. These stereo camera slots are independent of HAND A/B.
Corresponding discrete events use `/ih/v1/event/leap/orion/infrared/a/` and `/b/`.
Raw IR pixels and distortion grids stay in the native image history, separate
from scalar OSC/MIDI data. Horizontal/vertical flips do not overwrite that raw
history. An image file in the VideoSource retains a single original load-time
frame, without a synthetic FPS or fake motion-history measurements.

| Family | Examples and interpretation |
|---|---|
| `/ih/v1/source/video/<id>/...` | `width`, `height`, `frame_sequence`, `dropped_frames`; pixels remain in `TemporalVideoBuffer` |
| `/ih/v1/source/audio/<id>/...` | `level`, `channel/<n>/level`, `sample_rate`, `channels`; original PCM remains in `raw_since()` |
| `/ih/v1/source/osc/<id>/<escaped-address>/arg/<n>/tag/<ascii>` | Dynamic OSC values; descriptor metadata retains the original address and tag |
| `/ih/v1/event/osc/<id>/...` | OSC impulses as discrete journal events |
| `/ih/v1/source/midi/<id>/...` | Aggregate `raw_word`; `/port/<index>/raw_word`, `driver_timestamp_ms` and channel `cc/<number>`, `pitch_bend`, `aftertouch/...` for every open port |
| `/ih/v1/event/midi/<id>/port/<index>/...` | Note On/Off and Program Change with original event time; raw word retained |
| `/ih/v1/source/leap/<id>/a/...`, `/b/...` | Symmetrical indexed HAND A/B presence, tracking ID, palm vectors, orientation, pinch/grab |
| `/ih/v1/source/leap/<id>/infrared/...` | Raw stereo IR frame ID, width, height, bytes/pixel; pixel buffers and distortion grids in `LeapOrionSource::image_history()` |
| `/ih/v1/event/leap/<id>/<type>/<state>` | Orion legacy Swipe, Circle, Key Tap, Screen Tap recognizer events with original frame time; full parameters in `recent_gestures()` |
| `/ih/v1/source/gamepad/<id>/controller/<slot>/vid_<vid>_pid_<pid>/...` | GameInput generic `axis/<n>`, `button/<n>`, plus standardized gamepad sticks, triggers and button mask when available |
| `/ih/v1/event/gamepad/<id>/controller/<slot>/vid_<vid>_pid_<pid>/...` | Button down/up transitions at the original GameInput reading time |

For OSC, each address byte outside lowercase ASCII letters, digits and hyphens is
escaped as `_hh`, including slashes. This is injective and keeps distinct unknown
addresses discoverable. Argument index and OSC type tag are part of the path, so
type changes never silently change an existing signal's type. `OscSource::discovered()`
is the in-process OSC Learn catalog. OSC bundle timetags remain in the parser's
raw message metadata; the registry sample time is local monotonic receive time.

MIDI CC and aftertouch use 0..1; pitch bend uses approximately -1..1. The
original WinMM short word remains available even when normalized values are
shown. Input-port name/index is descriptor metadata. WinMM's per-port driver
milliseconds remain visible and are aligned approximately to the shared
monotonic clock; the original millisecond count is never replaced. Leap millimetres,
millimetres/second, rotations and strengths retain their native meanings.
The two IR buffers retain the SDK's left/right order and original pixels; image
access is in-process to avoid copying megabytes through the signal registry.
`valid=false` distinguishes a missing hand from a valid zero.

This describes the phase-2 acquisition path contract. Phase 4 also provides OSC
output and a local OSCQuery discovery tree, described below.

## Phase 3 perception paths

Descriptors remain dynamically discoverable. Analysis sources use separate IDs
(`video_analysis`, `audio_analysis`, `leap_analysis`, `face_analysis`) and
`metadata.analysis=true`; they do not overwrite acquisition signals. Scalar and
boolean descriptors use the Semantic level, while real events use Events.

| Root | Feature families |
|---|---|
| `/ih/v1/source/video/camera/` | `motion/`, `scene/`, `moving/`, `temporal/`, `grid/<row>/<column>/`, `blob/<0..7>/`, `background/`, `foreground/`, `flow/`, `periodic/` |
| `/ih/v1/source/audio/microphone/` | `rms`, `peak`, `energy`, `spectrum/{low,mid,high,centroid,rolloff,flux,flatness}`, `noisiness`, `tonality`, `crest`, `transient`, `brightness`, `warmth`, `fullness`, `silence`, `activity` |
| `/ih/v1/source/leap/orion/semantic/` | Symmetrical `a/`, `b/` and two-hand `pair/`; original rich native data remains under existing acquisition paths |
| `/ih/v1/source/face/camera/` | `presence`, `x`, `y`, `size`, `head/{yaw,pitch,roll}`, `eye_left/openness`, `eye_right/openness`, `mouth/openness`, `smile_geometry` |

Video temporal targets publish `temporal/{16,33,50,100,250}ms/energy` and
`actual_delay` in milliseconds. Unsupported exact delays are not fabricated:
actual frame delay is visible and confidence expresses temporal proximity.
Blob slots are geometric tracking slots, not identities. Frame-relative speed
uses `frame/s`, meaning image widths/heights per second, not a frame count.
Audio spectral centroid and rolloff use Hz. Leap velocities use mm/s, acceleration
mm/s², jerk mm/s³; normalized position retains original millimeters as raw values.
Face yaw/pitch are approximate dimensionless ratios; roll uses radians.

Events are under corresponding `/ih/v1/event/...` roots:

- Video: `motion/onset`, `light/onset`, `dark/onset`.
- Audio: `onset` with spectral-flux payload, not beat timing.
- Leap semantic: `a/` and `b/` entry/exit, pinch/grab on/off, point, dwell,
  directional flick and impact; `pair/clap`, `pair/cross`.
- Face: `blink` (closure duration in seconds), `mouth_open` (geometric ratio).

Presence false can be valid. Missing positions/poses and uncalibrated foreground
are invalid with zero confidence. UI histories are bounded observations, not
new public signal paths. Raw camera, PCM, Leap tracking, IR and legacy events
remain separately accessible.

GameInput continuous values are timestamped at observation so a resting reading
predating process start remains usable. `reading_timestamp_us` preserves its
native time. Discrete transitions use the original mapped GameInput reading time;
the initial state does not generate a fake press. IR registry metadata uses
receipt time while `LeapNativeImage::service_timestamp_us` retains native time.

## Phase 4 interaction and destination contracts

Every member of `interaction::vocabulary()` is registered at
`/ih/v1/interaction/<name>`, where names are `gate`, `presence`, `energy`,
`stillness`, `focus_x`, `focus_y`, `focus_z`, `expansion`, `contraction`, `scale`,
`rotation`, `flow`, `chaos`, `symmetry`, `pressure`, `release`, `attention`,
`density`, `impact`, `trigger`, `balance_x`, `balance_y`. Policies choose from
arbitrary dynamic public source paths; invalid or stale candidates are never
replaced by a fabricated zero. `interaction::Decision` reports selected path(s),
source time, validity and confidence. The published interaction signal uses the
common monotonic observation time. Its source time remains inspectable in the
policy decision.

`routing::RoutePacket` carries route id, destination address, unchanged source
time, confidence, event flag and the processed value. `routing::RouteMonitor`
reports raw input, processed/output values, update rate, drops, errors and
destination status. A queued UDP datagram is not a guaranteed remote receipt.
The default output addresses mirror public paths. Per-route custom OSC
addresses are allowed, including software-specific paths outside `/ih/v1/`;
those destination aliases do not change the public signal namespace.

`outputs::OscQueryServer` serves a read-only tree on localhost port 5678. Each
node has a public full path; leaves include OSC type tags, available ranges,
units, descriptions and `VALUE` only when valid. `/?HOST_INFO` advertises the
default OSC UDP port 9010. OSC values from scalar routes are double precision.

WinMM output supports Note, CC, Pitch Bend and Program Change; conversion to
7/14-bit occurs at the MIDI endpoint. Spout media sender names and image
semantics are in `docs/ROUTING.md`. Image pixels do not flow through scalar
`RoutePacket`; MEDIA is an independent output domain.

Recording does not introduce a second public signal namespace. The phase-5
`.ihrec` player republishes through the same `/ih/v1/` paths and records the
original monotonic source nanoseconds in the inspectable file. `.ihub` stores
public route source paths and interaction candidates as strings, so dynamically
discovered OSC and MIDI addresses remain usable without a fixed path enum.
