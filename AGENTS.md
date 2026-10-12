## Seventh Moon Labs brand reference
For Seventh Moon Labs projects, use the user-supplied original logo at
`C:/Users/lomba/.codex/brands/seventh-moon-labs/logo.png`. This is the
canonical brand asset replaced by the user on 2026-10-11 from
`C:/SEVENTH_MOON_BUSINESS/01_BRAND/Logo.png`; preserve its proportions and
artwork. The new asset supersedes the 2026-09-13 logo. For LAYR, display it
only in help/credits. Apply it to future Seventh Moon Labs projects when
branding is needed, unless the user requests otherwise. Do not apply it to
unrelated projects.

# INPUT HUB — permanent project rules

Read `docs/INPUT_HUB_CODEX_MASTER_COMMAND.md` in full and `PROJECT_STATUS.md`
before any phase work. The user's current request determines the authorized phase.
The reference document does not authorize later phases by itself.

## Phase gate
- Execute only one explicitly authorized phase per run.
- Build, test, document and update PROJECT_STATUS.md, then stop.
- Never prepare, scaffold or partially implement the next phase.
- Do not mark a phase complete when its acceptance checks fail or remain unverified.
- A new explicit user instruction is required for the next phase.
- End phase reports with implemented work, changed files, build status, tests,
  limitations/blockers, next phase name, and the exact line:
  `STOPPED — waiting for explicit authorization to start the next phase.`

## Product and architecture
- C++20, CMake, Qt 6/QML presentation; no final Python runtime or TouchDesigner dependency.
- Keep core independent of Qt/QML and platform-specific code behind adapters.
- Preserve RAW → NORMALIZED → SEMANTIC → EVENTS → INTERACTION separation.
- Never overwrite original raw data with derived/normalized values.
- Acquisition/perception describes what happens; destinations and routing decide artistic meaning.
- Dynamic discoverable signals, not a fixed enum of all possible signal paths.
- Public namespace starts at `/ih/v1/`; keep implementation details out of it.
- Signals carry path, name, source, type, value, units, ranges, monotonic time,
  validity, confidence, age and optional metadata. Missing is not numeric zero.
- True discrete timestamped events preserve original source time.
- Asynchronous acquisition uses a common monotonic clock, independent of UI/video FPS.
- Acquisition must not wait for UI, inference, logging, storage or destinations.
- Bounded queues, explicit ownership, visible overflow and safe disconnect/shutdown.
- Prefer CPU-friendly deterministic analysis; AI optional, never essential.
- Separate DATA outputs from MEDIA outputs.
- Leap reference: old controller, Orion 3.2.1, indexed HAND A/B with symmetrical
  schemas; never assume anatomical handedness without adapter evidence.
- Unknown OSC paths remain discoverable; no fixed external_1/external_2 schema.
- Do not implement later-phase features merely because these rules mention them.

## Hardware testing constraints (user-supplied, 2026-09-29)
- The user is working remotely and cannot intervene physically. Do not request
  physical actions during this session; use available devices and software fault
  injection, and distinguish simulated evidence from physical validation.
- The user can restart the PC only about once per day because of power-supply
  problems. Do not use a reboot as a routine diagnostic step; exhaust software
  checks first and coordinate with the user if a reboot is truly necessary.
- After the Q2n-4K webcam is disconnected, the user must manually turn it on
  and select webcam mode again. Do not assume a USB reconnect restores its
  video stream automatically.
- Minimize requests to unplug/replug devices. Prefer read-only checks, releasing
  applications that hold a device, and combining hardware validations into one
  planned test when possible.

## Seventh Moon Labs brand
Current user-supplied asset for this project (explicit replacement on 2026-10-03):
`C:/SEVENTH_MOON_BUSINESS/01_BRAND/Logo.png`.
Use it for this project's branding, preserving artwork and proportions.
The unchanged project copy is `assets/seventh-moon-labs-logo.png`.
This project-specific replacement does not modify the global brand reference.
Do not apply the brand to unrelated projects.
