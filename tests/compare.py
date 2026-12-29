import hashlib,struct,subprocess as sp,re,sys
from pathlib import Path
ff=['../rx15/ffmpeg','-loglevel','error','-nostdin','-xerror']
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

import os
def clamp(x):return max(0,min(x,255))
for mode,slices in [(40,1),(41,4),(42,1),(43,4)]:
 data,raw=stream('high','3.1',4,60,slices)
 ref=sp.check_output(ff+['-f','h264','-i','-','-pix_fmt','yuv420p','-f','rawvideo','-'],input=raw)
 proc=sp.run([sys.argv[1],str(mode)],input=data,capture_output=True,timeout=40)
 print(proc.stderr.decode()[-550:])
 assert proc.returncode==0 and len(proc.stdout)==60*800*480*4 and len(ref)==60*466560
 assert b'remaining=0' in proc.stderr
 digest=hashlib.sha256(proc.stdout).digest()
 if mode==40:gold={}
 assert gold.setdefault(slices,digest)==digest
 for i in range(60):
  for x in [0,1,79,132,200,318,319,400,798,799]:
   for y in [0,1,17,128,191,239,240,478,479]:
    sx=x*9//10;sy=y*9//10;uv=sy//2*360+sx//2
    j=466560*i
    l=ref[j+sy*720+sx]-16;u=ref[j+311040+uv]-128;v=ref[j+388800+uv]-128
    expected=bytes([clamp((298*l+516*u+128)>>8),clamp((298*l-100*u-208*v+128)>>8),clamp((298*l+409*v+128)>>8),255])
    k=(i*800*480+y*800+x)*4
    assert proc.stdout[k:k+4]==expected,(i,x,y)
 print('pipeline pass',mode,slices,60,5400)
