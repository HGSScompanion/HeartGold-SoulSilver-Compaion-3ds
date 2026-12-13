import struct,os,sys
from sdat import *
from names import display
S=SDAT('gs.sdat')
songs=[]
for i,nm in enumerate(S.names[0]):
    if S.info[0][i] is None or nm is None: continue
    if nm.startswith('SEQ_SE') or 'DUMMY' in nm or 'SILENCE' in nm or nm.startswith('SEQ_PV') or nm=='SEQ_BGM_END' or 'TEST' in nm: continue
    q=S.seq(i); d,c=display(nm); songs.append((i,nm,d,c,q))
war_ids={};wars=[];banks={};bl=[]
def war(w):
    if w not in war_ids: war_ids[w]=len(wars); wars.append(w)
    return war_ids[w]
def bank(b):
    if b not in banks:
        fid,wa=S.bank(b); banks[b]=len(bl); bl.append((fid,[war(S.wa(w)) if w!=0xFFFF else 0xFFFF for w in wa]))
    return banks[b]
srec=[]
for i,nm,d,c,q in songs: srec.append((d,c,bank(q['bank']),q['vol'],q['fid']))
# blobs
blob=bytearray(); 
def add(data):
    off=len(blob); blob.extend(data); 
    while len(blob)%4: blob.append(0)
    return off
sd=[];bd=[];wd=[]
for d,c,b,v,fid in srec:
    data=S.file(fid); sd.append((add(data),len(data)))
for fid,w in bl:
    data=S.file(fid); bd.append((add(data),len(data)))
for w in wars:
    data=S.file(w); wd.append((add(data),len(data)))
hdr=16+len(srec)*52+len(bl)*16+len(wars)*8
out=bytearray(b'PWM1'+struct.pack('<HHHH',len(srec),len(bl),len(wars),0)+b'\0'*4)
for (d,c,b,v,fid),(o,z) in zip(srec,sd):
    out+=d.encode()[:39].ljust(40,b'\0')+struct.pack('<HBBII',b,v,c,hdr+o,z)
for (fid,w),(o,z) in zip(bl,bd):
    out+=struct.pack('<II',hdr+o,z)+struct.pack('<4H',*[x if x!=0xFFFF else 0xFFFF for x in w+[0xFFFF]*(4-len(w))][:4])
for o,z in wd: out+=struct.pack('<II',hdr+o,z)
assert len(out)==hdr
out+=blob
open('music.bin','wb').write(out)
print(len(srec),len(bl),len(wars),len(out))
