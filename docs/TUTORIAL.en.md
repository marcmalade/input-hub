# INPUT HUB — Illustrated tutorial

[Back to the README](../README.md) · [Lire en français](TUTORIAL.fr.md)

Send your first OSC signal from a webcam or a video file. To try it without hardware, use **Synthetic demo**. Click any screenshot to enlarge it. The screenshots show INPUT HUB running with test video and validation data.

## Contents

1. [First project](#first-project)
2. [Signal selection](#signal-selection)
3. [Calibration and response curves](#calibration-and-response-curves)
4. [Video frame rates and profiles](#video-frame-rates-and-profiles)
5. [Grid zones](#grid-zones)
6. [Optical Flow](#optical-flow)
7. [Other video measurements](#other-video-measurements)
8. [Audio levels and events](#audio-levels-and-events)
9. [Leap Motion and controllers](#leap-motion-and-controllers)
10. [OSC and MIDI outputs](#osc-and-midi-outputs)
11. [Projects and playback](#projects-and-playback)
12. [Troubleshooting](#troubleshooting)

## First project

### How a signal reaches your software

- **Input** supplies a webcam image, video file, microphone signal, Leap data, MIDI, OSC or gamepad messages.
- **Analysis** extracts measurements such as audio peak, motion energy or activity in a grid cell.
- **Signal** identifies one channel by a path such as `/ih/v1/…`. Each channel has its own controls.
- **Route** sends a processed signal to an OSC address or a MIDI control. Previews and Spout carry images separately.

### Send camera motion to OSC

1. Open **Project inputs → 1 · Inputs**. Enable **Video / Camera in** for a webcam or choose **Load video / image…**. Loading a video enables the input and analysis automatically.
2. In **2 · Video analysis**, start with **BALANCED** and **Cadence · follow input frames**. Leave Face and Optical Flow off if you only need motion energy and presence.
3. Click **Done**. In **Signals**, click **Show all data** if the list is filtered. Choose **All sources** and clear the search box.
4. Search for `motion/energy`, check the video channel and click its name or **Edit**.
5. Move in front of the camera or play the clip. Click **Normalize observed range** or enter a known range. Adjust smoothing and the response curve.
6. In **Routes & Outputs**, enter the receiver’s numeric IP address and listening port. For another application on the same PC, use `127.0.0.1`.
7. Click **Send checked data**. Open **Monitor out** and watch the outgoing value rise and fall as the scene changes.
8. Click **Hide unselected data** to shorten the lists. Save the project with **Save…**.

[![Creative workspace with selected signals and Grid and Flow previews](help/screenshots/workspace.png)](help/screenshots/workspace.png)

*In Creative, select the signals on the left and compare local motion in Grid with the overall direction in Flow.*

### Try it without hardware

Click **Synthetic demo**, check a sine wave, open **Edit** and send it over OSC. You can also replay a recorded session to prepare mappings without a sensor.

## Signal selection

Check a channel in **Signals** to keep it in your project. You can combine an audio peak, video `motion/energy` and several Grid cells in one selection.

| Control | Effect |
| --- | --- |
| Show all data / Hide unselected data | Switch between the full catalogue and checked signals. Creative, Advanced monitor and Monitor out share this setting, including route lists. |
| All sources / source family / search | Narrow the current view. An empty list can mean that none of the checked channels matches the filter. |
| Fold · enabled sources | Show only active input adapters. Each adapter can supply multiple signal channels. |
| Analyze / publish only needed data | Limit work to selected signals, enabled routes and open previews. Browsing the full catalogue keeps this optimisation active. |
| Technical | Show diagnostic data such as dimensions and counters. Checked technical signals stay visible in the selected view. |

### Pause or remove a route

Unchecking a signal **pauses its existing routes**. Choose **Show all routes** to see **PAUSED**. Check the signal again to resume. Packets already handed to a destination can finish sending. To delete a route, click **×** in Active routes.

**Send selected signal** checks the channel automatically. When you load an older project, INPUT HUB selects the channels of its active routes and keeps disabled routes off.

### Recover an empty list

1. Click **Show all data**.
2. Choose **All sources** and clear the search, or select a specific family.
3. Check the channels you need, then click **Hide unselected data**.
4. Create at least one route for any channel you want to see in **Monitor out**.

You can always reopen **Project inputs** to enable a hidden adapter.

[![Data options for filtering, analysis and refresh rates](help/screenshots/data-options.png)](help/screenshots/data-options.png)

*Set the preview refresh rate and output rate separately from the signal selection.*
[![Advanced monitor showing selected channels](help/screenshots/advanced-selected.png)](help/screenshots/advanced-selected.png)

*Advanced monitor uses the same selection.*

## Calibration and response curves

Click **Edit** in Signals or Monitor out, or **Controls…** in the inspector. Check the name and path at the top. Each path stores one set of controls shared by **all its OSC and MIDI routes**.

Processing order: **range and normalisation → clamp → gain → clamp → curve → invert → smooth → gate → final clamp**. You can always inspect the original RAW value and acquisition timestamp.

### Learn the highest value

1. Select a numeric signal and open **Controls…** or **Edit**.
2. Click **Auto · learn highest**. The button changes to **Auto ● learning · click to keep** and shows the peak and sample count.
3. Speak, move or operate a controller over the range you want to use. Learning continues until you stop it. It includes accepted, valid numeric samples between screen refreshes.
4. Click **Auto** again. The learned peak takes effect immediately on all routes for that signal. Positive inputs use 0 to peak and signed inputs use −peak to +peak. Your output range stays at 0…1 or −1…+1.
5. Save your project. Higher peaks will clip until you recalibrate.

For example, a peak of 0.12 immediately followed by 0.01 sets the maximum to 0.12. An input of 0.06 then gives 0.5 before gain, curve or gate. If all samples are missing, invalid or zero, you keep the previous range.

Auto works on numeric channels. For vectors, choose a numeric component. Each channel can learn separately. Return to each one to stop learning. Loading a project cancels any active learning.

[![Auto learning with a peak of 0.12](help/screenshots/round5-auto.png)](help/screenshots/round5-auto.png)

*A software test signal reaches 0.12. The peak is still visible after the input drops.*

### Other ways to set the range

- **Normalize observed range** uses recent history and the latest valid sample. It maps 0…peak to 0…1, or −peak…+peak to −1…+1 for signed amplitudes.
- **Input minimum / maximum** and **Apply range** let you reproduce an exact calibration. With limits of 0 and 0.08, an input of 0.02 becomes 0.25 before other processing.
- **Learn range · 3 s** samples valid values for three seconds, then fixes the range.
- **Output range** selects 0…1 or −1…+1. Use signed output for direction, balance, X/Y velocity or pitch bend.
- **Normalization OFF** skips remapping. Output limits still apply.

Learning an input range preserves the output range. If the level changes, click **Normalize** again or adjust the limits. A valid constant zero stays at zero.

### Gain, curve and inversion

| Setting | Response |
| --- | --- |
| Gain 0…4× | Amplify or attenuate. Reduce gain if the output clips too soon. |
| Curve < 1 | Lift small movements. With exponent 0.5, 0.25 becomes 0.50. |
| Curve = 1 | Linear response. |
| Curve > 1 | Reserve the upper range for larger gestures. With exponent 2, 0.50 becomes 0.25. |
| Invert | Swap 0 and 1 on a unipolar range, or reverse the sign on a bipolar range. |

The curve preserves the sign before inversion. The editor plots the static response. Watch **Monitor out** to see smoothing over time.

### Smoothing and noise gate

**Smooth** sets the response time in seconds. Try 0.05–0.20 s to reduce jitter or 0 for an immediate response. Longer times add delay. Smoothing follows sample timestamps and waits for fresh input during **HELD**.

**Noise gate** sends a valid zero when the absolute smoothed value falls below the threshold. At 0.10, a value of 0.04 becomes zero and 0.20 passes. The route stays active. The gate has no hysteresis. If the output flickers near the threshold, adjust it or add smoothing.

Discrete events keep their original timestamps and bypass gain, curve, smoothing and gate. For text and vectors, select a numeric channel for processing. **Reset this data** restores the settings for the current path and keeps its alias and routes.

[![Signal editor showing range, gain, curve and gate](help/screenshots/data-editor.png)](help/screenshots/data-editor.png)

*Try an input of 0.02 over 0…0.08 with gain 2 and exponent 0.5. The result is about 0.707. A gate of 0.8 brings it to zero.*

## Video frame rates and profiles

**Capture** receives frames from a camera or file. **Analysis** computes signals from available frames. **Previews** refresh the display. Continuous OSC controls have their own rate limit.

### Follow the input

Every profile defaults to **Cadence · follow input frames**. Analysis uses incoming timestamps. A 12 Hz camera stays at 12 Hz and a 25 Hz clip keeps its timing. Under load, analysis takes the newest available frame while capture continues. It skips older frames and never interpolates missing ones.

Compare **Input … Hz → analysis … Hz** to see how much work the computer is handling at that moment.

### Choose a profile

| Profile | Working image | Leap semantics | Face | Optional video ceiling |
| --- | --- | --- | --- | --- |
| ECO | 160×90 | 50 Hz | 2 Hz | 15 Hz |
| BALANCED | 240×135 | 75 Hz | 5 Hz | 25 Hz |
| FULL | 320×180 | 100 Hz | 10 Hz | 30 Hz |

Try ECO for broad regions or global energy. FULL gives more spatial detail for small cells. Profiles preserve the webcam format and RAW timestamps. FULL still respects which analyses you enable and request.

**Cadence · analysis budget ceiling** reduces CPU use by limiting analysis to the rate in the last column. A slower input still sets the pace. The camera or video file keeps its original frame rate.

### Reduce CPU use

1. Turn off unused inputs and analyses.
2. Keep **Analyze / publish only needed data** on and check only the channels you need.
3. Close unused previews. An open preview can request analysis even without a route.
4. Disable Face and Optical Flow if you do not use their measurements.
5. Try FULL → BALANCED → ECO while checking whether small areas still respond.
6. If needed, enable the analysis ceiling and reduce Preview FPS or the OSC limit.

[![Video analysis profiles and cadence controls](help/screenshots/video-analysis.png)](help/screenshots/video-analysis.png)

*Compare input and analysis rates before enabling the optional ceiling.*

### Flip images and adjust persistence

Open **Project inputs → 2 · Video analysis → Image orientation**. Set **Flip horizontal** or **Flip vertical** independently for the camera or file, Leap IR A and Leap IR B. Previews, coordinates, Grid cells and flow directions follow the orientation. RAW pixels and timestamps keep their original values. Changing orientation clears the camera background reference. Run **Learn background** again if you use it.

Set **Persistence decay** with the slider or enter 0.05–10 seconds. This is the exponential decay time for video and infrared trails. With no further activity, about 37% remains after one interval and 5% after three. Changes take effect on the next fresh frame and preserve the current trail. Each signal has its own **Smooth** setting. **HELD** concerns missing input.

[![Image orientation controls and persistence decay slider](help/screenshots/round5-analysis.png)](help/screenshots/round5-analysis.png)

*Choose a separate orientation for each image and a shared decay time for the trails.*

## Grid zones

Use **Grid** to turn different parts of a frame into independent controls. For example, movement on the left can change brightness while movement on the right adjusts a filter.

In **Project inputs → Video analysis**, choose **3×3** (9 cells), **4×4** (16) or **8×4** (32). Rows and columns start at zero in the upper left. Paths follow `…/grid/row/column/measurement`. The top-left cell’s motion energy is `/ih/v1/source/video/camera/grid/0/0/energy`.

| Measurement | What it tells you |
| --- | --- |
| energy | How much the cell changed. A moving object and a lighting change can both contribute. |
| presence | Whether movement in the cell meets the analysis threshold. |
| persistence | A fading trace of recent activity. |
| luma / color | Brightness and colour. Select colour details only when needed to save processing time. |

### Map two zones to two controls

1. Enable **Video / Camera in**, choose **4×4** and keep **Grid / Blobs allowed** on.
2. Click **Select cell energies** to check every energy channel. Sending starts when you create routes.
3. Show all data in **Signals** and search for `grid/`. Keep two energy channels checked, or use **Clear cells** and select two.
4. Click **Edit** for each cell. Set individual ranges and gates to make one area more sensitive than the other.
5. Click **Send checked data**. Each cell has its own OSC address.
6. Open **Grid** and **Monitor out**. Move in one zone at a time and compare the highlighted cells with the values sent.

Changing grid size changes the area each path covers. INPUT HUB clears the Grid selection and pauses the old routes. Select the cells and check their mappings again. A **HELD** value can still refer to the previous geometry.

**Grid / Blobs allowed** permits both analyses. With selective processing enabled, a Grid signal or preview requests the cells. Blobs run on a separate request. Grid alone cannot identify or count people.

[![Workspace showing the Grid preview alongside outgoing data](help/screenshots/workspace.png)](help/screenshots/workspace.png)

*Use the shades and numbers in Grid to locate activity. Choose outputs in Signals.*

## Optical Flow

**Optical Flow** estimates which way details move between frames. INPUT HUB matches small textured patches at reduced resolution against a frame roughly 50 ms earlier. Results describe apparent movement in the image. Physical depth requires a different measurement.

Enable **Video / Camera in** and video analysis. In **Project inputs → Video analysis**, enable **Optical Flow allowed**, then click **Select Flow X / Y** or check individual channels. Selecting Flow data or opening the Flow preview requests the analysis.

| Signal | Interpretation |
| --- | --- |
| flow/x, flow/y | Average displacement per second as a fraction of image width or height. Positive X points right and positive Y points down. Use −1…+1 to preserve direction. |
| speed | Magnitude of the average displacement. Calibrate its range separately. |
| direction | Angle in radians. Check validity when movement is weak. |
| coherence | High when local patches travel in similar directions. |
| rotation | Signed apparent rotation around the image centre. |
| expansion / contraction | Apparent outward or inward movement in the image. These estimates have no metric distance scale. |

### Choose the right motion signal

**Motion energy** measures how much the picture changes. **Optical Flow** estimates where features move. Leap gesture **flow** describes hand motion. **Interaction/flow** depends on the selected source policy.

### Check tracking quality

Try moving a textured object slowly across a stable background. A dark or uniform surface, weak contrast or large jumps can defeat the local search. Opposing movements can cancel out. Look at **coherence** or use **Grid** for local activity. Moving the camera makes the background appear to move.

The Flow preview shows one overall arrow and X/Y values. Check validity and confidence when **HELD** appears, since a previous output can remain visible after tracking fails.

[![Flow preview with the direction arrow and X and Y readings](help/screenshots/workspace.png)](help/screenshots/workspace.png)

*Move first to the right, then down. Watch which component becomes positive.*

## Other video measurements

### Frame differences and the motion mask

The analysis uses timestamps to find an earlier frame close to 16, 33, 50, 100 or 250 ms ago. **The number of frames in 50 ms depends on the source.** Look at `actual_delay` for the available interval. A slow camera provides fewer choices.

The motion mask thresholds the difference and removes small artefacts. Lighting changes, automatic exposure, noise and camera movement can all trigger activity.

### Where and when motion happens

- **motion/energy** measures overall change. **occupancy** is the active fraction of the frame.
- **presence** detects motion above the criteria. A person standing still may stop triggering it.
- **centroid X/Y** locates the centre of activity. **spread** measures its extent and **balance X/Y** gives a signed comparison between sides.
- **stillness** estimates low activity. **onset** fires once when activity starts.

### Time windows and persistence

Set **Project inputs → Video analysis → Persistence decay** to 0.05–10 s to control how long a trail fades. Compare **fast**, **medium** and **slow** windows to distinguish brief changes from gradual ones. Variance and complexity depend on content and frame rate. Calibrate them against the movement you want to use.

### Background and foreground

Keep the scene stable while **Learn background** builds a reference over 20 frames. Anything that differs from that reference can remain in the foreground even after it stops moving. Save the calibration in your project. Learn it again after changing the viewpoint or analysis resolution.

### Blobs

The analysis tracks a limited number of connected regions in the mask. Read presence, position, size, area, speed and age. One person can produce several regions and several people can merge into one. Region indices can change over time.

### Scene colour and moving colour

Scene averages cover RGB, luma, contrast, saturation and warmth across the frame. **moving/…** uses just the moving region. Without a valid region the channel becomes invalid. **HELD** may still show the last colour.

### Periodicity

A clear repeated pattern in the energy history lets the module estimate regularity, irregularity, period and pulse. Allow enough repetitions before using the result. Use a dedicated clock for precise tempo.

### Face

When models are available, optional face analysis uses landmarks to estimate presence, position, size, head pose, eye and mouth opening, blinking and smile geometry. Check visibility and confidence. The measurements describe geometry and give no identity or emotion classification. Face runs at a lower rate to save CPU.

## Audio levels and events

Enable **Audio in** in **Project inputs** to start capture and analysis. Audio sampling and signal updates run independently of video FPS.

| Signal | When to use it |
| --- | --- |
| peak | Catch short amplitude peaks. It responds faster to transients than RMS. |
| RMS / energy | Follow the average level or energy of a block for steadier control. |
| low / mid / high | Respond to individual frequency bands. Spectral analysis can require an FFT. Select just the bands you use. |
| centroid / rolloff | Track spectral distribution in Hz. Calibrate a suitable frequency range before mapping to 0…1. |
| flux / transient / crest | Measure changes and short peaks. Each has a different scale. |
| flatness / noisiness / tonality | Explore spectral texture. Different sources can have similar textures. |
| onset | Trigger on a sudden attack. A single attack can occur anywhere in a beat. |

### Turn volume into a continuous control

1. Check **peak** or **RMS** for your audio source.
2. Open **Edit**, calibrate the amplitude and try a curve below 1 to bring out quiet sounds.
3. Set a gate just above the noise floor. Add a little **Smooth** if the output jumps.
4. Create an OSC route and watch **Monitor out** as you vary the volume. Try the other channels separately. Calibrating peak affects only peak.

A missing input channel is invalid. A measured silence can be a valid zero. Look under `channel/…` for available channels, then hide unused signals.

## Leap Motion and controllers

### Leap infrared cameras

1. If you use the portable build without Orion, follow the [Leap Motion setup guide](../README.md#leap-motion-controller-1) for [Orion 3.2.1 for Windows](https://s3.eu-west-1.amazonaws.com/downloads.ultraleap.com/software/tracking-software/3.2.1/tracking-software-windows-3.2.1.zip) and its matching x64 libraries. Allow images in the Orion control panel.
2. Under **Project inputs → Inputs**, enable **Leap IR cameras · A / B**. Hand tracking has a separate switch.
3. Click **Select IR motion A + B** for both motion energy channels. To find brightness, motion, coordinates, Grid or persistence, show all data, choose Leap and search for `infrared/a/` or `infrared/b/`.
4. Click **Open IR images** for the two monochrome views. Under **Open preview +**, try the motion masks, trails and grids. You can close, reorder or detach these views.
5. Create OSC routes for the checked measurements and inspect **Monitor out**. OSC carries the numeric signals. Use previews to inspect the images.

Paths begin with `/ih/v1/source/leap/orion/infrared/a/` and `…/b/`. IR A and B label the two stereo cameras. **HAND A/B** are separate tracking slots. The images retain the lenses’ native distortion. Use brightness and contrast for monochrome data. When you clear the IR selection and close the IR previews, SDK image requests and analysis stop. Switching off IR preserves active hand tracking.

[![Two Leap infrared views and the infrared controls](help/screenshots/round5-infrared.png)](help/screenshots/round5-infrared.png)

*These two software test images illustrate the controls. To check a physical device, look for fresh input in both views.*

### Hand tracking

Enable **Leap Motion in** to start the Orion controller and semantic analysis. Individual adapters expose legacy gestures when their dependency is available. The original controller requires a compatible Orion service installed separately.

**HAND A and HAND B** expose the same signals. Treat A and B as indexed slots. Check the adapter’s evidence before assigning left or right. Calibrate positions, velocities, pinch, grab, openness and finger geometry for your working space.

Distance, midpoint, expansion and symmetry require two valid hands. A valid zero for presence can mean no hand was detected. Missing tracking gives an invalid sample. Entry, exit and pinch on/off are timestamped events that fire once per change.

### OSC Learn

Enable **OSC in**, click **OSC Learn** and move a control in the sending application. The next changed channel appears. Name it, check it, calibrate it and create a route. New OSC addresses appear dynamically.

### MIDI Learn

Enable **MIDI / CC in**, then **MIDI Learn**. Select the specific note, CC or other channel, set its range and choose a mapping. The RAW message keeps its original meaning. Use a signed range for pitch bend and 0…1 for a unipolar CC.

### Gamepad

Enable the gamepad and check an axis or button. Try −1…+1 for a centred stick and 0…1 for a trigger. The connected device determines which values are available and valid.

### Interaction

Interaction channels expose common signals such as focus, energy, presence and flow. Pick a source manually or use a preferred source, latest valid sample, confidence, maximum or blend. Read the decision line in Advanced monitor to see which input contributed. Assign each role to the destination parameter you want to control.

## OSC and MIDI outputs

**Send checked data** creates one route per checked channel to the same OSC host and port. Each keeps its own address. Sending the same selection again skips identical routes. Use **Send selected signal to OSC** to customise one destination address.

For MIDI CC, choose a port, a channel from 1 to 16 and a CC number from 0 to 127. Conversion to MIDI limits resolution at the destination. Use OSC for finer continuous control.

### Read Monitor out

- **OUT** shows the processed value handed to the local destination.
- **LIVE** means fresh input. **HELD** shows the last value when input is missing, invalid or stale.
- **EVENT / last sent** draws the last event as a pulse. Watching the graph does not send the event again.
- **PAUSED** marks a route saved in the project while its signal is unchecked.
- **READY / OFFLINE**, **sent** and **drops** describe local state and counters. Check the receiving application for delivery because UDP has no acknowledgement.

The graphs use 0…1 or −1…+1. They refresh at 10 Hz, so several events may appear as one pulse even though the app sends each one. Click **Edit** on a row to change that channel’s settings.

### When a value is held

A continuous control keeps its last delivered value, even while the route is rebuilt when you reload a project. The line stays flat and **HELD** preserves the original timestamp. A fresh valid sample, including zero, replaces the held value. A channel with no measurement waits for its first valid sample.

Unchanged or held controls can send reminders at most once per second. Retries also slow down while a destination is unavailable. Discrete events never repeat as reminders.

[![Monitor out with individual route values and graphs](help/screenshots/output-monitor.png)](help/screenshots/output-monitor.png)

*Use Edit on one row to change the response curve for that signal across its routes.*

## Projects and playback

### Still images

**Load video / image…** opens PNG, JPG/JPEG and BMP, plus WebP when the plugin is available. Explore brightness, colours and Grid on one retained frame. Flipping the image reruns analysis with the original timestamp. Temporal motion measurements require a sequence of frames. Load a video for playback controls or choose a webcam format to return to live capture.

### Three file types

| File | Contents and controls |
| --- | --- |
| `.ihub` | Project or template with inputs, analyses, selections, ranges, signal controls, routes and layout. Use **Open / Load** and **Save**. |
| `.ihrec` | A session of published signals and events with timestamps and RAW values when available. Use a separate recorder if you need the original audio or video. |
| `.mp4`, `.mkv`, `.mov`, `.avi` | Video input. The Windows backend must support the codec inside the file. |

### VIDEO and REPLAY

Use **VIDEO** for the loaded clip and **REPLAY** for an `.ihrec` session. **Play** starts or resumes, **Pause** suspends playback and **Stop** returns to the start. Drag the slider to seek. Seeking in a paused session restores state without firing past events.

The speed button cycles through 0.25×, 0.5×, 1×, 2×, 3× and 4×. **Loop** restarts a clip or session at the end. The single video slot accepts a live webcam or a file. A webcam runs live. You can analyse a video and record the results as a signal session.

Reloading a project with the same video preserves playback. The project saves the configuration. Use the transport slider to position the clip.

### Arrange previews

Choose a view with **Open preview +**. Click **×** to close, **‹ / ›** to reorder, **↗** to detach and **Dock** to return it to the workspace. Move and resize floating windows. Save the project to keep the layout and geometry. Close unused previews to reduce image processing.

[![Project inputs showing input families and individual adapters](help/screenshots/project-inputs.png)](help/screenshots/project-inputs.png)

*Enable an input with its analysis or select individual adapters.*

## Troubleshooting

Double-click the Windows executable or launch it from a shortcut to open the graphical application directly. You can still redirect diagnostics or read the log files. A terminal you opened manually stays open.

| Symptom | What to check |
| --- | --- |
| Too many signals | Check the channels you need and click **Hide unselected data** in Creative or the monitor. You can browse all data while keeping selective processing on. |
| Empty list | Click **Show all data**, select **All sources** and clear the search. Check at least one channel before filtering to selected data. |
| Normalize seems to do nothing | Check the editor path, last valid value and range. If output is already at 1, try a wider range or an intermediate sample. Watch **OUT** for changes. The RAW graph shows the original input. |
| Gate always gives zero | Lower the threshold or disable the gate. Check **OUT** and the curve. Gain, curve, inversion and smoothing all apply before the gate. |
| Flat line marked HELD | Check validity and age. Verify that both the source and its analysis are on and producing fresh measurements. |
| Invalid Optical Flow | Enable video analysis and **Optical Flow allowed**, then check a Flow channel or open its preview. Try a well-lit textured scene. |
| Grid missing | Check video analysis and **Grid / Blobs allowed**. Use **Select cell energies** for the current layout or **Show all data** to find other cell measurements. |
| Slow video or high CPU | Compare Input Hz and analysis Hz. Close previews, try ECO, switch off unused Face or Flow and try the analysis ceiling. Preview FPS controls display refresh. |
| No OSC at the receiver | Check the numeric IP, listening port, signal address and receiver settings. Check the receiver itself because the counters show local sends. |
| Saved routes are missing | Choose **Show all routes**. Look for **PAUSED** on unchecked channels. A checked signal needs a route to appear in Monitor out. |
| Device unavailable | Read the adapter error and check if another application has exclusive access. Try stopping and restarting the input in software first. If a Q2n was physically disconnected, its webcam mode must be restored. |

Keep validity, confidence and age alongside values when they affect your mapping. Use the measurements to test how your own scene or gestures behave.

### Further reading in French

[User guide](USER_GUIDE.md) · [Saved file formats](PHASE_5_FORMATS.md) · [Running without a GUI](HEADLESS.md)
