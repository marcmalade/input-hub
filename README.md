<p align="center">
  <img src="docs/media/seventh-moon-labs.svg" width="324" alt="Seventh Moon Labs">
</p>

<h1 align="center">INPUT HUB</h1>

<p align="center">
  <strong>English</strong> · <a href="README.fr.md">Read in French</a> · <a href="#leap-motion-controller-1">Leap Motion setup</a> · <a href="#inputs-and-drivers">Other inputs</a>
</p>

<p align="center">
  <a href="https://github.com/marcmalade/input-hub/releases/download/v1.0.0/INPUT-HUB-1.0.0-win64-portable.exe"><img src="docs/media/download-en.svg" width="396" alt="Download INPUT HUB portable for Windows x64 without Orion"></a><br>
  <a href="https://s3.eu-west-1.amazonaws.com/downloads.ultraleap.com/software/tracking-software/3.2.1/tracking-software-windows-3.2.1.zip">Download Orion 3.2.1 for Windows (ZIP, 508 MB)</a> · <a href="#inputs-and-drivers">Inputs and dependencies guide</a><br>
  <a href="docs/TUTORIAL.en.md"><strong>Open the illustrated tutorial</strong></a>
</p>

<p align="center">
  <a href="https://github.com/marcmalade/input-hub/releases/tag/v1.0.0">Release notes in English</a> · <a href="docs/RELEASE_1.0.0.fr.md">Release notes in French</a>
</p>

**[Windows x64 portable (.exe)](https://github.com/marcmalade/input-hub/releases/download/v1.0.0/INPUT-HUB-1.0.0-win64-portable.exe) · v1.0.0 · 39 MB · Without Orion**

Move across the stage to pan a projection. Pinch two fingers to play a note. Sing into a microphone to change the opacity of a video layer.

INPUT HUB measures motion and sound, tracks hands and reads controllers. Pick a signal, set its range and send it to your music or video software over **OSC** or **MIDI**. Share the camera image or a motion mask through **Spout**.

## Screenshots

Click any image for the full-size view. The Leap IR panel shows a stereo test pattern.

<table>
  <tr>
    <td width="50%" align="center" valign="top"><strong>Route a signal</strong><br>
      <a href="docs/help/screenshots/workspace.png"><img src="docs/help/screenshots/workspace.png" width="100%" alt="Camera motion, audio peak and an OSC route with four video previews"></a></td>
    <td width="50%" align="center" valign="top"><strong>See where motion happens</strong><br>
      <a href="docs/help/screenshots/advanced-selected.png"><img src="docs/help/screenshots/advanced-selected.png" width="100%" alt="A test pattern, its motion mask and the energy of each grid cell"></a></td>
  </tr>
  <tr>
    <td width="50%" align="center" valign="top"><strong>Compare both Leap IR cameras</strong><br>
      <a href="docs/help/screenshots/round5-infrared.png"><img src="docs/help/screenshots/round5-infrared.png" width="100%" alt="Leap infrared A and B previews and the motion detected between frames"></a></td>
    <td width="50%" align="center" valign="top"><strong>Learn a performer’s range</strong><br>
      <a href="docs/help/screenshots/round5-auto.png"><img src="docs/help/screenshots/round5-auto.png" width="100%" alt="Microphone peak calibration with a learned maximum of 0.12 and a response curve"></a></td>
  </tr>
</table>

## Try your first route

1. Run `INPUT-HUB-1.0.0-win64-portable.exe`, extract it to an empty folder and open **`inputhub.exe`**. Keep the DLLs and subfolders beside `inputhub.exe`.
2. Click **Synthetic demo**. Watch the sine wave in the inspector, then open **Monitor out** to see the outgoing value.
3. On the same PC, set an OSC receiver such as [TouchDesigner’s OSC In CHOP](https://docs.derivative.ca/OSC_In_CHOP) to UDP port **9010**. Look for `/ih/v1/source/synthetic/a/sine` from `127.0.0.1`. The [sample project](docs/phase5-demo.ihub) uses the same address and port.
4. To try a physical source, open **Project inputs** and enable **Audio in**. Select the microphone’s **peak** signal, click **Auto · learn highest**, play the loudest passage, then click again to keep the peak. Choose **Send selected signal to OSC** and watch the new channel in the receiver.

## What you can build

| Setting | Mapping to try |
| --- | --- |
| Live visuals | Divide a camera feed into a 4×4 grid. Map the energy of each cell to a tile in TouchDesigner. A dancer can light up one part of the projection at a time. |
| Electronic music | Use the height of your palm to open a filter via MIDI CC. Map a pinch to a note, then use a pad on the APC Key 25 to trigger the next scene. |
| Interactive installation | Learn the empty room with **Learn background**. Send the foreground mask through **Spout** and use motion energy over **OSC** to control the opacity of a second layer. |
| Rehearsal | Record a performer’s signals as `.ihrec`. Loop the same phrase while adjusting a response curve, then save the routes and calibration in an `.ihub` project. |

## How a pinch becomes a note

On the test rig, the Leap delivered **eight to nine tracking frames** for every webcam frame on average. A filter needs the latest position. A synthesizer needs the instant the fingers meet. INPUT HUB timestamps both streams on a shared clock and keeps a separate event journal. You can smooth the palm’s trajectory and still keep the original timestamp of `pinch_on`.

In [one ten-second hardware test](docs/PHASE_4_VALIDATION.md), the **Zoom Q2n-4K** delivered about **12.6 frames/s** and the **Leap Motion Controller 1** delivered about **106.8 tracking frames/s**. During those same ten seconds:

| From the performer | At the receiving end |
| --- | --- |
| Webcam motion | **114 OSC packets** reached the local receiver. |
| Thumb and index finger meeting | The virtual MIDI port received note-on and note-off messages for **note 60**. |
| Motion mask from the webcam | INPUT HUB sent **114 Spout frames**. A separate application read the texture pixels. |

The test also exposed a problem. The original controller detected extra transitions during two deliberate pinches. The test recorded 20 route updates and 40 MIDI sends. The default MIDI route in `--live` now spaces triggers by at least 300 ms. The event journal keeps every original transition.

A [35-second test](docs/PHASE_6_VALIDATION.md) ran the webcam, headset mic, MIDI input, gamepad and Leap together. An OSC receiver counted **5,737 packets** after routing, and the Spout receiver resumed reading pixels after a restart. The focus and MIDI CC signals came from test generators.

## Leap Motion Controller 1

> The portable .exe omits the Orion DLLs. You only need this section for the original Leap Motion Controller.

**[Orion 3.2.1 for Windows · official ZIP](https://s3.eu-west-1.amazonaws.com/downloads.ultraleap.com/software/tracking-software/3.2.1/tracking-software-windows-3.2.1.zip)** (508 MB) · [Ultraleap version list](https://www.ultraleap.com/downloads/leap-controller/)

For the original Leap Motion Controller, the tested setup uses **Orion 3.2.1** for USB tracking and the matching x64 libraries. The archive contains both the installer and the SDK.

1. Extract the Ultraleap ZIP. If Orion 3.2.1 is already working, keep that setup. For a fresh install, run `Leap_Motion_Orion_Setup_win_3.2.1.exe` and check that the Orion service sees your hand.
2. Close INPUT HUB. From `LeapSDK/lib/x64/`, copy **`LeapC.dll`** and **`Leap.dll`** next to `inputhub.exe`. LeapC provides tracking and infrared frames. Leap.dll provides legacy gestures such as swipe and key tap.
3. Restart INPUT HUB. Open **Project inputs**, switch on **Leap Motion in** and move your hand above the controller. Check that the palm coordinates change in **Signals**.
4. For stereo infrared, allow images in the Orion control panel. Enable **Leap IR cameras · A / B** and click **Open IR images**. IR A/B are camera views. HAND A/B are tracking slots.

**Tracking works but the images are blank?** Check the image permission and open an IR preview to request frames. If the webcam and Leap compete for USB bandwidth, the [tested setup](docs/PHASE_4_VALIDATION.md) used separate direct USB ports. See [DLL paths and project overrides](docs/THIRD_PARTY.md#optional-leap-setup).

### Two signals to try

- **MIDI filter** · Select vertical palm position, learn its range and click **Send selected signal to MIDI**. Assign that CC to cutoff in your synthesizer.
- **Infrared motion** · With the IR previews open, move one hand across both lenses. Compare the A and B motion curves. The previews preserve the original lens distortion.

[Hand tracking and gestures](docs/PHASE_2_VALIDATION.md) · [Stereo IR test](docs/CORRECTIONS_2026-10-04_ROUND5.md) · [Dependencies and licenses](docs/THIRD_PARTY.md)

## Inputs and drivers

[Leap Motion Controller 1 setup](#leap-motion-controller-1) · [Device tests](docs/PHASE_2_VALIDATION.md)

Enable the sources you need under **Project inputs → Inputs**. The portable app includes Qt, multimedia plugins and the Visual C++ runtime. A webcam, a video file or the built-in demo is enough to get started.

| Input | What to set up on Windows | First signal to check |
| --- | --- | --- |
| [Zoom Q2n-4K](https://zoomcorp.com/en/us/video-recorders/video-recorders/q2n-4k-handy-video-recorder/q2n-4k-support/) or a USB webcam | Select **WEBCAM** on the Zoom. The [Zoom driver list](https://zoomcorp.com/en/us/Product_Driver/) specifies the standard Windows driver for this model. Allow [desktop camera access](https://support.microsoft.com/en-us/windows/privacy/windows-camera-microphone-and-privacy). | **Video / Camera in** → open the preview and move across the frame. Watch motion energy rise. |
| Headset mic, Q2n-4K mic or audio interface | Allow [microphone access for desktop apps](https://support.microsoft.com/en-us/windows/privacy/windows-camera-microphone-and-privacy). Select the recording device in Windows. For a dedicated interface, follow the manufacturer’s driver instructions. | **Audio in** → speak into the mic. Check peak and RMS before learning the range. |
| [Akai APC Key 25](https://support.akaipro.com/en/support/solutions/articles/69000802493-akai-pro-windows-11-compatibility) or another MIDI controller | Connect the USB controller and check its Windows MIDI input port. INPUT HUB opens available WinMM inputs. | **MIDI / CC in** → **MIDI Learn** → turn a knob. Look for its port and CC number. |
| Freaks and Geeks A11AGH1 or a Windows gamepad | Check axes and buttons in `joy.cpl`. The app uses the [Microsoft GameInput runtime](https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/input/overviews/input-faq). If the runtime is missing, Microsoft documents `winget install Microsoft.GameInput` from an elevated terminal. | **Gamepad in** → move one stick, then press a button. Check the continuous axis and the button event separately. |
| OSC from a phone, tablet or another computer | Send OSC over UDP to the PC’s IP address on port **9000**. On the same PC, use `127.0.0.1`. | **OSC in** → **OSC Learn** → move a control. Its address appears in the signal list. |
| Video or still image | Choose **Load video / image…** in **Project inputs**. A file uses the camera slot. Choose a mode under **Webcam format** to return to the webcam. | Play a clip for motion, or load a still for brightness, colour and grid cells. |

The [device report](docs/PHASE_2_VALIDATION.md) records 6 axes and 14 buttons on the gamepad. The APC Key 25 port opened during testing. The MIDI message test used a loopback port. To inspect the devices Windows exposes to INPUT HUB, run `.\inputhub.exe --list-devices --list-device-modes` in the extracted folder.

## Connecting other software

- **OSC** · Enter the receiver’s IP address and UDP port. For a first test, use **127.0.0.1:9010** and [OSC In CHOP](https://docs.derivative.ca/OSC_In_CHOP). Browse [OSCQuery](docs/ROUTING.md) at `http://127.0.0.1:5678/` to inspect signal paths and values.
- **MIDI** · Choose a hardware output or a virtual port shared with your music software. [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) is one option for a local connection. Select the same port in both apps and map a CC to a parameter.
- **Spout** · Use a [Spout receiver](https://spout.zeal.co/index.html) on the same Windows PC to pick up `INPUT HUB Motion` or `INPUT HUB Foreground`. A DirectX 11 session is required for these textures. The portable includes the sender.

**Live routing example.** The [routing guide](docs/ROUTING.md) maps `/ih/v1/event/leap/orion/semantic/a/pinch_on` to MIDI note 60. For a camera-only route, select `/ih/v1/source/video/camera/motion/energy` and send it to your OSC receiver.

## Guides and source

[Hardware-free project](docs/phase5-demo.ihub) · [Routing example](docs/phase4-routing-example.json) · [Record and replay](docs/PHASE_5_FORMATS.md) · [Headless mode](docs/HEADLESS.md) · [Build guide](docs/DEVELOPMENT.md) · [Third-party notices](docs/THIRD_PARTY.md)

Read the [illustrated tutorial](docs/TUTORIAL.en.md) in English or open **Help / Tutorial** for the offline French edition. The [user guide](docs/USER_GUIDE.md) covers calibration, device selection and troubleshooting in French.

<details>
<summary><strong>Build, diagnostics, routing and session reference</strong></summary>

The following commands are for building from source. For the portable release, start with the [first route](#try-your-first-route).

### Build on Windows

Requirements: CMake 3.24+, a C++20 compiler, Windows SDK, Qt 6.8+ with Quick,
QuickControls2, Multimedia and Network. The verified local toolchain and hardware
are documented in `docs/PHASE_2_VALIDATION.md`. Python can fetch development SDKs
and run the optional live probe; neither executable uses Python.

On Windows, run `./scripts/fetch-spout.ps1` before configuring the phase-4 UI.
It downloads the pinned Spout 2.007.017 development SDK, checks SHA-256 and keeps
it under ignored `.deps/`. The original license is in
`docs/third_party/Spout2-LICENSE.txt`.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 `
  -DCMAKE_PREFIX_PATH="$PWD/.deps/Qt/6.8.3/msvc2022_64"
cmake --build build --config Debug -- /m:1 /nr:false
$env:PATH = "$PWD/.deps/Qt/6.8.3/msvc2022_64/bin;$env:PATH"
ctest --test-dir build -C Debug --output-on-failure
& ./build/Debug/inputhub.exe
```

Use `-G "Visual Studio 17 2022"` with Visual Studio 2022. A serial MSBuild invocation
avoids named-pipe restrictions in the local execution sandbox.
`scripts/run-diagnostics.ps1` starts the local development build with its Qt paths.

To prove core independence, build without Qt:

```powershell
cmake -S . -B build-core -DINPUTHUB_BUILD_UI=OFF
cmake --build build-core --config Debug -- /m:1 /nr:false
ctest --test-dir build-core -C Debug --output-on-failure
```

For a single-configuration generator, pass `-DCMAKE_BUILD_TYPE=Debug`.
The Windows MIDI adapter uses WinMM and opens all available inputs when enabled.
The gamepad adapter uses Windows GameInput. If the local Orion 3.2.1 SDK is
found, CMake enables the LeapC hand/infrared adapter and the separate legacy
Leap.dll gesture recognizer. The legacy DLL is copied next to the development
executable and delay-loaded; a missing SDK does not prevent the other sources
from starting. Set `INPUTHUB_LEAPC_DLL` when the LeapC runtime is elsewhere.

### Diagnostic use

Run `inputhub --list-devices` to inspect Qt camera and microphone IDs/modes and
Windows MIDI input indices and GameInput controllers. Fresh desktop projects
start with inputs off and a **Project inputs** chooser. **Synthetic demo** enables
test generators; `--live` is the development mode for the available real adapters.
Video and audio select default devices;
OSC listens on UDP port 9000; MIDI listens to all input ports. Unavailable devices
remain visible with an error and retry automatically. Stop or reconnect one source
from the diagnostic without stopping the others. The camera preview shows raw
acquisition frames; the separate Perception view shows derived analysis.

Programmatic `Source::configure` accepts `device_id`, camera `width`/`height`/`fps`,
microphone `sample_rate`/`channels`, OSC `port`/`bind_address`, MIDI `device_index`,
and Orion `dll_path`. Configure before start. The camera stores an independent
`analysis_width`/`analysis_height` setting.
`LeapOrionSource::latest_native_image()` and `image_history()` expose bounded
copies of the two original IR views and their distortion grids. The legacy
adapter retains up to 1024 native swipe, circle, key-tap and screen-tap events
with service timestamps. Phase-4 routes can send their derived signals to
TouchDesigner over OSC or MIDI without requiring TouchDesigner in INPUT HUB.

`TemporalVideoBuffer::shifted` retrieves by timestamp, including the required
50 ms offset. `AudioSource::raw_since` and `OscSource::raw_since` expose bounded
original input histories and missed counts.

`inputhub-diagnostic` is a short hardware-free console acceptance check. It is
not the project-driven `inputhub --headless project.ihub` mode.

See `docs/ARCHITECTURE.md`, `docs/PUBLIC_API.md`, `docs/ROUTING.md`,
`PROJECT_STATUS.md` and the unchanged `docs/INPUT_HUB_CODEX_MASTER_COMMAND.md`.

### Perception

Use ECO / BALANCED / FULL to choose the work-image resolution and Leap/Face
budgets. Video analysis follows fresh input frames by default; the optional
analysis ceiling adds the profile's 15/25/30 Hz limit. Source acquisition is
independent. Learn Background calibrates 20 stable frames. FACE and FLOW are
optional toggles. See `docs/PERCEPTION.md` for algorithms, validity, timing,
limitations, calibration and optional model installation.

For practical live use, build and launch Release:

```powershell
cmake --build build --config Release -- /m:1 /nr:false
./scripts/run-diagnostics.ps1 -Configuration Release
```

Additional checks: `inputhub-analysis-tests`, `inputhub-perception-tests`,
`inputhub-perception-tests --face-models`, and
`inputhub-analysis-tests --benchmark`. `inputhub --perception-probe --profile 1
--face` runs a 15-second live diagnostic and prints per-source rates, errors,
rejections and CPU usage. It is a development test, not project-driven headless mode.
Phase-3 validation evidence is in `docs/PHASE_3_VALIDATION.md`.

### Interaction, routing and outputs

The Routes tab shows live input, processed and output values, update rates,
errors, destination status, media senders and the 22 sensor-independent
interaction policies. Policies can be cycled and candidate priority rotated for
the running session. `--routing-config docs/phase4-routing-example.json` loads
additional policies, routes, processors, destinations and templates at startup.
This file remains a session input; editable `.ihub` projects are described below.

With `--live`, the default routes send webcam motion energy to OSC UDP 9010, interaction focus_x to a second
OSC UDP 9011, Leap HAND A pinch-on to MIDI Note 60, OSCQuery HTTP on localhost
5678, and five named Spout senders. Set `INPUTHUB_MIDI_OUT_PORT` to part of an
output-port name; when unset, the first virtual loopback port is preferred.
No receiver is required to start the app; destination health distinguishes a
sent UDP datagram from a confirmed remote receiver. See `docs/ROUTING.md` for
the exact paths, JSON format, processor parameters and limitations.
Use `inputhub --list-devices --list-device-modes` to inspect camera formats.
The optional `INPUTHUB_CAMERA_WIDTH`, `INPUTHUB_CAMERA_HEIGHT` and
`INPUTHUB_CAMERA_FPS` environment variables select an acquisition mode;
the matching JPEG format is preferred when available to reduce USB bandwidth.
For the tested Q2n-4K, `864`, `480` and `15` with
`QT_MEDIA_BACKEND=windows` select the validated mode. The test used separate USB ports for the webcam and Leap.

### Creative workspace, projects and replay

The default view guides you from **Sources** to **Signals** to **Routes &
Outputs**. Click a signal to inspect its live value and recent history, then
send it to OSC or MIDI CC. OSC/MIDI Learn selects the next incoming control.
Room, microphone, Leap and generic range calibration live in the inspector;
the advanced monitor remains available from the header. The interface uses a
monochrome dark palette and the user-supplied Seventh Moon Labs logo, updated
on 2026-10-03. Starting without arguments opens **Project inputs** with all
sources off. Select inputs/analyses, processing profile, Essential/Full grid/blob
data and 5/15/30 preview FPS, then save these choices in the project. The live
source and signal lists preserve scroll positions while values change.

Start without activating hardware:

```powershell
& ./build/Release/inputhub.exe --demo --project docs/phase5-demo.ihub
```

The on-screen project path accepts `.ihub` JSON files. The session path accepts
`.ihrec` JSON Lines recordings. Record, stop, load, play, pause, seek, adjust
speed or loop from the bottom bar. Playback uses the same public signal paths
as live sources while the physical adapters are stopped in software. The
[format and workflow guide](docs/PHASE_5_FORMATS.md) describes the files,
calibration and limits. No Python or TouchDesigner runtime is required.

</details>
