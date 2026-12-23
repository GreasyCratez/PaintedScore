"""Standalone MPC build. Run from anywhere with Python 3 and Pillow/numpy. Checks that do not depend on each other run side
by side. `build_all.py test` stops after the engine and Studio tests. The 3D plates are baked art: this never runs Blender."""
import json, os, subprocess, sys, zipfile, wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
p=Path(__file__).resolve().parents[1]
os.chdir(p)
sdk=p.parents[1]
py=sys.executable
sim=sdk/'.sdk-tools/host_sim.exe'
lib='build/native/painted-score.dll'
version=json.loads(Path('plugin.json').read_text())['version']
def run(*args):
    r=subprocess.run([str(a) for a in args],stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    print('> '+' '.join(map(str,args))+'\n'+r.stdout.decode(errors='replace'),flush=True)
    r.check_returncode()
def together(*jobs):
    with ThreadPoolExecutor(4) as pool: list(pool.map(lambda j:run(*j),jobs))
Path('build').mkdir(exist_ok=True)
tests=[(py,'tools/run_tests.py')]
if (Path(os.getenv('PROGRAMFILES',''))/'Google/Chrome/Application/chrome.exe').exists(): tests.append((py,'tests/studio_test.py'))
run(*tests[0])                                  # makes the picture the Studio test opens
for t in tests[1:]: run(*t)
if 'test' in sys.argv: sys.exit(0)
build=[py,sdk/'tools/build.py',p]
run(*build,'--target','native','--no-ui')
run(py,'tools/make_skin.py')
run(py,p.parent/'GreasyCratez-Handbook/tools/logo_check.py',p)
run(*build)
names=json.loads(Path('build/params.json').read_text())['programs']
together((py,sdk/'tools/preview_ui.py',p),(py,'tools/preview_plate.py'),(sdk/'.sdk-tools/preset_report_check.exe',lib),
         *[(sim,lib,'test','--block',b,'--seconds','3','--wav',f'build/test{b}.wav') for b in (32,128,512)],
         *[(sim,lib,'render','--program',i,'--seconds','6','--notes','0:57:106:4.45','--out',f'build/p{i}.wav') for i in range(len(names))])
samples=[]
for i,name in enumerate(names):
    with wave.open(f'build/p{i}.wav','rb') as f:
        data=np.frombuffer(f.readframes(f.getnframes()),dtype='<i2').reshape(-1,2).astype(float)
        sr=f.getframerate()
    peaks=np.max(np.abs(data),axis=0)
    levels=20*np.log10(np.sqrt(np.mean(data**2,axis=0))/32768)
    print(f'{name:16} L/R RMS dBFS {levels.round(1)}  peak {20*np.log10(peaks.max()/32768):.1f}')
    if np.min(peaks)<100 or np.max(peaks)>32000: raise RuntimeError('Silent or clipping program')
    if any(np.array_equal(data,s) for s in samples): raise RuntimeError('Duplicate program')
    samples.append(data)
with wave.open('build/demo.wav','wb') as f:
    f.setparams((2,2,sr,0,'NONE','NONE'))
    for data in samples:
        data[-2205:]*=np.linspace(1,0,2205)[:,None]
        f.writeframes(data.astype('<i2').tobytes())
run(py,sdk/'tools/package.py',p)
with zipfile.ZipFile(p/'dist'/f'painted-score-{version}-mpc.zip') as z:
    if z.testzip() or not all(any(n.endswith(s) for n in z.namelist()) for s in
       ('-arm32.so','-arm64.so','Content/Score Studio.html','TUI.json','Q-Links.json','INSTALL.txt','README.md')):
        raise RuntimeError('Archive incomplete')
print('PASS standalone package')
