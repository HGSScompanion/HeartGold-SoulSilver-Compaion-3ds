#!/usr/bin/env python3
"""Tags every source of the 'TMs and HMs' page of guide.bin (GDE1) as one time or renewable, and gives a TM
whose only renewable source is the Pokewalker the label 'Pokewalker'.  Usage: tm_tags.py in.bin out.bin
Header lines: 'TMnn Name\\1Renewable|Pokewalker|Not renewable'.  Source lines: 'text\\1O' (one time), 'text\\1R' (renewable)
or 'text\\1P' (renewable, Pokewalker)."""
import struct,re,sys
src,dst=sys.argv[1],sys.argv[2]
b=open(src,'rb').read()
ng,n=struct.unpack('<HH',b[4:8]); eo=8+24*ng
groups=[b[8+24*g:8+24*g+24] for g in range(ng)]
pages=[]
for i in range(n):
    e=b[eo+36*i:eo+36*i+36]; off,sz=struct.unpack('<II',e[28:36])
    pages.append([e[:26],e[26],e[27],b[off:off+sz]])
def name(p): return p[0].split(b'\0')[0].decode()
tp=[p for p in pages if name(p)=='TMs and HMs'][0]
ent=[];cur=None;pos=0;data=tp[3];pre=[]
while pos+4<=len(data):
    q=data.index(b'\0',pos+4);st=data[pos];fl=data[pos+2]|(data[pos+3]<<8);t=data[pos+4:q].decode('latin1');pos=q+1
    base=t.split('\1')[0]
    if st==1 and re.match(r'(TM|HM)\d\d ',base): cur=[base,[]];ent.append(cur)
    elif cur is None: pre.append((st,t,fl))
    elif st!=1: cur[1].append((st,t.split('\1')[0],fl))
def kind(t):
    if t.startswith('Pokewalker:'): return 'P'
    if t.startswith(('Shop:','Game Corner prize','BP:')) or 'Lottery' in t or 'Sundays' in t: return 'R'
    return 'O'
def rec(st,t,fl=0): return bytes([st,0x7f,fl&255,fl>>8])+t.encode('latin1')+b'\0'
out=bytearray()
for st,t,fl in pre: out+=rec(st,t,fl)
cnt={'R':0,'P':0,'O':0}; dropped=[]
for base,srcs in ent:
    lines=[]
    gcs=[t for st,t,fl in srcs if t.startswith('Game Corner prize')]
    for st,t,fl in srcs:
        if st==2: lines.append((st,t,fl,None)); continue
        # the Game Corner prize script also shows up as a 'Gift' of its city: keep only the prize line
        m=re.fullmatch(r'Gift: (Goldenrod|Celadon) City',t)
        if m and any(g.startswith('Game Corner prize: '+m.group(1)) for g in gcs): dropped.append((base,t)); continue
        lines.append((st,t,fl,kind(t)))
    ks={k for *_,k in lines if k}
    lab='Renewable' if 'R' in ks else 'Pokewalker' if 'P' in ks else 'Not renewable'
    cnt['R' if lab=='Renewable' else 'P' if lab=='Pokewalker' else 'O']+=1
    out+=rec(1,base+'\1'+lab)
    for st,t,fl,k in lines: out+=rec(st,t+('\1'+k if k else ''),fl)
tp[3]=bytes(out)
head=b'GDE1'+struct.pack('<HH',ng,len(pages))+b''.join(groups)
base=len(head)+36*len(pages)
tab=b'';blob=b''
for p in pages:
    tab+=p[0][:26]+bytes([p[1],p[2]])+struct.pack('<II',base+len(blob),len(p[3])); blob+=p[3]
open(dst,'wb').write(head+tab+blob)
print(len(ent),'entries; labels',cnt,'; dropped duplicate gifts',len(dropped))
for d in dropped: print('  dropped',d)
