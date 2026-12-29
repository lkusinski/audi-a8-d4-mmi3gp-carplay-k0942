import hashlib,struct,subprocess as sp,re,sys
from pathlib import Path
ff=['ffmpeg','-loglevel','error','-nostdin','-xerror']
host=sys.argv[1] if len(sys.argv)>1 else './livehost'
def pack(b,cfg=False):return struct.pack('<I',len(b)+(cfg<<31))+b
def stream(profile,level,ref,count,slices=1,size='720x432'):
 b=sp.check_output(ff+['-f','lavfi','-i','testsrc2=s='+size+':r=15','-frames:v',str(count),'-pix_fmt','yuv420p','-c:v','libx264','-threads','1','-tune','zerolatency','-crf','24','-profile:v',profile,'-level:v',level,'-x264-params',f'ref={ref}:aud=1:keyint=30:slices={slices}','-f','h264','-'])
 units=re.split(b'\x00\x00\x00?\x01',b)[1:]
 frames=[];cfg={}
 for u in units:
    t=u[0]&31
    if t==9:frames.append(b'')
    if t in (7,8):cfg[t]=b'\0\0\0\1'+u
    else:frames[-1]+=b'\0\0\0\1'+u
 assert len(frames)==count
 return pack(cfg[7]+cfg[8],True)+b''.join(pack(x) for x in frames),b
def check(label,b,raw=None,fail=False):
 p=sp.run([host,'run'],input=b,capture_output=True)
 ok=p.returncode==(52 if fail else 0) and (raw is None or raw==p.stdout)
 if not ok: print(p.stderr.decode()[-1800:]);raise RuntimeError((label,p.returncode,len(p.stdout)))
 peak=max([int(x) for x in re.findall(rb'peak=(\d+)',p.stderr)] or [0])
 assert peak<=7077888
 if not fail:assert p.stderr.endswith(b'remaining=0\n')
 print(label,'OK',len(p.stdout)//466560,peak,flush=True)
seq=[];expected=[]
for profile in ['baseline','high']:
 for level in ['3.0','3.1']:
    for ref,slices,count in [(2,1,30),(3,4,15),(4,1,45),(4,4,15)]:
        data,stream1=stream(profile,level,ref,count,slices)
        raw=sp.check_output(ff+['-f','h264','-i','-','-pix_fmt','yuv420p','-f','rawvideo','-'],input=stream1)
        assert len(raw)==466560*count
        check((profile,level,ref,slices),data,raw)
        if ref==4 and slices==1:seq.append(data);expected.append(raw)
check('switch',b''.join(seq),b''.join(expected))
check('long',seq[-1]*10,expected[-1]*10)
check('wrong size',stream('high','3.1',2,1,size='640x384')[0],fail=True)
check('short',pack(b'\0\0\0\1gd\0\x1f',True),fail=True)
check('memory cap',stream('high','3.1',5,5)[0],fail=True)
check('oversize',seq[-1]+pack(b'\0'*131073),fail=True)
check('missing config',pack(b'\0\0\0\1\x65\x80'),fail=True)

