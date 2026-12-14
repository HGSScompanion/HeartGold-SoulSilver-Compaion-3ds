#!/usr/bin/env python3
"""Remove the static 'Moves: <type>' and 'Abilities' pages from guide.bin (GDE1): the Move Dex and Ability Dex on the HOME menu replace them."""
import struct,sys
src,dst=sys.argv[1],sys.argv[2]
b=open(src,'rb').read()
ng,n=struct.unpack('<HH',b[4:8]); eo=8+24*ng
groups=[b[8+24*g:8+24*g+24] for g in range(ng)]
pages=[]
for i in range(n):
    e=b[eo+36*i:eo+36*i+36]; off,sz=struct.unpack('<II',e[28:36])
    pages.append([e[:26],e[26],e[27],b[off:off+sz]])
nm=lambda p:p[0].split(b'\0')[0].decode()
keep=[p for p in pages if not (nm(p).startswith('Moves: ') or nm(p)=='Abilities')]
head=b'GDE1'+struct.pack('<HH',ng,len(keep))+b''.join(groups)
base=len(head)+36*len(keep); tab=b''; blob=b''
for p in keep:
    tab+=p[0][:26]+bytes([p[1],p[2]])+struct.pack('<II',base+len(blob),len(p[3])); blob+=p[3]
open(dst,'wb').write(head+tab+blob)
print(len(pages),'->',len(keep))
