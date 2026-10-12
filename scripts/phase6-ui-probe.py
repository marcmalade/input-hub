"""Development-only 15-second native UI profile, using the hardware-free demo."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time
import psutil

ROOT = Path(__file__).resolve().parents[1]

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("app")
    args = parser.parse_args()
    exe = Path(args.app).resolve()
    evidence = ROOT / "artifacts/phase6-native-ui"
    evidence.mkdir(exist_ok=True)
    env = os.environ.copy()
    for name in ("QTDIR", "QT_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH",
                 "INPUTHUB_LEAPC_DLL", "INPUTHUB_FACE_MODEL_DIR", "QT_QUICK_BACKEND"):
        env.pop(name, None)
    env["PATH"] = str(Path(os.environ["SystemRoot"]) / "System32")
    env["QT_QPA_PLATFORM"] = "windows"
    samples = []
    with (evidence / "output.txt").open("w", encoding="utf-8") as output:
        child = subprocess.Popen([str(exe), "--demo", "--perception-probe",
                                  "--capture", str(evidence / "ui.png"),
                                  "--log-dir", str(evidence / "logs")],
                                 cwd=exe.parent, env=env, stdout=output,
                                 stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW)
        process = psutil.Process(child.pid)
        start = time.monotonic()
        try:
            while child.poll() is None:
                elapsed = time.monotonic() - start
                if elapsed > 30:
                    raise TimeoutError("UI did not stop within the bounded probe")
                cpu = process.cpu_times()
                samples.append({"seconds": elapsed, "cpu_seconds": cpu.user + cpu.system,
                                "rss_mb": process.memory_info().rss / 1048576,
                                "threads": process.num_threads()})
                time.sleep(1)
        finally:
            if child.poll() is None:
                child.kill()
                child.wait(timeout=5)
    assert child.returncode == 0 and (evidence / "ui.png").exists()
    report = {"exit": child.returncode, "peak_rss_mb": max(s["rss_mb"] for s in samples),
              "thread_min": min(s["threads"] for s in samples[2:]),
              "thread_max": max(s["threads"] for s in samples), "samples": samples}
    (evidence / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps({k:v for k,v in report.items() if k != "samples"}, indent=2))
    print((evidence / "output.txt").read_text(encoding="utf-8"))

if __name__ == "__main__":
    main()
