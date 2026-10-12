# Phase 1 validation — 2026-09-27

## Environment

- Windows x64, MSVC 19.50.35728 (Visual Studio Build Tools 18 / 2026).
- Windows SDK 10.0.26100.0; CMake 4.3.3; C++20.
- Qt 6.8.3, MSVC2022 x64 binaries in `.deps/Qt/6.8.3/msvc2022_64`.
- Qt development SDK fetched using isolated aqtinstall 3.3.0. No Python application dependency.

Qt archive extraction and CMake's Qt generators required running outside the
execution sandbox because Windows process/named-pipe creation was blocked there.
This did not require a system-wide Qt install. The core builds within the sandbox
using serial MSBuild. CMake notes that optional Vulkan headers are unavailable;
Quick's software renderer and the tested Windows window work without them.

## Acceptance evidence

| Requirement | Evidence |
|---|---|
| Clean application build | `cmake --build build --config Debug --clean-first -- /m:1 /nr:false` succeeded |
| Core independent of Qt | Clean `build-core` with `INPUTHUB_BUILD_UI=OFF` succeeded |
| Synthetic signals live/discoverable | 18 signals across two independent instances; all nine generator types covered |
| Timestamped discrete events | Journal/cursor tests, late events, original timestamps, overflow counts; UI trigger monitor |
| Disconnect/reconnect safe | Source lifecycle and UI smoke tests; other source continues; retained values become invalid |
| Safe shutdown | Interruptible 1 Hz source destructor, repeated restart, dispatcher drain, window close |
| Architecture documented | `ARCHITECTURE.md` and `PUBLIC_API.md` |
| No TouchDesigner dependency | Only C++ standard library/Threads in core; Qt confined to UI/application |

Core suite contains eight cases:

1. 100,000 signal updates, duplicate/path/range validation.
2. Zero vs absence, confidence, raw values, invalid/stale/future data, all value types.
3. Original event timestamps, late events, distinct sequence ids, retention gaps.
4. 200,000 ordered transfers through a concurrent SPSC queue and observable overflow.
5. Four concurrent dynamic registrants/writers plus registry observation (40,000 updates).
6. Independently configured sources, generic config validation, dynamic registration,
   disconnect isolation, reconnect, 20 stop/start cycles and engine restart.
7. Interruptible shutdown while a 1 Hz worker is sleeping.
8. Sine/triangle/saw relationships, unit XY circle, boolean transitions, changing
   random/noise, repeated triggers and source health.

The console diagnostic additionally checks live registration, events and invalidation
after shutdown. The Qt smoke test loads compiled QML, observes live data, disconnects
and reconnects source A, then closes the window and checks invalidation after draining.

One additional concurrent validation run exposed a scheduler-sensitive test that
expected a fixed ratio of update counts at 240/30 Hz. Windows scheduling does not
guarantee that ratio. The test now uses more separated rates and asserts independent
progress; disconnect isolation is checked separately. Product code was unchanged
by this test correction. Final test results are recorded in PROJECT_STATUS.md.

## UI inspection

`artifacts/phase1-windows.png` is an actual Qt window capture with the Windows
platform plugin and software rendering. Inspected: readable columns, canonical
logo preserved, live A/B rates, validity/confidence/age, raw values and event times.
The list scrolls to the remaining source B rows. The initial offscreen renderer
needed `QT_QPA_FONTDIR=C:/Windows/Fonts` for text; native Windows rendering did not.

## Local evidence files

- `artifacts/build-debug.log` — clean full build, no compiler warnings/errors.
- `artifacts/build-core-debug.log` — clean core-only build.
- `artifacts/ctest-debug.log` — full application CTest results.
- `artifacts/ctest-core-debug.log` — Qt-independent CTest results.
- `artifacts/core-cases.log` — named core case results.
- `artifacts/core-repeat.log` — repeated regression check after timing-test correction.
- `artifacts/phase1-windows.png` — native diagnostic rendering.

Build products, downloaded SDK and transient evidence are ignored by Git.
Permanent validation notes and source are retained in the project.

## Practical limits

- Soft real time: measured rates and scheduling-overrun counters expose OS jitter.
- Bounded sample channels (2048 records/source) and event retention (4096 events),
  with explicit drops/gaps; no lossless-overload claim.
- Source channels are attached while the engine is stopped; signal discovery itself
  remains dynamic while it runs.
- No hardware tests: real adapters belong to phase 2 and were not created.
- Native Windows Debug verified; other platforms, production packaging and advanced
  performance/long-duration hardening remain unverified and outside phase 1.
- UI is diagnostic only. No later-phase controls appear functional prematurely.

## Preserved references

SHA-256 of canonical logo and unchanged project copy:
`5EDE8939055333F601C95801097383CCCB33AA2999E838B858D8049CA817DFD3`.

SHA-256 of supplied master command and unchanged project copy:
`287595D2E87E05C3AC16C7EE7577C31A2E014BA23F273F8F61428ECD5AD346CC`.
