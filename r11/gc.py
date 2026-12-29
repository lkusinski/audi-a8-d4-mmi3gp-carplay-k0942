# SH ELF32. Trim unreferenced sections on SDKs ignoring --gc-sections.
import sys,struct,re,collections
from pathlib import Path
defs={}; nodes={}; edges=collections.defaultdict(set);live=set()
for obj in map(Path,sys.argv[1:]):
 b=obj.read_bytes()
 assert b[:6]==b'\x7fELF\x01\x01' and struct.unpack_from('<HH',b,16)==(1,42)
 off,=struct.unpack_from('<I',b,32)
 stride,n,idx=struct.unpack_from('<HHH',b,46)
 secs=[struct.unpack_from('<10I',b,off+i*stride) for i in range(n)]
 def string(i,k):
    start=secs[i][4]+k
    return b[start:b.index(0,start)].decode()
 sym=[]
 for j,(name,t,flags,addr,pos,size,link,info,align,ent) in enumerate(secs):
    key=obj,j
    if flags&2:
        name=string(idx,name)
        nodes[key]=(name,size)
        if not re.fullmatch(r'\.(text|rodata|data|bss)\.[A-Za-z_][A-Za-z_0-9.]*',name):live.add(key)
    if t==2:
        for z in range(pos,pos+size,ent):
            sn,val,length,attr,x,ndx=struct.unpack_from('<IIIBBH',b,z)
            label=string(link,sn)
            if ndx and ndx<n and attr>>4 and label:
                if label in defs:live.update([defs[label],(obj,ndx)])
                defs[label]=obj,ndx
            sym.append((obj,ndx) if ndx else label)
 for j,(name,t,flags,addr,pos,size,link,info,align,ent) in enumerate(secs):
    if t in (4,9):
        for z in range(pos,pos+size,ent):
            target=sym[struct.unpack_from('<I',b,z+4)[0]>>8]
            edges[obj,info].add(target)
live.add(defs['main'])
todo=list(live)
while todo:
 for k in edges[todo.pop()]:
    if isinstance(k,str):k=defs.get(k)
    if k and k not in live:live.add(k);todo.append(k)
unused=set(nodes)-live
print('SECTIONS { /DISCARD/ : {')
seen=set()
for f,j in sorted(unused):
 name,size=nodes[f,j]
 if not size:continue
 assert re.fullmatch('[A-Za-z0-9_.-]+',f.name)
 assert not any(obj==f and nodes.get((obj,x),('',))[0]==name for obj,x in live)
 print(' %s(%s)'%(str(f),name))
print('} }')
print('unused SH bytes',sum(nodes[k][1] for k in unused),file=sys.stderr)

