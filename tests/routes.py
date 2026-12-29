from pathlib import Path
exec(Path('compare.py').read_text().split('import os')[0])
for size,level,z in [('720x432','3.0',466560),('800x480','3.1',576000)]:
 data,raw=stream('high',level,4,44,4,size)
 ref=sp.check_output(ff+['-f','h264','-i','-','-pix_fmt','yuv420p','-f','rawvideo','-'],input=raw)
 for mode in range(11):
  p=sp.run([sys.argv[1],str(mode)],input=data,capture_output=True,timeout=25)
  if p.returncode:print(p.stderr.decode()[-1200:]);raise Exception(mode)
  seen=[]
  for off in range(0,len(p.stdout),4+z):
   i=struct.unpack_from('<I',p.stdout,off)[0];seen.append(i)
   if mode==10 and i==7 and seen.count(7)==1:i=6
   assert p.stdout[off+4:off+4+z]==ref[(i-1)*z:i*z],(size,mode,i)
  assert seen[0]==1 and (seen==[1] if mode in (0,8) else seen[-1]==44)
  print('route pass',mode,size,len(seen))

