"""Loudness, balance and variety of every program, from host_sim renders of the native build. `--trim` rewrites the Volume of the
programs in src/Presets.h towards the target."""
import json, re, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
p=Path(__file__).resolve().parents[1]
sim=p.parents[1]/'.sdk-tools/host_sim.exe'
lib=p/'build/native/painted-score.dll'
names=json.loads((p/'build/params.json').read_text())['programs']
out=p/'build/levels'; out.mkdir(parents=True,exist_ok=True)
first=14; TARGET=-17.5
def play(i,kind):
    f=out/f'{kind}{i}.wav'
    notes={'one':f'0:57:106:4.45','chord':','.join(f'0:{n}:120:4.45' for n in (57,60,64,69))}[kind]
    r=subprocess.run([str(sim),str(lib),'render','--program',str(i),'--seconds','6','--notes',notes,'--out',str(f)],capture_output=True,text=True)
    if r.returncode: raise SystemExit(r.stdout+r.stderr)
    with wave.open(str(f),'rb') as w:
        return np.frombuffer(w.readframes(w.getnframes()),dtype='<i2').reshape(-1,2)/32768,w.getframerate()
def loud(x,sr):                 # K-weighting shape on the spectrum, then the louder 400 ms blocks (rough LUFS)
    X=np.fft.rfft(x,axis=0); f=np.fft.rfftfreq(len(x),1/sr)
    g=f**2/(f**2+60**2)*(1+.58*f**2/(f**2+1700**2))
    y=np.fft.irfft(X*g[:,None],len(x),axis=0); n=int(.4*sr)
    b=[(y[k:k+n]**2).mean(0).sum() for k in range(0,len(y)-n,n//4)]
    b=np.array(b); return 10*np.log10(b[b>b.max()*.05].mean()+1e-12)-.7
def shape(x,sr):                # band energies over time: how alike do two programs sound?
    m=x.mean(1); n=4096; fr=np.array([np.abs(np.fft.rfft(m[k:k+n]*np.hanning(n))) for k in range(0,len(m)-n,n)])
    e=np.unique(np.geomspace(4,1500,33).astype(int)); b=np.array([fr[:,a:c].sum(1) for a,c in zip(e[:-1],e[1:])]).T
    return np.log1p(b*3).ravel()
with ThreadPoolExecutor(8) as pool:
    one=list(pool.map(lambda i:play(i,'one'),range(len(names)))); four=list(pool.map(lambda i:play(i,'chord'),range(len(names))))
db=lambda v:20*np.log10(v+1e-9)
shapes=[shape(*x) for x in one]; mean=np.mean(shapes,axis=0)     # compare what sets a program apart from the average one
shapes=[(v-mean)/np.linalg.norm(v-mean) for v in shapes]
bad=0; gains={}
for i,n in enumerate(names):
    x,sr=one[i]; c,_=four[i]; L=loud(x,sr); rms=np.sqrt((x**2).mean(0)); lean=db(rms[0])-db(rms[1])
    sim_=[float(s@shapes[i]) if k!=i else -1 for k,s in enumerate(shapes)]; j=int(np.argmax(sim_))
    tail=db(np.sqrt((x[-sr//5:]**2).mean())); pk=db(np.abs(c).max()); dc=abs(x.mean(0)).max()
    flags=[t for t,on in (('LEAN',abs(lean)>2),('DC',dc>.01),('QUIET',L<-45),('TWIN of '+names[j],i>=first and sim_[j]>.93),('LEVEL',i>=first and abs(L-TARGET)>2.5)) if on]
    bad+=bool(flags); gains[n]=TARGET-L
    print(f'{i+1:2} {n:18} loud {L:6.1f}  peak {db(np.abs(x).max()):5.1f}  chord peak {pk:5.1f}  L-R {lean:+4.1f}  end {tail:6.1f}  alike {sim_[j]:.3f}  {" ".join(flags)}')
print(len(names),'programs,',len(set(names)),'names,',bad,'flagged')
if '--trim' in sys.argv:
    f=p/'src/Presets.h'; s=f.read_text(encoding='utf-8')
    for n in names[first:]:
        def new(m): return m[1]+str(int(np.clip(round(int(m[2])*10**(gains[n]/20)),25,100)))
        s,k=re.subn(r'(\{"'+re.escape(n)+r'",\{)(\d+)',new,s); assert k==1,n
    f.write_text(s,encoding='utf-8',newline='\n')
