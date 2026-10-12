"""Short native camera observation; no physical intervention or runtime dependency."""
import json, os, socket, struct, subprocess, time
from pathlib import Path
import psutil
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'artifacts/corrections-round2'
project=json.loads((ROOT/'docs/phase6-live.ihub').read_text(encoding='utf-8-sig'))
paths=['/ih/v1/source/video/camera/motion/energy','/ih/v1/source/video/camera/motion/difference','/ih/v1/source/video/camera/scene/luminance']
for source in project['sources']:
    source['running']=source['id'] in ('camera','video_analysis')
project['routes']=[{'id':f'camera_{i}','source':p,'address':p,'enabled':True,'processors':[],'output':{'kind':'osc','host':'127.0.0.1','port':9232}} for i,p in enumerate(paths)]
project['perception'].update(profile=0,face=False,flow=False,detailed_data=False)
project['ui'].update(selected_only=True,enabled_data=paths,previews=['camera','motion'],preview_fps=15,output_hz=30,source_filter='camera',selected_signal=paths[0])
fixture=OUT/'camera-selected.ihub';fixture.write_text(json.dumps(project,indent=2),encoding='utf-8')
env=os.environ.copy();env['PATH']=str(ROOT/'.deps/Qt/6.8.3/msvc2022_64/bin')+os.pathsep+str(Path(os.environ['SystemRoot'])/'System32');env['QT_QPA_PLATFORM']='offscreen';env['QT_QUICK_BACKEND']='software'
sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);sock.bind(('127.0.0.1',9232));sock.settimeout(.1)
values={p:[] for p in paths};samples=[];start=time.monotonic()
with (OUT/'camera-native.log').open('w',encoding='utf-8') as log:
    child=subprocess.Popen([str(ROOT/'build-release/Release/inputhub.exe'),'--project',str(fixture),'--perception-probe','--capture',str(OUT/'camera-native.png'),'--log-dir',str(OUT/'camera-logs')],cwd=ROOT,env=env,stdout=log,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
    process=psutil.Process(child.pid)
    try:
        while child.poll() is None:
            if time.monotonic()-start>25:raise TimeoutError('camera probe')
            try:
                packet,_=sock.recvfrom(65536);address=packet.split(b'\0',1)[0].decode();value=struct.unpack('>d',packet[-8:])[0]
                if address in values:values[address].append(value)
            except socket.timeout:pass
            try:
                cpu=process.cpu_times();samples.append({'seconds':time.monotonic()-start,'cpu':cpu.user+cpu.system,'rss_mb':process.memory_info().rss/1048576})
            except psutil.NoSuchProcess:break
    finally:
        if child.poll() is None:child.kill();child.wait(timeout=5)
sock.close()
report={'exit':child.returncode,'signals':{p:{'received':len(v),'min':min(v) if v else None,'max':max(v) if v else None} for p,v in values.items()},'peak_rss_mb':max(s['rss_mb'] for s in samples)}
steady=[s for s in samples if s['seconds']>3]
if len(steady)>1:
    report['cpu_total_capacity_percent']=100*(steady[-1]['cpu']-steady[0]['cpu'])/(steady[-1]['seconds']-steady[0]['seconds'])/psutil.cpu_count()
(OUT/'camera-native.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2));print((OUT/'camera-native.log').read_text(encoding='utf-8'))
if child.returncode:raise SystemExit(child.returncode)
