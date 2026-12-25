"""Create bounded image fixtures in build/ only, then run the real synthesis and drawing code."""
import os, shutil, subprocess, sys
from pathlib import Path
from PIL import Image,ImageDraw
p=Path(__file__).resolve().parents[1]
os.chdir(p)
sdk=p.parents[1]
fixtures=p/'build/fixtures/Content'
fixtures.mkdir(parents=True,exist_ok=True)
im=Image.new('L',(640,240))
d=ImageDraw.Draw(im)
for x,y,b in [(0,0,255),(63,23,170),(20,18,85)]: d.rectangle((x*10,y*10,x*10+9,y*10+9),b)
for i,ext in enumerate(('png','jpg','bmp'),1): im.save(fixtures/f'{i}.{ext}',quality=98)
docs=p/'build/fixtures/Documents'                 # a drive to walk through
shutil.rmtree(docs,ignore_errors=True)
(docs/'Trips/Deep/Deeper').mkdir(parents=True); (docs/'Many').mkdir(); (docs/'Empty').mkdir()
im.save(docs/'Trips/Deep/Deeper/found.png'); (docs/'Trips/notes.txt').write_text('no picture')
for i in range(30): (docs/f'Many/f{i:02}').mkdir()
im.save(docs/'Many/f20/last.png')
(fixtures/'4.png').write_bytes(b'broken')
Image.new('L',(5001,5001),255).save(fixtures/'5.png')
py=sdk/'.sdk-tools/zigenv'/('Scripts/python.exe' if os.name=='nt' else 'bin/python')
exe=p/'build'/('score_test.exe' if os.name=='nt' else 'score_test')
subprocess.run([py,'-m','ziglang','c++','-O2','-std=c++17','-Wall','-Wextra','-Isrc','-I'+str(sdk/'framework'),'tests/score_test.cpp','-o',exe],check=True)
subprocess.run([exe],env=dict(os.environ,MPC_PLUGIN_FOLDER=str(fixtures.parent),MPC_USER_FOLDER=str(docs)),check=True)
