# Phase 3 perception

The deterministic `inputhub-analysis` library is C++20 and has no Qt or device
dependencies. `inputhub-perception` borrows acquisition adapters and runs four
independent workers: video, PCM audio, indexed Leap hands and optional face
geometry. Each publishes through its own bounded 2048-entry channel. Exceptions
invalidate that worker without stopping peers. Preview images are immutable
snapshots; acquisition never waits for inference or rendering.

## Diagnostic use

Start INPUT HUB and use the Perception view. The Sources button opens adapter
health and lifecycle controls. Signal family buttons select video, audio, Leap,
face, grid or blobs. Each row shows value, original raw value where applicable,
validity, confidence, measured update frequency, age and 48 observed history
points. History is sampled by the 10 Hz UI, autoscaled and is not a recording.

Eight previews show original camera, approximate 50 ms change mask, persistence,
foreground, grid energy, audio spectrum, indexed hand geometry and optional
facial landmarks. The native camera preview retains color because color is input
data; controls and decoration use grayscale.

Learn Background averages 20 analysis frames and estimates per-pixel variance.
Keep the room still during this brief calibration. Foreground is invalid until
learning completes. Threshold controls change sensitivity. Grid choices are
3×3, 4×4 and 8×4. Changing profile/grid/threshold/flow resets video calibration;
disappearing grid cells remain discoverable but become invalid. Calibration is
saved with the project in the current release (it was session-local in phase 3).

## Profiles and time

Video analysis follows fresh available input frames by default. The optional
analysis-budget ceiling uses the rates below; it does not change acquisition.
See the French [tutorial](TUTORIAL.html#cadence) for the current controls.

| Profile | Maximum analysis size | Optional video ceiling | Leap target | Optional face target |
|---|---|---|---|---|
| ECO | 160×90 | 15 Hz | 50 Hz | 2 Hz |
| BALANCED | 240×135 | 25 Hz | 75 Hz | 5 Hz |
| FULL | 320×180 | 30 Hz | 100 Hz | 10 Hz |

Original aspect ratio is retained within these limits. Actual rates depend on
hardware and source cadence. Workers use wall-clock deadlines, independently of
UI. Acquisition formats/rates and MIDI/OSC input are unchanged. Audio uses a
1024-sample Hann FFT with a 512-sample hop at the native sample rate when spectrum
data or its preview is needed. Optional flow uses sparse 5×5 patches and a bounded ±3 pixel search.

Video comparisons retrieve historical frames by time, strictly before the
current frame. Targets are 16, 33, 50, 100 and 250 ms. The actual delay and
confidence are published for every target; a 25 Hz camera cannot provide true
16 ms samples. Confidence declines with distance from the requested offset.
The 50 ms mask uses luma, optional blur, absolute difference, threshold and
optional 3×3 morphology. Original frames remain in the acquisition ring.

PCM retains original bytes and receipt time; a separate first-sample estimate
accounts for queued bytes and sample rate. FFT results/events use their window's
last sample time. These estimates are not hardware audio timestamps. Onset is a
spectral transient detector, never a beat detector. Spectral descriptors become
invalid in silence instead of implying meaningful zero-frequency content.

Leap A/B remain indexed slots. Identity changes reset derivative/dwell state.
Positions preserve millimeters as raw values and normalize against the default
working volume x/z −300…300 mm, y 50…600 mm. Velocity/acceleration/jerk retain
physical units. Pinch/grab hysteresis thresholds are 0.75 on and 0.55 off. Dwell
requires speed below 30 mm/s within a 20 mm area for 0.7 seconds. Derived events
carry the analyzed native frame's common-clock receipt time; original service
timestamps and legacy recognizer events remain separately available. Derived
events have analysis-rate resolution and are not replacements for native events.

## Optional face geometry

Disabled by default. Enable FACE in the diagnostic or pass `--face`.
Run `scripts/fetch-face-models.ps1` and reconfigure CMake to build support on a
fresh checkout. ONNX Runtime 1.22.0 CPU loads dynamically; its absence leaves the
rest of INPUT HUB useful and displays a worker error. Set `INPUTHUB_FACE_MODELS`
to override the model directory. There is no Python runtime dependency.

The optional OpenSeeFace detector and smallest 66-landmark model run sequentially
with one CPU inference thread. One highest-confidence face is analyzed per frame;
there is no identity tracking. Eye aspect ratios produce openness and a blink
on reopening after a 50–600 ms closure. Mouth geometry produces openness,
mouth-open events and a smile-like shape amount. Yaw and pitch are approximate
2D ratios, not calibrated 3D angles; roll is an image-plane angle. No emotion,
identity, mental-state, gaze or psychological classification is performed.
Brief blinks can be missed at low inference rates. Lighting, occlusion, small
faces and viewpoint affect confidence. These are descriptive experimental
controls, not scientific measurements.

Model decoder conventions derive from OpenSeeFace revision
`50c09741897010faad721a218b2bbe14ecad6251`:
https://github.com/emilianavt/OpenSeeFace/tree/50c09741897010faad721a218b2bbe14ecad6251
The original BSD 2-Clause notice is in `third_party/OpenSeeFace-LICENSE.txt`.
ONNX Runtime: https://github.com/microsoft/onnxruntime/releases/tag/v1.22.0
Its MIT notice is in `third_party/ONNXRuntime-LICENSE.txt`.
Downloads are versioned and checked against SHA-256 hashes by the fetch script.

## Empirical descriptor boundaries

Maintenance IR processing reuses the deterministic video analyzer separately for
Leap stereo A/B, at `/ih/v1/source/leap/orion/infrared/a/` and `/b/`. It consumes
fresh immutable native IR images through the optional adapter and preserves their
receive/source timestamps and raw pixel ownership. Images retain native lens
distortion. IR image requests and processing follow selected data/previews;
hand semantics do not run merely because IR data is selected. The same profiles,
Grid/Flow permissions and .05…10 s exponential persistence duration apply.
Camera and each IR image have independent horizontal/vertical flips applied to
work images and previews, never to acquisition buffers. Changing persistence
does not reset the live trail. Still-image inputs have no invented frame cadence
or temporal events; static color/brightness/Grid can be reprocessed after flips.

Temporal ratios, complexity, flow, scribble, symmetry, clap and smile geometry
are explicitly empirical. Motion blobs are bounded geometric regions, not
people. Motion periodicity needs approximately 5–12 seconds of history and is an
approximate recurrence period, not musical BPM. Sparse optical flow has limited
displacement range and cannot measure depth. Background learning is best with a
fixed camera. No routing, interaction engine or media output is part of phase 3.
