"""Development-only isolated package/install regression. No devices are started."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import winreg

ROOT = Path(__file__).resolve().parents[1]
KEY = r"Software\Microsoft\Windows\CurrentVersion\Uninstall\InputHub"

def registered():
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, KEY): return True
    except FileNotFoundError: return False

def main():
    parser = argparse.ArgumentParser();parser.add_argument("stage");args = parser.parse_args()
    stage = Path(args.stage).resolve()
    assert stage.is_relative_to(ROOT / "artifacts")
    results = []
    env = os.environ.copy()
    for name in ("QTDIR","QT_PLUGIN_PATH","QML_IMPORT_PATH","QML2_IMPORT_PATH","INPUTHUB_LEAPC_DLL","INPUTHUB_FACE_MODEL_DIR"):
        env.pop(name,None)
    env["PATH"] = str(Path(os.environ["SystemRoot"]) / "System32")
    env["QT_QPA_PLATFORM"] = "offscreen"
    env["QT_QUICK_BACKEND"] = "software"
    logs = ROOT / "artifacts/package-test-logs"; logs.mkdir(exist_ok=True)
    def run(exe, arguments, label):
        result = subprocess.run([str(exe), *arguments], cwd=stage, env=env,
                                capture_output=True, text=True, timeout=25,
                                creationflags=subprocess.CREATE_NO_WINDOW)
        (logs / (label + ".txt")).write_text(result.stdout+result.stderr,encoding="utf-8")
        assert result.returncode == 0, (label,result.returncode,result.stdout,result.stderr)
        results.append(label);return result.stdout
    exe = stage / "inputhub.exe"
    assert not (stage / "LeapC.dll").exists() and not (stage / "Leap.dll").exists()
    run(exe,["--version","--log-dir",str(logs)],"portable-version")
    run(exe,["--headless",str(stage / "examples/demo.ihub"),"--run-seconds","2","--log-dir",str(logs)],"portable-headless")
    run(exe,["--demo","--smoke-test","--capture",str(logs / "packaged-ui.png"),"--log-dir",str(logs)],"portable-qml")
    project = json.loads((stage / "examples/demo.ihub").read_text(encoding="utf-8"))
    for source_id,kind in [("orion","leap_orion"),("legacy","leap_gestures")]:
        project["sources"].append({"id":source_id,"type":kind,"running":True,"configuration":{"dll_path":{"kind":"string","value":str(stage / "LeapC.dll")}} if source_id=="orion" else {}})
    absent = logs / "absent-leap.ihub";absent.write_text(json.dumps(project),encoding="utf-8")
    out = run(exe,["--headless",str(absent),"--run-seconds","6","--log-dir",str(logs)],"optional-leap-absent")
    assert "SOURCE orion running=1 connected=0" in out and "SOURCE a running=1 connected=1" in out
    # Do not touch an existing user installation/shortcut.
    shortcut = Path(os.environ["APPDATA"]) / "Microsoft/Windows/Start Menu/Programs/Seventh Moon Labs/INPUT HUB.lnk"
    assert not registered() and not shortcut.exists(), "Existing installation: skip destructive installer test"
    install = ROOT / "artifacts" / ("installer-regression-" + stage.name.rsplit("-",1)[-1])
    assert not install.exists(), "Test install directory already exists"
    installer = ROOT / "artifacts/INPUT-HUB-1.0.0-Setup.exe"
    # NSIS /D consumes the remaining unquoted path. shell=False: no shell expansion.
    result = subprocess.run(f'"{installer}" /S /D={install}',timeout=90,creationflags=subprocess.CREATE_NO_WINDOW)
    assert result.returncode==0 and (install / "inputhub.exe").exists() and registered()
    assert shortcut.exists()
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER,KEY) as key:
        assert winreg.QueryValueEx(key,"UninstallString")[0] == '"'+str(install / "Uninstall.exe")+'"'
    run(install / "inputhub.exe",["--headless",str(install / "examples/demo.ihub"),"--run-seconds","2","--log-dir",str(logs)],"installed-headless")
    personal = install / "personal-project.ihub";personal.write_text("keep personal file",encoding="utf-8")
    uninstall = install / "Uninstall.exe"
    result = subprocess.run(f'"{uninstall}" /S _?={install}',timeout=60,creationflags=subprocess.CREATE_NO_WINDOW)
    assert result.returncode==0 and not registered() and not shortcut.exists()
    assert not (install / "inputhub.exe").exists() and personal.read_text()=="keep personal file"
    results.append("silent-install-uninstall-preserves-personal-file")
    (logs / "results.json").write_text(json.dumps(results,indent=2),encoding="utf-8")
    print(json.dumps(results,indent=2))

if __name__ == "__main__": main()
