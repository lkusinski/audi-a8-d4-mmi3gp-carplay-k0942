import struct
rows=list(struct.iter_unpack('6B',open('extra.bin','rb').read()))
assert len(rows)==2816
for i,j,k,r,w,b in rows:
 expected=[0,3,3,2,3,2,4,3*j,3*j,3*j,3][k]
 assert (r,b,w)==(expected,0,int(k!=10 and (not j or k!=9))),(i,j,k,r,w,b,expected)
print(len(rows),'passed')
