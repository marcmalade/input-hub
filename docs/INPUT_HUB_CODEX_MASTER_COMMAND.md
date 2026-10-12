# INPUT HUB — MASTER COMMAND FOR CODEX
## Seventh Moon Labs

You are the lead software engineer for **INPUT HUB**, a standalone real-time acquisition, analysis, interaction and routing application for creative audio/visual work.

This file defines the whole project in **6 gated phases**.

# ABSOLUTE EXECUTION RULE — READ FIRST

**NEVER execute more than one phase in the same run.**

On every run:

1. Read this entire file.
2. Inspect the repository and any existing `PROJECT_STATUS.md`.
3. Determine which phase the user explicitly asked you to execute.
4. Execute **ONLY that phase**.
5. Build, test, document and summarize that phase.
6. Update `PROJECT_STATUS.md`.
7. **STOP COMPLETELY.**
8. **DO NOT start, prepare, scaffold, partially implement, anticipate, or silently continue into the next phase.**

Even if the next phase looks easy, related, necessary, or logically connected, **STOP**.

The next phase may begin **only after a new explicit user instruction**, for example:

`START PHASE 2`

If the user did not explicitly authorize a phase, do not start it.

If a phase cannot be completed, report the blockers and stop. Do not bypass the blocker by starting later phases.

At the end of every phase, output exactly a concise report containing:
- implemented;
- files changed;
- build status;
- tests run and results;
- known limitations/blockers;
- next phase name;
- `STOPPED — waiting for explicit authorization to start the next phase.`

---

# PROJECT VISION

INPUT HUB is a creative sensor/data hub for:

- visual artists;
- musicians;
- performers;
- VJs;
- sound designers;
- interactive media creators;
- installation artists;
- projection/mapping artists;
- exhibition designers;
- concert/stage technicians;
- creative coders who want ready-to-use interaction data.

Typical contexts:

- interactive installations;
- exhibitions;
- concerts;
- live performance;
- projection mapping;
- generative visuals;
- interactive sound;
- DAW control;
- immersive experiences;
- experimental interfaces.

INPUT HUB must feel **playful, exploratory and creative**, not like industrial telemetry software.

The product should encourage this workflow:

**connect → move → see → understand → map → play**

Primary platform:
- Windows 11.

Future platform:
- macOS.

Reference development target:
- Ryzen 7 6800H;
- 32 GB RAM;
- CPU/iGPU friendly;
- no dedicated GPU required.

---

# CORE PRODUCT PHILOSOPHY

INPUT HUB does not decide what an artistic control should do.

INPUT HUB answers:

**“What is happening?”**

The ROUTER or destination software answers:

**“What should this control?”**

Good:

`finger_spread → normalized semantic signal`

Bad:

`finger_spread → blur amount`

Never hard-code artistic destinations inside acquisition or perception modules.

The architecture must preserve the successful conceptual model of the previous INPUT_HUB prototype:

1. RAW;
2. NORMALIZED;
3. SEMANTIC;
4. EVENTS;
5. INTERACTION.

RAW DATA MUST NEVER BE DESTROYED.

---

# MAIN DATA LEVELS

## 1. RAW

Original sensor/protocol data.

Examples:
- camera frames;
- microphone stream;
- native Leap Motion values;
- incoming OSC addresses/values;
- original MIDI messages.

## 2. NORMALIZED

Common usable ranges.

Prefer:
- `0..1` for unsigned controls;
- `-1..1` when direction/sign is intrinsically meaningful.

Preserve units and raw values separately.

## 3. SEMANTIC

Human-readable concepts.

Examples:
- presence;
- position;
- speed;
- flow;
- stillness;
- pinch;
- grab;
- expansion;
- rotation;
- brightness;
- motion persistence.

## 4. EVENTS

True timestamped discrete events.

Examples:
- pinch_on;
- pinch_off;
- blink;
- impact;
- flick;
- entry;
- exit;
- clap;
- onset.

An event is NOT merely a float that happens to equal `1` for one video frame.

## 5. INTERACTION

Hardware-independent creative vocabulary.

Examples:

- `interaction_presence`
- `interaction_focus_x`
- `interaction_focus_y`
- `interaction_focus_z`
- `interaction_energy`
- `interaction_stillness`
- `interaction_expansion`
- `interaction_rotation`
- `interaction_flow`
- `interaction_chaos`
- `interaction_pressure`
- `interaction_release`
- `interaction_attention`
- `interaction_density`
- `interaction_impact`
- `interaction_trigger`
- `interaction_balance_x`
- `interaction_balance_y`

A destination should be able to consume these controls without knowing whether they originated from a Leap Motion, webcam, microphone, phone, OSC sensor or a combination.

---

# SIGNAL MODEL

A signal is not merely a number.

Every signal must be capable of carrying:

- canonical path;
- human-readable name;
- source id;
- signal type;
- value;
- unit;
- physical range when known;
- normalized range;
- monotonic timestamp;
- validity;
- confidence;
- age;
- optional metadata.

Minimum conceptual signal types:

- continuous;
- state;
- event;
- boolean;
- integer;
- vector2;
- vector3.

Important distinction:

`x = 0`

must not ambiguously mean both:

- a valid position at zero;
- “sensor absent”.

Use `valid`, `confidence` and `age`.

---

# REAL-TIME RULES

Sources operate at different frequencies.

Examples:

- Leap Motion: potentially >100 Hz;
- camera: 30/60 fps;
- audio: 44.1/48 kHz;
- OSC: asynchronous;
- MIDI: asynchronous.

DO NOT force all acquisition onto a single video frame clock.

Use timestamped asynchronous acquisition.

Real-time acquisition and outputs must not be blocked by:

- UI;
- AI inference;
- logging;
- visualization;
- file writing;
- slow destination software.

Use appropriate worker threads, lock-safe queues and ownership rules.

Avoid uncontrolled allocation in critical real-time loops.

The application must remain responsive when one device disappears.

---

# TECHNOLOGY AND ARCHITECTURE

Preferred technology:

- C++20;
- Qt 6;
- QML for UI;
- CMake;
- OpenCV for lightweight computer vision;
- ONNX Runtime only where lightweight AI is justified;
- no Python runtime dependency in final application.

Keep modules clearly separated:

- `inputhub-core`
- `inputhub-sources`
- `inputhub-analysis`
- `inputhub-interaction`
- `inputhub-routing`
- `inputhub-outputs`
- `inputhub-recorder`
- `inputhub-ui`

The core MUST NOT depend on QML/UI code.

INPUT HUB must eventually support headless operation:

`inputhub --headless project.ihub`

Platform-specific implementations must be isolated behind adapters.

Do not contaminate the common engine with Windows-only code.

---

# PUBLIC API / NAMING

Version the public API immediately.

Use:

`/ih/v1/...`

Recommended structure:

- `/ih/v1/source/...`
- `/ih/v1/interaction/...`
- `/ih/v1/event/...`
- `/ih/v1/system/...`

Examples:

- `/ih/v1/interaction/focus/x`
- `/ih/v1/interaction/focus/y`
- `/ih/v1/interaction/energy`
- `/ih/v1/source/video/0/motion/energy`
- `/ih/v1/source/leap/a/pinch`
- `/ih/v1/event/trigger`

Do not expose internal implementation details in the public API.

---

# SOURCE PHILOSOPHY

Initial source families:

- webcam/video capture;
- microphone/audio interface;
- old Leap Motion Controller + Orion 3.2.1 on Windows;
- OSC input;
- MIDI input;
- internal test generators;
- recorded-session replay.

Future-ready architecture:

- HID/gamepad;
- serial;
- Arduino;
- WebSocket;
- TUIO;
- depth cameras;
- additional tracking sensors.

Unknown OSC addresses must be discoverable automatically.

Do not restrict OSC to fixed fields such as `external_1`, `external_2`, etc.

---

# OUTPUT PHILOSOPHY

Separate DATA outputs from MEDIA outputs.

DATA:

- OSC;
- OSCQuery;
- MIDI;
- future WebSocket;
- future Art-Net/DMX if justified.

MEDIA:

- Spout on Windows;
- Syphon later on macOS;
- optional NDI later.

---

# LEAP MOTION REFERENCE RULES

Windows reference:

- old Leap Motion Controller;
- Orion 3.2.1;
- Version 2 Tracking.

Known-good previous setup used indexed hands.

Use:

- HAND A;
- HAND B.

Do NOT promise:

- A = anatomical left;
- B = anatomical right;

unless the underlying adapter can prove handedness reliably.

Both hand public schemas must remain symmetrical.

Preserve access to rich native data where available, but never make dynamic native finger channels the public stable API.

---

# VIDEO PHILOSOPHY

The webcam is not only a camera.

It is a flexible low-cost sensing device.

Prefer simple operations before AI:

- temporal differences;
- frame-shift analysis;
- persistence;
- statistics;
- motion masks;
- connected components;
- background subtraction;
- optical flow;
- geometry.

AI is an optional sensor, not the foundation of INPUT HUB.

The application must remain useful with AI disabled.

---

# PHASE GATES

The six phases are:

1. Core / Signal Registry / timing / synthetic sources;
2. Real acquisition sources;
3. Perception and semantic analysis;
4. Interaction Engine / routing / outputs;
5. Creative UI / calibration / record-replay;
6. Hardening / optimization / release preparation.

**ABSOLUTE RULE: execute one phase only, then STOP.**

---

# PHASE 1 — CORE, SIGNAL REGISTRY AND REAL-TIME FOUNDATION

## Recommended ChatGPT/Codex setup

- Model: **GPT-5.6 Sol**
- Reasoning effort: **High**

## Goal

Create the standalone architectural foundation of INPUT HUB.

Do NOT implement full webcam semantics, face AI, advanced Leap semantics or complete routing yet.

## Tasks

### 1. Project structure

Create a clean C++20 / Qt 6 / CMake architecture using the modules defined above.

Core logic must compile independently from QML presentation logic.

### 2. Signal Registry

Implement the central Signal Registry.

Signals must be dynamically discoverable at runtime.

Do not create a giant fixed enum for every possible future signal.

Support the signal model defined in this document.

### 3. Source abstraction

Create a generic source interface exposing:

- source id;
- source type;
- connected state;
- health state;
- update rate;
- latency if measurable;
- last update timestamp;
- error status.

Lifecycle:

- create;
- configure;
- start;
- stop;
- reconnect;
- destroy.

A disconnected source must never freeze the application.

### 4. Common time system

Create a monotonic timestamp system.

All incoming values/events must use the common time base.

Do not tie it to UI or camera FPS.

### 5. Event system

Create real timestamped events.

Preserve original event time.

Future processors may hold/debounce/rate-limit copies, but the source event remains intact.

### 6. Synthetic test sources

Implement:

- sine;
- triangle;
- saw;
- random;
- noise;
- pulse;
- XY circle;
- fake presence;
- fake trigger.

Expose them exactly like real sources.

### 7. Public namespace

Implement/document `/ih/v1/` conventions.

### 8. Minimal application

Create a basic diagnostic desktop application proving:

- engine starts;
- sources register;
- signals update;
- events work;
- UI observes core state without owning it;
- application closes safely.

This is NOT the final visual design.

### 9. Tests

Test:

- many signal updates;
- concurrent sources;
- source connect/disconnect;
- validity;
- confidence;
- timestamps;
- events;
- safe shutdown.

## Phase 1 acceptance criteria

Do not mark the phase complete unless:

- clean build succeeds;
- TestSource produces live signals;
- registry exposes them;
- timestamped events work;
- disconnect cannot crash app;
- architecture is documented;
- no TouchDesigner dependency exists.

## END OF PHASE 1 — HARD STOP

When Phase 1 is finished:

- update `PROJECT_STATUS.md`;
- report results;
- **STOP**.

**DO NOT CREATE PHASE 2 FILES OR IMPLEMENT PHASE 2 FEATURES.**

Wait for the explicit user command:

`START PHASE 2`

---

# PHASE 2 — REAL INPUT SOURCES

## Recommended ChatGPT/Codex setup

- Model: **GPT-5.6 Sol**
- Reasoning effort: **High**

## Prerequisite

Phase 1 must already be completed and passing.

## Goal

Implement robust real acquisition adapters.

Avoid advanced semantic analysis except what is required to validate input.

## 1. Video acquisition

Implement:

- camera enumeration;
- camera selection;
- resolution selection;
- FPS selection where supported;
- timestamps;
- live reconnect;
- dropped-frame statistics;
- preview;
- non-blocking acquisition.

Keep acquisition resolution separate from analysis resolution.

## 2. Temporal Video Buffer

Implement a timestamp-based ring buffer.

It must allow retrieval near:

- current;
- `t - 16 ms`;
- `t - 33 ms`;
- `t - 50 ms`;
- `t - 100 ms`;
- `t - 250 ms`.

The **50 ms shifted-video technique is a first-class requirement**.

Do not assume `50 ms == N frames`.

Select frames based on timestamps.

The buffer must later support:

- difference masks;
- persistence;
- temporal variance;
- fast/medium/slow motion analysis.

## 3. Audio acquisition

Implement:

- device enumeration;
- device selection;
- basic input level;
- channel handling where practical;
- timestamps;
- reconnect;
- non-blocking acquisition;
- raw stream access for later analysis.

## 4. Generic OSC input

Do NOT define a fixed list of accepted paths.

Any incoming OSC address must be discoverable and registrable.

Examples:

- `/accel/x`
- `/accel/y`
- `/gyro/yaw`
- `/touch/0/x`
- `/custom/foo`

Expose:

- current value;
- address;
- type;
- update frequency;
- timestamp.

Create core support for **OSC Learn**.

## 5. MIDI input

Support at least:

- Note On;
- Note Off;
- CC;
- Pitch Bend;
- Aftertouch where available;
- Program Change.

Preserve raw MIDI meaning before creating normalized representations.

## 6. Leap Motion Orion adapter

Implement Windows support for the old Leap Motion Controller using the reference rules above.

Preserve raw/native information where practical:

- hand position;
- rotation;
- velocity;
- pinch;
- grab;
- finger state;
- finger joints;
- legacy gestures.

Expose HAND A and HAND B symmetrically.

Keep Leap-specific code isolated in its adapter.

## 7. Source health

Every source exposes:

- connected;
- update rate;
- latency if known;
- age;
- errors;
- dropped samples/frames where relevant.

## Phase 2 acceptance criteria

Demonstrate concurrent operation with as many available sources as possible:

- webcam;
- microphone;
- OSC sender/phone;
- MIDI;
- Leap;
- synthetic source.

Removing one device must not stop the others.

Reconnecting should restore signals without restarting INPUT HUB whenever technically possible.

## END OF PHASE 2 — HARD STOP

Update `PROJECT_STATUS.md`.

Report results.

**STOP.**

Do not implement Phase 3 perception engines.

Wait for:

`START PHASE 3`

---

# PHASE 3 — PERCEPTION, TEMPORAL VIDEO, AUDIO, LEAP SEMANTICS AND LIGHT AI

## Recommended ChatGPT/Codex setup

- Model: **GPT-5.6 Sol**
- Reasoning effort: **High**
- If a separate stronger coding/reasoning model is available in the user's Codex environment, it may be used only for a difficult isolated subproblem; do not change architecture merely because a different model is available.

## Goal

Convert raw sensor streams into rich, CPU-friendly creative information.

Use deterministic processing first.

AI must remain optional.

---

## A. VIDEO CORE

Perform analysis at reduced resolution where appropriate while preserving original video separately.

Implement:

- motion difference;
- motion energy;
- motion centroid X/Y;
- occupancy;
- presence;
- spread X/Y;
- focus;
- speed;
- direction;
- left/right/top/bottom/center/edge activity;
- balance X/Y;
- stillness;
- motion onset.

Scene descriptors:

- RGB means;
- luminance;
- contrast;
- saturation;
- warmth;
- dominant color descriptors where inexpensive.

---

## B. TEMPORAL VIDEO ENGINE

This is a major INPUT HUB feature.

Use the timestamp-based ring buffer.

Analyze differences around:

- 16 ms;
- 33 ms;
- **50 ms**;
- 100 ms;
- 250 ms.

Implement:

- `temporal_fast`;
- `temporal_medium`;
- `temporal_slow`;
- temporal persistence;
- temporal variance;
- temporal stability;
- temporal complexity.

### 50 ms shifted-video technique

Compute a motion/change region from approximately:

`abs(frame(t) - frame(t - 50ms))`

with lightweight configurable processing such as:

- grayscale;
- small blur;
- difference;
- threshold;
- inexpensive morphology where useful.

Use it to produce a clean region showing elements that have changed/moved during approximately the last 50 ms.

This must be exposed both as:

- analyzable data;
- optional visual mask/media output later.

### Persistence

Maintain decayed motion history.

Derive:

- motion persistence;
- average motion age;
- trail length/decay-related descriptors where reliable.

### Signed temporal changes

Where useful derive:

- rising luminance;
- falling luminance;
- light onset;
- dark onset.

---

## C. TEMPORAL MULTI-SCALE INTERPRETATION

Use multiple time windows to characterize movement.

The exact interpretation must remain empirical, but expose useful descriptors for:

- very fast changes;
- medium movement;
- slower evolution;
- ratios between them.

Do not claim semantic certainty that the algorithms cannot support.

---

## D. SPATIAL GRID

Support configurable lightweight spatial grids, for example:

- 3x3;
- 4x4;
- 8x4.

For cells expose relevant values such as:

- energy;
- presence;
- persistence;
- luma;
- color;
- direction if affordable.

This turns a webcam into a flexible spatial sensor.

---

## E. MOTION BLOBS

Use connected components or similarly lightweight methods on motion/foreground masks.

Track a small bounded number, e.g. up to 8 significant blobs.

For each blob expose:

- presence;
- x;
- y;
- width;
- height;
- area;
- velocity X/Y;
- speed;
- age.

Do not perform human identity tracking.

---

## F. BACKGROUND / FOREGROUND

Implement:

`LEARN BACKGROUND`

Estimate stable room/background characteristics.

Expose:

- foreground presence;
- foreground area;
- foreground X/Y;
- useful background stability metrics.

Add simple room calibration.

---

## G. LIGHTWEIGHT OPTICAL FLOW

Optional.

Prefer reduced-resolution or sparse flow.

Expose compact semantic descriptors, not huge raw vectors by default:

- flow X;
- flow Y;
- speed;
- direction;
- coherence;
- rotation;
- expansion;
- contraction.

Use these to approximate:

- global movement direction;
- rotation;
- approach;
- retreat.

No depth camera should be required.

---

## H. VISUAL PERIODICITY

Use motion-history signals to estimate:

- motion pulse;
- periodicity;
- regularity;
- irregularity;
- approximate period.

Do not call it precise musical BPM unless confidence justifies it.

---

## I. MOVING-REGION COLOR

Analyze colors inside the motion/foreground region independently from the full image.

Expose useful descriptors such as:

- moving red/green/blue;
- moving luminance;
- moving saturation;
- moving hue.

---

## J. OPTIONAL FACE / EXPRESSION GEOMETRY ENGINE

This is NOT identity recognition.

Do not identify people.

Implement an optional CPU-friendly face-analysis pipeline.

Preferred tools:

- OpenCV;
- ONNX Runtime;
- compact ONNX models only.

Potential architecture:

1. low-resolution face detection;
2. crop face ROI;
3. lightweight landmarks;
4. geometry-based feature extraction;
5. tracking/interpolation between expensive detections where justified.

AI must never block camera acquisition.

Allow face analysis to run at a lower rate than the camera.

Expose:

- face presence;
- face X/Y;
- face size;
- head yaw;
- head pitch;
- head roll;
- left eye openness;
- right eye openness;
- blink event;
- mouth openness;
- mouth-open event;
- smile geometry amount.

Optional later only if reliable and inexpensive:

- brow raise;
- approximate gaze.

Never infer:

- identity;
- emotion;
- mental state;
- psychological traits.

A `smile` signal means facial geometry consistent with a smile-like mouth configuration, not “the person is happy”.

Prefer landmark geometry over adding extra neural networks.

Use the temporal engine to improve face-region signals where helpful.

Example:

landmarks + short temporal change around eyes → more robust blink event.

---

## K. AUDIO ANALYSIS

Implement CPU-friendly descriptors:

- RMS;
- peak;
- energy;
- low;
- mid;
- high;
- spectral centroid;
- rolloff;
- spectral flux;
- flatness;
- noisiness;
- tonality;
- transient;
- crest;
- brightness;
- warmth;
- fullness;
- silence;
- activity;
- onset.

Do not label an onset detector as a beat detector.

---

## L. LEAP SEMANTIC LAYER

Each hand exposes the same public schema.

Core semantic concepts:

- presence;
- x/y/z;
- roll/pitch/yaw;
- vx/vy/vz;
- speed;
- acceleration;
- jerk;
- stillness;
- dwell;
- pinch;
- grab;
- open;
- open palm;
- fist;
- point;
- finger count;
- finger spread;
- index X/Y/Z;
- index direction;
- flow;
- scribble.

Events:

- entry;
- exit;
- pinch on/off;
- grab on/off;
- point;
- dwell;
- flick directions;
- impact.

Two-hand semantics:

- midpoint;
- distance;
- span;
- rotation;
- expansion velocity;
- contraction/convergence;
- divergence;
- symmetry;
- both pinch;
- both grab;
- both open;
- clap;
- cross.

---

## M. PERFORMANCE PROFILES

Implement:

- ECO;
- BALANCED;
- FULL.

The scheduler may reduce:

- AI frequency;
- optical-flow frequency;
- analysis resolution.

It must not compromise:

- source acquisition;
- timestamps;
- MIDI/OSC event delivery.

## Phase 3 acceptance criteria

Provide diagnostic visualization of major feature families.

For relevant signals show:

- value;
- validity;
- confidence;
- update frequency;
- short history.

Benchmark CPU usage.

The application must remain usable without a dedicated GPU.

## END OF PHASE 3 — HARD STOP

Update `PROJECT_STATUS.md`.

Report results.

**STOP.**

Do not start routing/output work.

Wait for:

`START PHASE 4`

---

# PHASE 4 — UNIVERSAL INTERACTION ENGINE, MODULATION, ROUTING AND OUTPUTS

## Recommended ChatGPT/Codex setup

- Model: **GPT-5.6 Sol**
- Reasoning effort: **High**

## Goal

Make INPUT HUB interoperable with creative software while preserving sensor independence.

---

## 1. Universal Interaction Engine

Implement at least:

- `interaction_gate`
- `interaction_presence`
- `interaction_energy`
- `interaction_stillness`
- `interaction_focus_x`
- `interaction_focus_y`
- `interaction_focus_z`
- `interaction_expansion`
- `interaction_contraction`
- `interaction_scale`
- `interaction_rotation`
- `interaction_flow`
- `interaction_chaos`
- `interaction_symmetry`
- `interaction_pressure`
- `interaction_release`
- `interaction_attention`
- `interaction_density`
- `interaction_impact`
- `interaction_trigger`
- `interaction_balance_x`
- `interaction_balance_y`

Allow these to combine:

- Leap;
- video;
- audio;
- OSC;
- MIDI;
- future sensors.

---

## 2. Source policies

Do not permanently hard-code one priority strategy.

Support policies such as:

- manual source;
- preferred source order;
- latest valid source;
- highest confidence;
- maximum;
- minimum;
- average;
- weighted blend.

Example:

`interaction_focus_x`

could use:

`Leap > Camera`

or:

`Leap 0.8 + Camera 0.2`

The policy must be configurable and inspectable.

---

## 3. Routing Engine

A route is:

`SOURCE → PROCESSORS → OUTPUT`

Every route is independent.

Processors should include:

- remap;
- invert;
- clamp;
- curve;
- dead zone;
- smoothing;
- separate attack/release;
- threshold;
- hysteresis;
- gate;
- debounce;
- hold;
- rate limit;
- slew;
- quantize;
- sample-and-hold;
- derivative;
- accumulator/integrator;
- min;
- max;
- average;
- sum;
- weighted mix.

Never smooth original discrete events.

---

## 4. OSC output

Support multiple destinations simultaneously.

Use `/ih/v1/` public naming.

Also permit custom destination addresses per route.

---

## 5. OSCQuery

Implement discoverable:

- paths;
- types;
- ranges;
- descriptions;
- current values.

INPUT HUB should present itself as a coherent discoverable device.

---

## 6. MIDI output

Support:

- Note;
- CC;
- Pitch Bend;
- Program Change.

Preserve higher-precision internal data.

Do not unnecessarily quantize everything to 7-bit MIDI when OSC is available.

---

## 7. Media output

Windows:

implement Spout for useful live image outputs.

Candidates:

- camera;
- motion mask;
- foreground mask;
- 50 ms temporal-difference mask;
- persistence mask;
- optional debug compositing.

Keep architecture ready for Syphon on macOS.

---

## 8. Destination templates

Templates configure routes; they do not add hard-coded logic to core.

Initial templates:

- Resolume;
- MadMapper;
- Ableton Live;
- Bitwig;
- TouchDesigner;
- generic OSC.

Future macOS:

- QLab.

---

## 9. Route monitoring

For every route show:

- raw input;
- processed value;
- output;
- update rate;
- errors;
- destination state where measurable.

## Phase 4 acceptance criteria

Demonstrate simultaneously:

- webcam-derived data → OSC;
- Leap gesture → MIDI;
- interaction focus → another OSC destination;
- video-derived mask → Spout.

One route must not interfere with others.

## END OF PHASE 4 — HARD STOP

Update `PROJECT_STATUS.md`.

Report results.

**STOP.**

Do not start final UI/UX expansion.

Wait for:

`START PHASE 5`

---

# PHASE 5 — CREATIVE UI, LEARN, CALIBRATION, RECORD/REPLAY AND PROJECTS

## Recommended ChatGPT/Codex setup

- Model: **GPT-5.6 Sol**
- Reasoning effort: **Medium**

Use High only for difficult architectural bugs encountered during this phase.

## Goal

Turn the engine into an approachable creative instrument.

Do NOT build a giant TouchDesigner-style node editor as the default interface.

---

## 1. Main interaction model

Prefer a clear three-zone workflow:

### SOURCES

Examples:

- Leap;
- Webcam;
- Microphone;
- OSC Phone;
- MIDI.

### SIGNALS

Examples:

- focus X/Y;
- energy;
- flow;
- pinch;
- blink;
- mouth open;
- persistence;
- expansion.

### ROUTES / OUTPUTS

Examples:

- Resolume;
- MadMapper;
- MIDI;
- another OSC destination.

---

## 2. Signal Inspector

Clicking a signal should show:

- friendly name;
- path;
- source;
- live value;
- signal type;
- unit;
- range;
- validity;
- confidence;
- update rate;
- small history graph.

Use understandable creative explanations.

Example:

**FLOW**
“How continuous and fluid the detected movement is.”

Technical detail can live in collapsible advanced sections.

---

## 3. OSC Learn

Incoming addresses appear immediately.

Allow:

- select;
- rename;
- normalize;
- learn range;
- invert;
- smooth;
- assign semantic role;
- route.

No programming required.

---

## 4. MIDI Learn

Provide similarly clear MIDI activity and mapping.

---

## 5. Calibration

Guided workflows:

### Camera

- Calibrate Room;
- Learn Background.

### Microphone

- Calibrate Silence / noise floor.

### Leap

- Calibrate Interaction Area.

### Generic Signal

- Learn Range.

Save calibration in the project.

---

## 6. Creative Monitor

Show meaningful live state:

- connected sources;
- FPS/Hz;
- latency;
- CPU;
- dropped frames;
- network activity;
- active events.

Events such as:

- BLINK;
- PINCH;
- IMPACT;
- CLAP;
- TRIGGER;

should be visibly distinct and satisfying to observe.

Useful previews:

- camera;
- 50 ms temporal mask;
- persistence;
- motion mask;
- foreground;
- optical flow;
- spatial grid;
- audio spectrum;
- optional facial landmarks;
- Leap hand state.

Keep it useful and playful, not decorative clutter.

---

## 7. Record / Replay

Record timestamped INPUT HUB signals/events.

Use the same playback path as real sources.

Support:

- record;
- play;
- pause;
- seek;
- speed;
- loop.

Primary use:

1. perform with real hardware;
2. record session;
3. disconnect hardware;
4. replay later;
5. develop mappings offline.

Version and document the recording format.

---

## 8. `.ihub` project files

Save:

- sources;
- source configuration;
- calibration;
- interaction source policies;
- routes;
- processors;
- outputs;
- relevant UI state.

Use a versioned inspectable format where practical.

Do not serialize transient pointers or runtime handles.

---

## 9. Demo Project

Provide a fully usable hardware-free demo based on synthetic sources.

A new user should be able to experience INPUT HUB immediately.

---

## 10. Onboarding

A new user should be able to:

1. open INPUT HUB;
2. select webcam;
3. move;
4. immediately see detected motion;
5. select a signal;
6. route it to OSC;
7. understand what is happening.

Target: a few minutes, not a tutorial course.

## Phase 5 acceptance criteria

The application must be understandable to a creative user unfamiliar with TouchDesigner.

They should understand:

- where the data comes from;
- what INPUT HUB perceives;
- how the signal changes;
- where it is sent.

## END OF PHASE 5 — HARD STOP

Update `PROJECT_STATUS.md`.

Report results.

**STOP.**

Do not begin optimization/release work.

Wait for:

`START PHASE 6`

---

# PHASE 6 — HARDENING, OPTIMIZATION, HEADLESS MODE AND RELEASE PREPARATION

## Recommended ChatGPT/Codex setup

- Model: **GPT-5.6 Sol**
- Reasoning effort: **High**
- If the user has access to a stronger Pro/Extra-High reasoning configuration, use it specifically for the final repository-wide audit if desired.

## Goal

Do not expand the feature set.

Audit, simplify, test and harden the product.

---

## 1. Repository-wide architecture audit

Inspect the entire project.

Find:

- duplicate systems;
- unnecessary dependencies;
- thread-safety risks;
- blocking operations;
- data races;
- lifetime bugs;
- UI/core coupling;
- platform leaks;
- uncontrolled allocations;
- dead code;
- temporary hacks.

Refactor only when justified.

Do not rewrite stable code for aesthetic reasons.

---

## 2. Failure testing

Test at least:

- camera unplug/reconnect;
- microphone disconnect;
- audio-device change;
- Leap unplug/reconnect;
- OSC sender disappears;
- OSC flood;
- unknown OSC addresses;
- MIDI disconnect/reconnect;
- Spout receiver appears/disappears;
- destination program crashes/closes;
- network changes;
- project references unavailable hardware;
- malformed/old project file;
- interrupted recording;
- shutdown during acquisition.

A single source failure must never crash the whole hub.

---

## 3. Performance profiling

Profile:

- CPU;
- RAM;
- thread load;
- latency;
- camera processing;
- temporal video processing;
- optical flow;
- AI inference;
- audio analysis;
- networking;
- UI.

Optimize for the Ryzen 7 6800H reference machine.

Defaults must remain CPU-friendly.

AI and advanced vision must be individually disableable.

---

## 4. Real-time safety audit

Verify:

- UI cannot block audio;
- UI cannot block acquisition;
- AI cannot block camera;
- logging cannot block real-time paths;
- recording cannot stall signal delivery;
- MIDI/OSC events remain reliable.

---

## 5. Headless mode

Implement/finalize:

`inputhub --headless project.ihub`

It must:

- load project;
- start sources;
- activate routes;
- run without QML window;
- provide useful logs;
- shut down safely.

This is important for permanent installations and exhibitions.

---

## 6. Windows release

Prepare:

- optimized release build;
- installer;
- application assets;
- dependency packaging;
- first-run behavior;
- logs;
- practical crash diagnostics.

Users should not need development tools installed.

Leap Orion support may require optional documented legacy setup, but INPUT HUB itself must run without Leap installed.

---

## 7. macOS preparation

Do NOT rush a port during this phase.

Audit platform boundaries.

Ensure abstractions exist for:

- video;
- audio;
- MIDI;
- media sharing;
- Leap/tracking adapters;
- paths;
- networking when platform-specific.

Future mappings:

- Spout → Syphon;
- Windows MIDI backend → CoreMIDI;
- Windows Orion adapter → appropriate future adapter.

Core logic, interaction, routing, project files and recording must remain platform-independent.

---

## 8. Automated regression tests

Add meaningful tests for:

- registry;
- timestamps;
- events;
- routing;
- processors;
- project serialization;
- record/replay;
- source failure;
- interaction source policies.

Use synthetic sources whenever physical hardware is unnecessary.

---

## 9. Documentation

Produce concise developer/user documentation for:

- architecture;
- build;
- adding a source adapter;
- adding an output adapter;
- Signal Registry;
- `/ih/v1/` API;
- OSC;
- OSCQuery;
- routing processors;
- project format;
- recording format;
- headless operation.

---

## 10. Final quality gate

Do not mark INPUT HUB V1 ready unless:

- clean release build succeeds;
- automated tests pass;
- hardware-free demo works;
- camera works;
- microphone works;
- OSC input/output works;
- MIDI input/output works;
- Leap support works when optional dependencies are installed;
- advanced video analysis can be enabled/disabled;
- 50 ms temporal mask works;
- record/replay works;
- Spout works;
- project save/load works;
- headless project starts;
- source failure does not crash the app.

Generate a final report:

- implemented;
- tested;
- performance;
- known limitations;
- optional dependencies;
- remaining future work.

Do not hide unfinished functionality behind controls that appear functional.

## END OF PHASE 6 — FINAL HARD STOP

Update `PROJECT_STATUS.md`.

Provide the final report.

**STOP.**

Do not invent a Phase 7.

Any future development requires a new explicit user specification.

---

# FINAL DEVELOPMENT PRINCIPLE

INPUT HUB must be strict and robust internally while feeling immediate and playful externally.

The intended user experience is:

- plug in a webcam, microphone, Leap Motion, MIDI controller or OSC phone;
- see INPUT HUB immediately discover what is happening;
- inspect clean creative data instead of raw technical noise;
- combine simple temporal image analysis, motion, sound, gestures and optional lightweight AI;
- route the resulting controls to creative software;
- build performances, projections, installations, concerts and interactive exhibitions without rewriting sensor acquisition for every project.

Always preserve this separation:

**SENSORS → ACQUISITION → ANALYSIS → SEMANTICS → INTERACTION → ROUTING → DESTINATIONS**

And after completing any phase:

**STOP AND WAIT FOR EXPLICIT AUTHORIZATION.**
