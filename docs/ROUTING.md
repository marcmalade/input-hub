# INPUT HUB — Phase 4 routing and outputs

The 22 `/ih/v1/interaction/<name>` signals are independent of sensor type.
Every interaction name has an inspectable `Policy` containing ordered candidate
paths, weights, freshness limit and one of manual, preferred, latest valid,
highest confidence, maximum, minimum, average or weighted blend. A missing or
stale candidate is excluded. If no candidate is valid, the interaction signal
is invalid; its numerical payload is not a substitute for a missing value.
`interaction::Engine::set_policy` changes all candidates and weights at runtime.
The Routes tab also cycles strategy and candidate priority for the current
session. Arbitrary new source paths, including discovered OSC or MIDI sources,
can be supplied without recompiling the engine.
Blend candidates should use compatible units/ranges; the policy does not
silently normalize unrelated physical quantities.

`routing::RouteConfig` connects an exact public source path through an ordered,
independently owned `Pipeline` to a bounded destination queue. Continuous
signals use the latest valid sample and stop on stale or invalid input. Discrete
events are read by sequence from the registry journal; original source time and
payload are preserved, and missed journal entries are counted. Rate limiting
may suppress excess event deliveries; smoothing, slew, integration and similar
continuous operations never reshape original discrete events. Route and
destination drops/errors are visible separately in the monitor.

The processors are `remap`, `invert`, `clamp`, `curve`, `dead_zone`, `smooth`,
`attack_release`, `threshold`, `hysteresis`, `gate`, `debounce`, `hold`,
`rate_limit`, `slew`, `quantize`, `sample_hold`, `derivative`, `integrate`,
`minimum`, `maximum`, `average`, `sum`, `weighted_mix`. They process doubles;
non-scalar source values are reported as an error. For `remap`, a/b are input
bounds and c/d output bounds. For `clamp`, a/b are limits. `curve` uses b as
exponent; `dead_zone` uses center a and radius b. `smooth` uses b seconds;
`attack_release` uses a/b seconds. `threshold` uses a; `hysteresis` uses a for
falling and b for rising. `gate` uses a as the required external input level,
with the first `inputs` path as gate. `debounce`, `hold`, `rate_limit`,
`sample_hold` use a seconds, and `hold` uses b as the low threshold. `slew`
uses a/b units per second down/up. `quantize` uses step a. `derivative` and
`integrate` use the original monotonic sample delta in seconds. Mixers take
`inputs` paths; `weighted_mix` gives the main input weight b and each extra
input its own weight. All route state resets when the app starts.

The default DATA routes are:

| Source | Destination |
|---|---|
| `/ih/v1/source/video/camera/motion/energy` | OSC `127.0.0.1:9010` with the same address |
| `/ih/v1/interaction/focus_x` | OSC `127.0.0.1:9011` with the same address |
| `/ih/v1/event/leap/orion/semantic/a/pinch_on` | WinMM Note 60, channel 1, 100 ms on the selected output port; 300 ms route rate limit |

All OSC values use 64-bit `d` arguments. MIDI quantization happens only at the
destination: Note and CC are 7-bit, Pitch Bend is 14-bit, Program Change is an
integer. Internal values remain double. WinMM output ports are listed by
`inputhub --list-devices`. Set `INPUTHUB_MIDI_OUT_PORT` to part of the desired
port name. By default, INPUT HUB chooses the first virtual loopback port; it
does not send to Microsoft GS Wavetable Synth by accident.

OSCQuery is available at `http://127.0.0.1:5678/`. `/?HOST_INFO` identifies
INPUT HUB and its default OSC port; browsing `/ih/v1/` exposes dynamically
registered paths, OSC type tags, descriptive names, available ranges/units and
current values. Invalid or never-observed values omit `VALUE`. OSCQuery is a
local read-only discovery service; UDP transmission alone cannot confirm that
an external receiver used a packet.

MEDIA outputs are separate from DATA routes. Five Spout DirectX 11 senders are
`INPUT HUB Camera`, `INPUT HUB Motion`, `INPUT HUB Foreground`,
`INPUT HUB Temporal 50ms` and `INPUT HUB Persistence`. The temporal 50 ms image
is the thresholded motion mask based on the nearest preceding frame around the
50 ms target; the actual delay depends on camera cadence. Foreground requires
background learning. Each sender owns its worker, DirectX context and status.
Only Windows Spout is implemented; a platform media adapter boundary is ready
for a future macOS Syphon implementation.

Use `--routing-config <json-file>` or `INPUTHUB_ROUTING_CONFIG` to load session
configuration before acquisition starts. The included
`docs/phase4-routing-example.json` shows a weighted Leap/camera focus policy,
custom OSC address, attack/release modulation, MIDI CC and a TouchDesigner
template. Supported template names are `generic_osc`, `resolume`, `madmapper`,
`ableton_live`, `bitwig`, `touchdesigner`. Templates generate editable starting
routes. Generic OSC uses public `/ih/v1/interaction/...` addresses; the OSC
software templates use example `/inputhub/...` addresses, so use the target
application's address mapping or OSC Learn to set actual addresses.
The Ableton Live and Bitwig templates produce MIDI CC 20/21/22 for focus X/Y
and energy, plus Note 60 for trigger, on a configured `port_name`/`channel`.
Other templates produce OSC starting routes with the configured `host`/`port`.
No vendor-specific behavior is embedded in the core.
Pass `--no-default-routes` with a configuration file to use only your routes;
otherwise custom routes augment the three defaults.

For a reproducible hardware check on the development workstation, run
`python scripts/phase4-live-probe.py` with the webcam, Leap and virtual MIDI
loopback present. It launches isolated OSC listeners and a separate Spout
receiver while INPUT HUB runs. `inputhub-midi-output-tests` exercises Note,
CC, Pitch Bend and Program Change over the local MIDI loopback. These scripts
are development checks; Python is not part of the final app runtime.
On the Q2n-4K development device, set `INPUTHUB_CAMERA_WIDTH=864`,
`INPUTHUB_CAMERA_HEIGHT=480` and `INPUTHUB_CAMERA_FPS=15` for the tested
low-bandwidth JPEG capture mode. Close other applications that still own the
camera, including background `WindowsCamera` processes, before the live probe.
The successful simultaneous Q2n-4K/Leap run used `QT_MEDIA_BACKEND=windows`
and placed the Leap on a separate direct PC USB port.
