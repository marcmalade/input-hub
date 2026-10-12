"""Development-only phase-4 live interoperability probe (Python is not in the app)."""
import json
import os
import re
import select
import socket
import subprocess
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build" / "Release"
APP = BIN / "inputhub.exe"
SPOUT = BIN / "inputhub-spout-receiver-probe.exe"
SECONDS = int(os.environ.get("INPUTHUB_PROBE_SECONDS", "30"))
MEDIA_ONLY = os.environ.get("INPUTHUB_PROBE_ONLY_MEDIA") == "1"


def osc_listen(sockets, result, done):
    while not done.is_set():
        ready, _, _ = select.select(sockets, [], [], 0.2)
        for sock in ready:
            data, _ = sock.recvfrom(4096)
            address = data.split(b"\0", 1)[0].decode("utf-8", "replace")
            result[sock.getsockname()[1]].append(address)


def oscquery(path):
    with socket.create_connection(("127.0.0.1", 5678), timeout=2) as conn:
        conn.sendall(f"GET {path} HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n".encode())
        data = b""
        while chunk := conn.recv(65536):
            data += chunk
    return json.loads(data.split(b"\r\n\r\n", 1)[1])


def main():
    sockets = []
    for port in (9010, 9011):
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.bind(("127.0.0.1", port))
        sockets.append(sock)
    received = {9010: [], 9011: []}
    done = threading.Event()
    listener = threading.Thread(target=osc_listen, args=(sockets, received, done), daemon=True)
    listener.start()
    env = os.environ.copy()
    env["PATH"] = str(ROOT / ".deps" / "Qt" / "6.8.3" / "msvc2022_64" / "bin") + os.pathsep + env["PATH"]
    env["QT_QPA_PLATFORM"] = "offscreen"
    env["QT_QUICK_BACKEND"] = "software"
    env["INPUTHUB_MIDI_OUT_PORT"] = "Default App Loopback (A)"
    creationflags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
    app = subprocess.Popen([str(APP), "--routing-probe", "--probe-seconds", str(SECONDS)],
                           cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                           text=True, creationflags=creationflags)
    print(f"LIVE_PROBE_RUNNING seconds={SECONDS} pid={app.pid}", flush=True)
    time.sleep(3)
    spout = subprocess.Popen([str(SPOUT), "INPUT HUB Motion"], cwd=ROOT,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                             creationflags=creationflags)
    query = {}
    try:
        query["host"] = oscquery("/?HOST_INFO")
        query["video"] = oscquery("/ih/v1/source/video/camera/motion/energy")
        query["focus"] = oscquery("/ih/v1/interaction/focus_x")
    except Exception as exc:
        query["error"] = str(exc)
    stdout, stderr = app.communicate(timeout=SECONDS + 15)
    spout_out, spout_err = spout.communicate(timeout=15)
    done.set()
    listener.join(1)
    for sock in sockets:
        sock.close()
    print(f"OSC_9010 count={len(received[9010])} paths={sorted(set(received[9010]))}")
    print(f"OSC_9011 count={len(received[9011])} paths={sorted(set(received[9011]))}")
    print("OSCQUERY", json.dumps(query, ensure_ascii=False)[:1800])
    print(spout_out.strip(), "exit=", spout.returncode)
    if spout_err.strip():
        print("SPOUT_STDERR", spout_err[-1200:])
    print("APP_STDOUT\n" + stdout[-10000:])
    if stderr.strip():
        print("APP_STDERR\n" + stderr[-2000:])
    print("APP_EXIT", app.returncode)
    checks = {
        "webcam_to_osc": len(received[9010]) > 3,
        "focus_to_other_osc": len(received[9011]) > 3,
        "oscquery": all(k in query for k in ("host", "video", "focus"))
                    and all(k in query.get("video", {}) for k in ("TYPE", "VALUE", "RANGE", "DESCRIPTION")),
        "mask_to_spout": spout.returncode == 0,
        "leap_gesture_to_midi": bool(re.search(r"ROUTE leap_pinch_midi updates=[1-9]", stdout)),
        "app_clean_exit": app.returncode == 0,
    }
    for key, ok in checks.items():
        print(f"CHECK {key} {'PASS' if ok else 'FAIL'}")
    required = ("webcam_to_osc", "mask_to_spout", "app_clean_exit") if MEDIA_ONLY else checks
    print("REQUIRED_CHECKS", ",".join(required))
    return 0 if all(checks[key] for key in required) else 1


if __name__ == "__main__":
    raise SystemExit(main())
