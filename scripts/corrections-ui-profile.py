"""Bounded native UI observations for the explicitly requested October corrections."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time
import psutil

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT / "artifacts/corrections-2026-10-03"

def observe(label, exe, arguments, development=False):
    env = os.environ.copy()
    for name in ("QTDIR", "QT_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH",
                 "QT_QUICK_BACKEND", "QT_QPA_PLATFORM", "INPUTHUB_LEAPC_DLL"):
        env.pop(name, None)
    env["PATH"] = str(Path(os.environ["SystemRoot"]) / "System32")
    if development:
        env["PATH"] = str(ROOT / ".deps/Qt/6.8.3/msvc2022_64/bin") + os.pathsep + env["PATH"]
    env["QT_QPA_PLATFORM"] = "windows"
    samples = []
    with (EVIDENCE / f"{label}.log").open("w", encoding="utf-8") as output:
        child = subprocess.Popen([str(exe), *arguments, "--log-dir", str(EVIDENCE / f"{label}-logs")],
                                 cwd=ROOT, env=env, stdout=output, stderr=subprocess.STDOUT,
                                 creationflags=subprocess.CREATE_NO_WINDOW)
        process = psutil.Process(child.pid)
        start = time.monotonic()
        try:
            while child.poll() is None:
                if time.monotonic() - start > 30:
                    raise TimeoutError(label)
                cpu = process.cpu_times()
                samples.append({"seconds": time.monotonic() - start, "cpu_seconds": cpu.user + cpu.system,
                                "rss_mb": process.memory_info().rss / 1048576})
                time.sleep(.5)
        finally:
            if child.poll() is None:
                child.kill()
                child.wait(timeout=5)
    report = {"exit": child.returncode, "samples": samples,
              "peak_rss_mb": max(s["rss_mb"] for s in samples)}
    if len(samples) > 5:
        first, last = samples[4], samples[-1]
        report["cpu_one_core_percent"] = 100 * (last["cpu_seconds"] - first["cpu_seconds"]) / (last["seconds"] - first["seconds"])
        report["cpu_total_capacity_percent"] = report["cpu_one_core_percent"] / psutil.cpu_count()
    (EVIDENCE / f"{label}.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(label, json.dumps({k: v for k, v in report.items() if k != "samples"}), flush=True)
    print((EVIDENCE / f"{label}.log").read_text(encoding="utf-8"), flush=True)
    if child.returncode:
        raise RuntimeError(f"{label} exited {child.returncode}")

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("old_app")
    args = parser.parse_args()
    EVIDENCE.mkdir(exist_ok=True)
    current = ROOT / "build-release/Release/inputhub.exe"
    observe("native-chooser", current, ["--corrections-probe", "--capture", str(EVIDENCE / "project-inputs.png")], True)
    observe("native-demo-before", Path(args.old_app), ["--demo", "--perception-probe"])
    observe("native-demo-after", current, ["--demo", "--perception-probe"], True)
    project = json.loads((ROOT / "docs/phase6-live.ihub").read_text(encoding="utf-8-sig"))
    for source in project["sources"]:
        source["running"] = source["id"] in ("camera", "video_analysis")
    project["routes"] = []
    project["perception"].update(profile=0, face=False, flow=False, detailed_data=False)
    project["ui"].update(preview_fps=30, source_filter="video_analysis", selected_signal="/ih/v1/source/video/camera/motion/energy")
    selected = EVIDENCE / "selected-camera.ihub"
    selected.write_text(json.dumps(project, indent=2), encoding="utf-8")
    observe("native-selected-camera", current, ["--project", str(selected), "--perception-probe", "--capture", str(EVIDENCE / "selected-camera.png")], True)

if __name__ == "__main__":
    main()
