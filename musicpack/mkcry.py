import struct,re
from sdat import *
S=SDAT('gs.sdat')
ents=[]
for i,n in enumerate(S.names[3]):
    m=n and re.match(r'WAVE_ARC_PV',n)
    if not m: continue
    f=S.file(S.wa(i)); o=struct.unpack_from('<I',f,0x3C)[0]
    t,lp,rate,_,ls,ln=struct.unpack_from('<BBHHHI',f,o)
    assert t==0
    ents.append((i,rate,f[o+12:o+12+(ls+ln)*4]))
ents.sort()
hdr=8+12*len(ents); out=bytearray(b'PWC1'+struct.pack('<HH',len(ents),0)); data=bytearray()
for sp,rate,d in ents:
    out+=struct.pack('<HHII',sp,rate,hdr+len(data),len(d)); data+=d
open('cries.bin','wb').write(out+data)
print(len(ents),len(out)+len(data),[e[0] for e in ents][-6:], [e[0] for e in ents if e[0]>493])
