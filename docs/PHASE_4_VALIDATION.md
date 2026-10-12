# Phase 4 validation — complete

The phase-4 gate is the four-path simultaneous demonstration in the master
command. All four paths were observed together on 2026-09-29 with the Q2n-4K
and old Leap Motion Controller 1 on separate PC USB ports.

## Implemented

- Sensor-independent 22-signal interaction model with eight selectable source
  policies, per-candidate weights/freshness, selected-path decisions and valid
  missing-data semantics. The Routes diagnostic changes policy and source order
  during a session; JSON can specify arbitrary paths and weights.
- Independent scalar route pipelines with all 23 specified processor variants,
  original event timestamps, event journal gap accounting, bounded output
  queues, route counters and destination health. The default Leap MIDI route
  rate-limits repeat gesture impulses while retaining source time.
- Two simultaneous default 64-bit OSC UDP destinations and custom-address
  routes, local OSCQuery host-info/discovery with live types/ranges/values,
  WinMM Note/CC/Pitch Bend/Program Change output, and five separate Spout
  DirectX 11 media senders.
- Session JSON route/policy configuration and editable starting templates for
  generic OSC, Resolume, MadMapper, Ableton Live, Bitwig and TouchDesigner.
  Ableton/Bitwig templates use MIDI CC/Note; the other templates use OSC.
- Monochrome route, media and policy monitoring in the existing diagnostic UI.

## Build and deterministic tests

| Check | Result |
|---|---|
| Windows x64 Release build | PASS |
| Windows x64 Debug build | PASS |
| Qt-free core Debug build | PASS |
| Release CTest | 10/10 PASS |
| Debug CTest | 10/10 PASS |
| Qt-free core CTest | 4/4 PASS |
| WinMM virtual loopback | Note On/Off, CC, Pitch Bend, Program Change PASS; five output messages |
| Two independent OSC UDP receivers | 64-bit double values and custom address PASS |
| Spout DirectX fixture sender → separate receiver | 299 frames sent; 384 receiver pixel reads, 160×90, PASS |
| Q2n-4K motion mask → separate Spout receiver | 356 frames sent; 383 receiver pixel reads, 240×133, PASS |
| Native Windows Routes diagnostic capture | Legible monochrome controls and route/media monitors; `artifacts/phase4-routes-windows.png`, PASS |
| Pinned Spout SDK download | v2.007.017 archive SHA-256 `695f20e3505fa0da51b2eb959af359f5d9e2c914bb9676e9118d19f6a5424bf4` |
| Canonical logo artwork | project copy SHA-256 equals original `5EDE8939055333F601C95801097383CCCB33AA2999E838B858D8049CA817DFD3` |

`phase4-routing` covers the eight interaction selection strategies, invalid
manual-vs-preferred behavior, processor classes including stateful timing and
mixers, independent failed/successful routes, immutable event source time and
discrete-event smoothing bypass. `qml-diagnostic-smoke` opens the Routes tab
and verifies source stop/reconnect and clean shutdown. Python is used only by
optional development probes and SDK download; INPUT HUB itself is C++/Qt.
`phase4-routing-config` validates the example session JSON without starting
acquisition. CTest injects the installed Qt DLL directory for Qt-dependent
tests, so they run without a manually modified PATH.
The offscreen Qt platform rendered fallback squares instead of fonts; the
native Windows capture was inspected for visual QA.

## Final physical simultaneous validation

The 10-second run used the Qt Windows media backend, Q2n-4K JPEG 864×480 at
15 fps requested, old Leap Motion Controller 1, virtual MIDI loopback and a
separate DirectX Spout receiver. The camera actually delivered about 12.6 Hz
and the Leap about 106.8 Hz.

| Path | Observation |
|---|---|
| Webcam motion energy → OSC `127.0.0.1:9010` | 114 UDP datagrams received; 113 route updates |
| Leap HAND A `pinch_on` → MIDI | 20 route updates; 40 WinMM sends; note-on/off visible at MIDI loopback input |
| Interaction `focus_x` → OSC `127.0.0.1:9011` | 484 UDP datagrams received; 479 route updates; OSCQuery returned a live value |
| Webcam-derived motion mask → Spout | 114 frames sent; 229 actual pixel reads by a separate receiver at 240×133 |

Every check in `scripts/phase4-live-probe.py` reported PASS in that same run.
All five media senders were connected, with zero send failures. There were
zero rejected samples, route drops and route errors; the app exited cleanly.

### Earlier simultaneous run

During one 30-second run with the Q2n-4K webcam, old Leap Motion Controller 1,
virtual MIDI loopback and separate Spout receiver:

| Path | Observation |
|---|---|
| Webcam motion energy → OSC `127.0.0.1:9010` | 732 datagrams received, 730 route updates |
| Interaction `focus_x` → OSC `127.0.0.1:9011` | 1,411 datagrams received, 1,408 route updates; OSCQuery returned a current value |
| Leap HAND A `pinch_on` → MIDI | 56 detected gesture events, 56 route updates and 112 WinMM note-on/off transmissions; loopback input showed activity |
| Webcam-derived motion mask → Spout | `INPUT HUB Motion` sent 730 frames with no send failure; separate receiver connected at 240×135 for 383 polls |

Other named Spout senders each sent about 730 frames. Camera acquisition was
about 25.7 Hz, Leap Orion and legacy adapters about 110 Hz, and the engine
reported zero rejected samples, route drops and route errors in that run.

The older receiver probe treated the SDK's sender-frame counter as decisive;
that counter remained zero despite successful connection and sender frames, so
its strict exit code was a false negative. The revised receiver reads pixels.
An initially restricted development shell hid cameras from Qt, even though
Windows listed them; unrestricted device enumeration restored both Q2n-4K and
Leap. A later hardware-resource error was caused by WindowsCamera remaining
active in the background after its window closed. Once that process exited,
DirectShow and INPUT HUB captured the Q2n-4K in JPEG 864×480 mode. A separate
15-second run delivered 357 OSC motion datagrams and 383 real Spout pixel
reads, with zero send failures or rejected samples. Moving the Leap to another
direct PC USB port restored its >100 Hz stream alongside the active webcam and
enabled the final simultaneous validation above.

## Limits to report at the gate

- OSC UDP send success cannot acknowledge an external application; the live
  probe uses two actual local UDP receivers. OSCQuery binds localhost only.
- Template OSC addresses are starting examples; each target application's OSC
  Learn/address map must be configured. The phase-4 UI is a diagnostic, not a
  finished creative workspace.
- The 50 ms temporal media output is based on the nearest preceding camera
  frame, so its actual delay changes with capture cadence.
- The old Leap tracker generated more pinch-on transitions than the two intended
  user gestures during the live run, likely from tracking instability. The
  default MIDI route now rate-limits such impulses at 300 ms; it does not alter
  the original Leap event journal.
- The tested Q2n-4K/Leap pairing required separate PC USB ports. A running
  WindowsCamera background process can hold the camera after its window closes.
  On this workstation the validated camera mode is JPEG 864×480 at 15 fps
  requested, with `QT_MEDIA_BACKEND=windows`; the observed rate was about 12.6 Hz.
- Syphon is only an adapter boundary for future macOS work. No Syphon runtime
  or phase-5 recording/projects/calibration UI has been implemented.
