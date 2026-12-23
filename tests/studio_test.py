"""Exercise the standalone editor in an isolated headless Chrome process on generated files."""
import base64, subprocess, os, tempfile, threading, queue
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import unquote
from pathlib import Path
p=Path(__file__).resolve().parents[1]
source=(p/'Content/Score Studio.html').read_text(encoding='utf8')
pic=base64.b64encode((p/'build/fixtures/Content/1.png').read_bytes()).decode()
test="""
(async()=>{
 const check=v=>{if(!v)throw Error('studio check failed')};
 const orig=a.slice();
 $('clear').click();check(!a.some(Boolean));$('undo').click();check(a.join()==orig.join());
 $('fit').value='Stretch';
 const bytes=Uint8Array.from(atob('IMAGE'),c=>c.charCodeAt(0));
 await load(new File([bytes],'Example.png',{type:'image/png'}));
 check(a[0]===3 && a[63+23*64]===2 && a[18*64+20]===1);
 $('negative').click();check(a[0]===0);$('undo').click();check(a[0]===3);
 $('reverse').click();check(a[63]===3);$('undo').click();
 const bank=audition(new OfflineAudioContext(1,48000,48000));
 check(bank.getChannelData(0).some(t=>Math.abs(t)>.01));
 // A rising two-note WAV must land on its own rows in its own halves.
 $('scale').selectedIndex=1;$('lowest').value='60';
 const n=48000,dv=new DataView(new ArrayBuffer(44+2*n)),w=(o,t)=>[...t].forEach((c,i)=>dv.setUint8(o+i,c.charCodeAt(0)));
 w(0,'RIFF');dv.setUint32(4,36+2*n,true);w(8,'WAVEfmt ');dv.setUint32(16,16,true);dv.setUint16(20,1,true);dv.setUint16(22,1,true);
 dv.setUint32(24,24000,true);dv.setUint32(28,48000,true);dv.setUint16(32,2,true);dv.setUint16(34,16,true);w(36,'data');dv.setUint32(40,2*n,true);
 for(let i=0;i<n;i++)dv.setInt16(44+2*i,12000*Math.sin(2*Math.PI*i/24000*261.6256*2**((i<n/2?4:16)/12)),true);
 await hear(new File([dv.buffer],'Two.wav',{type:'audio/wav'}));
 check(a[(23-4)*64+12]===3 && a[(23-16)*64+50]===3 && a[(23-16)*64+12]===0 && a[(23-4)*64+50]===0 && a[(23-8)*64+12]===0);
 let target='';HTMLAnchorElement.prototype.click=function(){target=this.download;check(this.href.startsWith('data:image/png'))};
 $('slot').value='6';$('save').click();check(target==='6.png');
 fetch('REPLY/STUDIO_OK',{mode:'no-cors'});
})().catch(e=>fetch('REPLY/FAIL '+encodeURIComponent(e.stack),{mode:'no-cors'}))
""".replace('IMAGE',pic)
browser=Path(os.getenv('PROGRAMFILES',''))/'Google/Chrome/Application/chrome.exe'
# The page reports to a one-shot server on this computer: audio decoding needs real time, which --dump-dom does not give it.
answer=queue.Queue()
class Reply(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(204); self.end_headers(); answer.put(unquote(self.path[1:]))
    def log_message(self,*_): pass
server=HTTPServer(('127.0.0.1',0),Reply)
threading.Thread(target=server.serve_forever,daemon=True).start()
with tempfile.TemporaryDirectory(dir=p/'build',ignore_cleanup_errors=True) as temp:
    page=Path(temp)/'test.html'
    page.write_text(source.replace('</script>',test.replace('REPLY','http://127.0.0.1:%d'%server.server_port)+'</script>'),encoding='utf8')
    proc=subprocess.Popen([browser,'--headless','--disable-gpu','--disable-background-networking','--no-first-run',
                           '--user-data-dir='+str(Path(temp)/'profile'),page.as_uri()],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try: result=answer.get(timeout=25)
    finally: proc.terminate(); proc.wait(10)
if result!='STUDIO_OK': raise RuntimeError(result)
print('PASS Studio image import, sound analysis, pen history, mirror, invert, audition and numbered PNG export')
