"""Development-only DirectX sender/receiver pixel-read check."""
import subprocess
import time
from pathlib import Path

root = Path(__file__).resolve().parents[1]
directory = root / "build" / "Release"
flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
sender = subprocess.Popen([str(directory / "inputhub-spout-sender-fixture.exe")],
                          cwd=root, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          text=True, creationflags=flags)
time.sleep(1)
receiver = subprocess.run([str(directory / "inputhub-spout-receiver-probe.exe"), "INPUT HUB Fixture"],
                          cwd=root, capture_output=True, text=True, timeout=16,
                          creationflags=flags)
out, err = sender.communicate(timeout=4)
print(out.strip(), err.strip())
print(receiver.stdout.strip(), receiver.stderr.strip())
print("SPOUT_FIXTURE_CHECK", "PASS" if sender.returncode == 0 and receiver.returncode == 0 else "FAIL")
raise SystemExit(0 if sender.returncode == 0 and receiver.returncode == 0 else 1)
