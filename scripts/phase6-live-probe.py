"""Development-only unattended live check. Never unplugs/reboots/changes drivers."""
import argparse
import json
import os
from pathlib import Path
import select
import socket
import struct
import subprocess
import time
import psutil

ROOT = Path(__file__).resolve().parents[1]

def query(path):
    with socket.create_connection(("127.0.0.1", 5678), timeout=3) as conn:
        conn.sendall(f"GET {path} HTTP/1.1\r\nHost: localhost\r\n\r\n".encode())
        data = b""
        while chunk := conn.recv(65536):
            data += chunk
    return json.loads(data.split(b"\r\n\r\n", 1)[1])

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", default="build-release")
    parser.add_argument("--configuration", default="Release")
    parser.add_argument("--app", help="Optional packaged executable; receivers still use the build directory")
    parser.add_argument("--isolated", action="store_true", help="Remove SDK paths from child environment")
    parser.add_argument("--advanced", action="store_true", help="Enable optional face and flow for a separate validation run")
    args = parser.parse_args()
    bindir = ROOT / args.build / args.configuration
    app_exe = Path(args.app).resolve() if args.app else bindir / "inputhub.exe"
    evidence = ROOT / args.build / ("phase6-packaged-live" if args.app else "phase6-live")
    evidence.mkdir(exist_ok=True)
    env = os.environ.copy()
    env["PATH"] = str(ROOT / ".deps/Qt/6.8.3/msvc2022_64/bin") + os.pathsep + env["PATH"]
    if args.isolated:
        env["PATH"] = str(Path(os.environ["SystemRoot"]) / "System32")
        for key in ("QTDIR","QT_PLUGIN_PATH","QML_IMPORT_PATH","QML2_IMPORT_PATH","INPUTHUB_LEAPC_DLL","INPUTHUB_FACE_MODEL_DIR"):
            env.pop(key,None)
    flags = subprocess.CREATE_NO_WINDOW
    devices = subprocess.run([str(app_exe), "--list-devices"], env=env,
                             capture_output=True, text=True, timeout=20, creationflags=flags)
    (evidence / "devices.txt").write_text(devices.stdout + devices.stderr, encoding="utf-8")
    project = json.loads((ROOT / "docs/phase6-live.ihub").read_text())
    if args.advanced:
        project["perception"].update(face=True, flow=True)
    for kind, name, target in [("VIDEO", "Q2n-4K", "camera"), ("AUDIO", "High Definition Audio Device", "microphone")]:
        for line in devices.stdout.splitlines():
            if line.startswith(kind + " ") and name in line:
                source = next(s for s in project["sources"] if s["id"] == target)
                source["configuration"]["device_id"] = {"kind": "string", "value": line.split()[1]}
                break
    # Independent input/output proof even when nobody is moving in front of sensors.
    project["routes"].append({"id":"osc_roundtrip", "source":"/ih/v1/source/osc/udp/_2fremote_2fprobe/arg/0/tag/102",
        "address":"/ih/v1/test/osc_roundtrip", "enabled":True,"processors":[],
        "output":{"kind":"osc","host":"127.0.0.1","port":9011}})
    project_path = evidence / "live.ihub"
    project_path.write_text(json.dumps(project, indent=2), encoding="utf-8")
    sockets = []
    counts = {9010: {}, 9011: {}}
    children = []
    logs = []
    profile = []
    incoming = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    for port in counts:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.bind(("127.0.0.1", port)); sockets.append(s)
    output = (evidence / "headless.txt").open("w", encoding="utf-8")
    app = subprocess.Popen([str(app_exe), "--headless", str(project_path),
                            "--run-seconds", "35", "--log-dir", str(evidence / "logs")],
                           env=env, stdout=output, stderr=subprocess.STDOUT, creationflags=flags)
    process = psutil.Process(app.pid)
    start = time.monotonic(); last_profile = 0
    def receiver(name, label):
        log = (evidence / (label + ".txt")).open("w", encoding="utf-8"); logs.append(log)
        p = subprocess.Popen([str(bindir / "inputhub-spout-receiver-probe.exe"), name],
                             stdout=log, stderr=subprocess.STDOUT, creationflags=flags)
        children.append(p); return p
    first = None; second = None; temporal = None; killed = False; queried = False
    try:
        while app.poll() is None:
            elapsed = time.monotonic() - start
            if elapsed > 50: raise TimeoutError("Headless failed to stop in bounded time")
            if elapsed > 3 and first is None:
                first = receiver("INPUT HUB Motion", "receiver-before-crash")
                temporal = receiver("INPUT HUB Temporal 50ms", "temporal-receiver")
            if elapsed > 8 and not killed and first is not None:
                first.kill(); first.wait(timeout=3); killed = True
            if elapsed > 10 and second is None:
                second = receiver("INPUT HUB Motion", "receiver-after-crash")
            if elapsed > 24 and not queried:
                try: (evidence / "oscquery.json").write_text(json.dumps(query("/"), indent=2), encoding="utf-8")
                except Exception as e: (evidence / "query-error.txt").write_text(str(e))
                queried = True
            if elapsed - last_profile >= 1:
                cpu = process.cpu_times(); threads = process.threads()
                profile.append({"seconds":elapsed,"cpu_seconds":cpu.user+cpu.system,
                                "rss_mb":process.memory_info().rss/1048576,"threads":len(threads),
                                "thread_cpu":{str(t.id):t.user_time+t.system_time for t in threads}})
                last_profile = elapsed
            # OSC float input, same source time clock handled by the input adapter.
            address = b"/remote/probe\0"; address += b"\0" * (-len(address) % 4)
            incoming.sendto(address + b",f\0\0" + struct.pack(">f", .25), ("127.0.0.1", 9000))
            for s in select.select(sockets, [], [], .02)[0]:
                packet = s.recvfrom(65536)[0]; path = packet.split(b"\0",1)[0].decode()
                port = s.getsockname()[1];counts[port][path] = counts[port].get(path,0)+1
        for p in children:
            if p.poll() is None: p.wait(timeout=15)
    finally:
        if app.poll() is None: app.kill();app.wait(timeout=5)
        for p in children:
            if p.poll() is None: p.kill();p.wait(timeout=3)
        for log in logs: log.close()
        for s in sockets: s.close()
        incoming.close();output.close()
    report = {"app_exit":app.returncode,"osc_packets":counts,"performance":profile,
              "receiver_restart_exit":second.returncode if second else None,
              "temporal_receiver_exit":temporal.returncode if temporal else None}
    (evidence / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps({k:v for k,v in report.items() if k!="performance"},indent=2))
    print("EVIDENCE", evidence)
    return 0 if app.returncode == 0 and second and second.returncode == 0 and temporal.returncode == 0 and all(counts.values()) and counts[9011].get("/ih/v1/test/osc_roundtrip",0)>0 else 1

if __name__ == "__main__":
    raise SystemExit(main())
