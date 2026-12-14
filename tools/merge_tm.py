#!/usr/bin/env python3
"""Merge the 'TM availability' page into 'TMs and HMs' of guide.bin (GDE1). Usage: merge_tm.py in.bin out.bin
The merged page has dyn=6: header lines 'TMnn Name\\1Renewable|Not renewable', followed by every place the TM can be had."""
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
# parse the existing page: header lines (st 1) 'TM01 Name' then source lines
ent=[];cur=None;pos=0;data=tp[3]
while pos+4<=len(data):
    q=data.index(b'\0',pos+4);st=data[pos];fl=data[pos+2]|(data[pos+3]<<8);t=data[pos+4:q].decode('latin1');pos=q+1
    base=t.split('\1')[0]
    if st==1 and re.match(r'(TM|HM)\d\d ',base): cur=[base,[]];ent.append(cur)
    elif cur is not None and st!=1: cur[1].append((t.strip(),fl))
shopA=[70,17,54,83,16,33,22,52,38,25,14,15]
shopB=[21,27,87,78,12,41,20,28,76,55,72,79]
gcG=[(90,2000),(75,4000),(44,6000),(35,10000),(13,10000),(24,10000)]
gcC=[(58,2000),(32,4000),(10,6000),(29,10000),(74,10000),(68,15000)]
bp=[(40,40),(31,40),(89,40),(81,64),(71,80),(26,80),(30,64),(53,64),(36,80),(59,80),(6,32),(73,32),(61,32),(45,32),(8,48),(4,48)]
walk=[(18,'Dim Cave',6000,20),(11,'Blue Lake',5000,20),(37,'Town Outskirts',5000,20),(7,'Icy Mountain Rd.',6000,20),(68,'White Lake',10000,1),(15,'Quiet Cave',10000,1),(29,"Night Sky's Edge",10000,1)]
ren={}
def add(k,s): ren.setdefault(k,[]).append(s)
for k in shopA: add(k,'Shop: Goldenrod Dept. Store, TM counter (buy)')
for k in shopB: add(k,'Shop: Celadon Dept. Store, TM counter (buy)')
for k,c in gcG: add(k,'Game Corner prize: Goldenrod, %d coins'%c)
for k,c in gcC: add(k,'Game Corner prize: Celadon, %d coins'%c)
for k,c in bp: add(k,'BP: Battle Frontier prize counter, %d BP'%c)
for k,c,w,pc in walk: add(k,'Pokewalker: %s course, %d W, %d%% chance'%(c,w,pc))
add(27,'Gift: Goldenrod Dept. Store 5F, Sundays (lead Pokemon happy)'); add(21,'Gift: Goldenrod Dept. Store 5F, Sundays (lead Pokemon not happy)')
add(42,'Goldenrod Lottery Corner prize (random, matching number)')
def rec(st,t,fl=0): return bytes([st,0x7f,fl&255,fl>>8])+t.encode('latin1')+b'\0'
out=bytearray()
out+=rec(1,'TM AND HM LOCATIONS')
out+=rec(2,'Renewable: you can get more copies later.')
out+=rec(2,'[x] = already got it, going by your last save.')
nren=0
for base,srcs in ent:
    m=re.match(r'(TM|HM)(\d\d) ',base)
    renew=m.group(1)=='TM' and int(m.group(2)) in ren
    nren+=renew
    out+=rec(1,base+'\1'+('Renewable' if renew else 'Not renewable'))
    if renew:
        for s in ren[int(m.group(2))]: out+=rec(0,s)
    seen=set()
    for t,fl in srcs:
        if 'Sold at a Department Store' in t or 'no location data' in t: continue
        if (t,fl) in seen: continue
        seen.add((t,fl)); out+=rec(0,t,fl)
    if m.group(1)=='HM': out+=rec(2,'HMs are never used up.')
tp[3]=bytes(out); tp[2]=6
pages=[p for p in pages if name(p)!='TM availability']
head=b'GDE1'+struct.pack('<HH',ng,len(pages))+b''.join(groups)
base=len(head)+36*len(pages)
tab=b'';blob=b''
for p in pages:
    tab+=p[0][:26]+bytes([p[1],p[2]])+struct.pack('<II',base+len(blob),len(p[3])); blob+=p[3]
open(dst,'wb').write(head+tab+blob)
print(len(ent),'entries',nren,'renewable',len(pages),'pages')
