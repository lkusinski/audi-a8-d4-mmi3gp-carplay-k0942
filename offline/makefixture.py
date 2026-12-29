import subprocess as sp,re
from pathlib import Path
ff=['ffmpeg','-nostdin','-loglevel','error','-xerror']
b=sp.check_output(ff+['-f','lavfi','-i','color=blue:s=800x480:r=15,drawbox=x=61:y=73:w=411:h=146:color=red:t=fill','-frames:v','2','-c:v','libx264','-threads','1','-tune','zerolatency','-pix_fmt','yuv420p','-profile:v','high','-level:v','3.1','-x264-params','ref=4:aud=1','-f','h264','-'])
parts=re.split(b'\x00\x00\x00?\x01',b)[1:]
cfg=b''.join(b'\0\0\0\1'+x for x in parts if x[0]&31 in (7,8))
frames=[b'\0\0\0\1'+x for x in parts if x[0]&31 in (1,5)]
assert len(frames)==2 and cfg[5]==100 and cfg[7]==31
raw=sp.check_output(ff+['-f','h264','-i','-','-f','rawvideo','-'],input=cfg+b''.join(frames))
assert len(raw)==1152000
def fnv(b):
 v=2166136261
 for x in b:v=((v^x)*16777619)&0xffffffff
 return v
def arr(n,data):
 return 'static const unsigned char '+n+'[]={\n'+',\n'.join(','.join(map(str,data[i:i+24])) for i in range(0,len(data),24))+'};\n'
s='/* Generated test pattern, x264 High 3.1, 800x480. */\n'+arr('cfg',cfg)+arr('idr',frames[0])+arr('pred',frames[1])
s+='static const unsigned check[]={%du,%du};\n'%(fnv(raw[:576000]),fnv(raw[576000:]))
Path('fixture.h').write_text(s)
print(len(cfg),list(map(len,frames)),s.splitlines()[-1])
