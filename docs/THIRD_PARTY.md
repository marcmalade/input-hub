# INPUT HUB — dependencies and notices

The Windows package links Qt dynamically and contains replaceable release DLLs,
QML plugins, multimedia plugins and app-local Microsoft Visual C++ runtime DLLs.
No Qt development installation is required. INPUT HUB does not restrict replacement
or reverse engineering of the LGPL-covered libraries for debugging modifications.

| Component | Version / source | Package role |
|---|---|---|
| Qt | 6.8.3, [source archive](https://download.qt.io/archive/qt/6.8/6.8.3/single/) | Core, Gui, Network, QML/Quick/Controls, Multimedia; dynamic libraries |
| Spout2 | 2.007.017, [upstream](https://github.com/leadedge/Spout2) | Windows DirectX media sharing |
| ONNX Runtime | 1.22.0, [upstream](https://github.com/microsoft/onnxruntime/tree/v1.22.0) | Optional CPU inference runtime |
| OpenSeeFace models | revision `50c09741897010faad721a218b2bbe14ecad6251`, [upstream](https://github.com/emilianavt/OpenSeeFace/tree/50c09741897010faad721a218b2bbe14ecad6251) | Optional face detector and landmarks; no identity/emotion inference |
| NSIS | 3.12, [upstream](https://nsis.sourceforge.io/License) | Installer only; no application runtime |
| Microsoft Visual C++ | VS 18 app-local x64 release CRT | Compiler runtime |
| GameInput | Windows installed runtime | Dynamically loaded optional gamepad backend |
| Orion | Existing 3.2.1 service/SDK | Optional Leap Motion Controller 1 support |

Unmodified upstream license texts are in `docs/third_party`, including Qt LGPLv3
and GPLv3, Spout, ONNX Runtime, ONNX third-party notices, OpenSeeFace and NSIS.
The package includes the installed Qt SPDX SBOM files listing its bundled
third-party components. Qt licensing details are in the
[Qt 6.8 notices](https://doc.qt.io/qt-6.8/licensing.html).
Qt source archives correspond to the bundled 6.8.3 binaries; no Qt source changes
were made. Build and packaging steps are in [DEVELOPMENT.md](DEVELOPMENT.md).

## Optional Leap setup

The default installer omits LeapC.dll and Leap.dll. INPUT HUB starts and all other
adapters remain usable when neither DLL nor the Orion service is installed.
For the user's existing compatible Orion installation, copy its x64 `LeapC.dll`
and `Leap.dll` beside `inputhub.exe`; the service/USB driver remains installed
separately. `INPUTHUB_LEAPC_DLL` can select the full LeapC path instead. A project
with a nonempty saved `dll_path` uses that path. Legacy gestures require Leap.dll
beside the executable and the compatible service; LeapC alone does not provide
those historical high-level events. Infrared access must be enabled in the
existing Orion service settings.

The package script's `-IncludeLeap` switch copies the workstation SDK DLLs for
local testing; it does not install drivers or grant SDK redistribution rights.
Keep the default package for distribution unless the applicable legacy SDK
redistribution terms have been verified. INPUT HUB never installs a different
tracking stack or changes TouchDesigner dependencies.

ONNX/model loading is optional and FACE defaults off. Removing the models or the
ONNX DLL leaves deterministic video/audio/Leap analysis available. The canonical
Seventh Moon Labs logo is the user-supplied artwork, preserved in `assets`.
