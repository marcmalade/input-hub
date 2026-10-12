# Phase 2 validation — real acquisition

Date: 2026-09-27. Windows 11 x64; MSVC 19.50, CMake 4.3.3, Qt 6.8.3.
The unchanged project logo is copied from the user-supplied Seventh Moon Labs
asset. The app and its core have no Python or TouchDesigner runtime dependency.

## Implemented

- Qt Multimedia camera discovery, default or explicit device selection, supported
  resolution/FPS selection, capture timestamps, bounded frames, preview, retry and
  frame-drop estimate. Acquisition resolution and future analysis resolution are
  independent settings.
- Timestamp-based frame lookup for current, 16, 33, 50, 100 and 250 ms offsets.
  The 50 ms lookup uses elapsed time, never a fixed frame count.
- Qt Multimedia audio discovery/selection, raw interleaved PCM history, sample
  format/rate/channels, basic global/per-channel peaks, timestamps and retry.
- UDP OSC input with dynamic paths, typed values, bundles, original datagrams,
  receiver timestamps, bounded parsing and an OSC Learn catalog.
- Windows WinMM MIDI input and bounded callback queue; Note On/Off, CC, Pitch
  Bend, poly/channel Aftertouch and Program Change; original short word retained.
  Every discovered input opens independently, including the APC Key 25, with
  port-specific paths and reconnection scans. The original WinMM driver
  millisecond value is retained and aligned to the common monotonic clock.
- Windows GameInput controller discovery, generic axes/buttons, standardized
  gamepad sticks/triggers/button mask, and timestamped button transitions.
- Optional Orion 3.2.1 LeapC adapter, isolated from the common core. The HAND A/B
  schemas are identical and index-based; native hand/digit/bone data is copied.
  Two unmodified 640×240 IR views, distortion grids and source timestamps are
  copied into a bounded 16-pair history.
- Optional legacy Leap.dll recognizer alongside LeapC. It exposes original
  Swipe, Circle, Key Tap and Screen Tap events with native IDs, states,
  positions/directions and service timestamps in a bounded 1024-event history.
- Diagnostic restyled to a grayscale dark interface with the canonical logo
  displayed in grayscale while the source artwork remains unchanged.
- Source health exposes lifecycle, connection, frequency, age, errors, drops and
  latency when the backend provides it. The application starts all source families
  independently and shuts them down safely.

## Verification

| Check | Result |
|---|---|
| Windows Debug application build | PASS |
| Core-only build without Qt | PASS |
| Full CTest suite | 4/4 PASS (`core-foundation`, synthetic diagnostic, phase-2 acquisition, QML smoke) |
| Core-only CTest suite | 2/2 PASS |
| Pure acquisition cases | 6/6 PASS: OSC parsing, MIDI decoding, temporal frame lookup, audio retention, OSC UDP Learn/reconnect, indexed Orion mapping/native data |
| Physical camera | PASS: Q2n-4K Web Cam, 24 enumerated modes, explicit supported resolution/FPS selection, timestamped frames, preview and adapter reconnect |
| Physical microphone | PASS: Q2n-4K microphone, explicit preferred 48 kHz stereo format, raw PCM and adapter reconnect |
| Physical MIDI loopback | PASS: WinMM CC sent to the matching output and observed at registered input path |
| MIDI all ports | PASS: three inputs opened concurrently; loopback outputs A/B each delivered different CC messages to distinct per-port paths (the virtual loopback wiring crosses A and B). APC Key 25 opened; physical APC control movement was not exercised. |
| Physical Leap Motion Controller 1 | PASS: Windows USB device present, Orion 3.2.1 tracking frames received at about 115 Hz in the diagnostic, with measured latency around 12 ms; live hand ID, palm position, finger ID and public presence verified |
| Leap raw infrared | PASS: physical sensor delivered two 640×240 IR views from the same frame; both buffers and bounded native history checked. |
| Leap original gestures | PASS: live `swipe/update` and `key_tap/stop` events observed through the separate legacy adapter, with original Orion service microsecond timestamps. |
| Gamepad discovery and input | PASS after direct USB reconnection: Freaks and Geeks A11AGH1 appeared as Windows HID/GameInput controller (VID 1118, PID 654), 6 axes and 14 buttons. Live button transition events observed; source rate about 32 Hz during interaction. |
| Concurrent sources | PASS: camera, microphone, OSC and synthetic active together; stopping and reconnecting either device adapter left peers updating. Native diagnostic also showed Leap tracking and MIDI connected alongside them. |
| Physical USB hot-plug | PASS: Q2n-4K removed while monitoring; camera disconnected, synthetic peer kept updating; video and microphone resumed automatically after reconnect |
| Physical Leap hot-plug | PASS: Leap removed while monitoring; adapter disconnected, synthetic peer kept updating; new Orion tracking frames resumed automatically after reconnect |
| Native Windows QML smoke | PASS: source cards, camera preview, event and safe shutdown; capture inspected |
| Monochrome interface | PASS: native screenshot inspected; gray scale styling, compact outlined controls and signal registry visible; original logo shown with grayscale visual effect. |

Hardware acquisition was run **outside the execution sandbox**. Inside the
sandbox, Qt enumerated no camera and could not open the microphone (Qt OpenError);
the same binary passed outside it. No production fallback bypasses this OS access
restriction.

The optional manual hardware probes are
`inputhub-acquisition-tests --hardware`, `--midi-all`, `--leap-ir`,
`--leap-hardware`, `--live-controllers`, `--gamepad-live`, `--hotplug` and
`--leap-hotplug`. The two hot-plug modes require a person to disconnect and
reconnect the relevant USB device at the printed prompts; they are intentionally
outside unattended CTest.

## Limits and remaining hardware evidence

- Live Orion tracking was verified with the original Leap Motion Controller 1,
  including one real hand and USB removal/reconnection. The installed LeapC API
  does not expose the old high-level gesture events, so the separate Orion
  Leap.dll C++ API provides them. This requires the legacy runtime at execution.
- The additional full-hand plus IR probe timed out waiting for a hand during one
  unattended run; the IR-only hardware probe passed, and hand tracking had
  previously passed live. This was a human-presence condition, not an IR failure.
- GameInput did not enumerate the controller before the user reconnected it to a
  different direct USB port. Its button events passed afterward. Other USB ports
  and modes of this controller have not been characterized.
- The attached camera's Q2n-4K microphone was the only microphone enumerated
  during validation; an additional headset microphone was not visible to Qt.
- Physical USB removal/reconnection was verified for the Q2n-4K and Leap
  Controller 1. Other camera, microphone, tracking and MIDI models may expose
  different backend reconnect behavior.
- Camera frame drops are estimated from timestamp gaps and supported FPS; a
  device may internally discard frames without reporting them. The raw history
  is bounded; readers use timestamps/sequences and missed counts.
- The diagnostic UI is intentionally minimal. Perception, 50 ms image
  difference masks, semantic analysis, interaction/routing/outputs and project
  recording belong to later explicitly authorized phases.
