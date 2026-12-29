from pathlib import Path
exec(Path('compare.py').read_text().split('import os')[0])
import ctypes as c,tempfile
m=c.CDLL('./movie.so')
h=c.create_string_buffer(4096);slot=c.create_string_buffer(65536)
for size,level,valid in [('720x432','3.0',1),('800x480','3.1',1),('640x352','3.0',0),('800x480','4.0',0)]:
 data,raw=stream('high',level,4,12,4,size)
 def units(data):
  while data:
   n=struct.unpack_from('<I',data)[0]&0x7fffffff
   yield data[4:4+n];data=data[n+4:]
 cfg,*frames=units(data)
 assert m.movie_high(cfg,len(cfg))==valid
 assert (m.movie_init(h,cfg,len(cfg))==0)==valid
 if not valid:continue
 assert struct.pack('>HH',*map(int,size.split('x'))) in h.raw
 with tempfile.TemporaryDirectory() as d:
  file=Path(d)/'test.mp4'
  with file.open('wb') as f:
   f.write(h.raw)
   for x in frames:
    assert m.movie_slot(slot,x,len(x))==0
    f.write(slot.raw)
  opt=['-frames:v','6','-pix_fmt','yuv420p','-f','rawvideo','-']
  ref=sp.check_output(ff+['-f','h264','-i','-']+opt,input=raw)
  actual=sp.check_output(ff+['-threads','1','-i',str(file)]+opt)
  assert ref==actual and len(ref)>2500000
  print(size,'MP4 PASS')
assert m.movie_slot(slot,b'',65537)!=0
print('reject PASS')
