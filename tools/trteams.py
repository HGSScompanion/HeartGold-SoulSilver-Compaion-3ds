# builds romfs/trteams.bin ("TRT1") from the pret/pokeheartgold clone
# header: 'TRT1', u16 nTrainers, u16 nSp, u16 spId[nSp], u32 off[nTrainers+1], then per trainer: u8 n, u8 flags(bit0 double),
#   per mon (16 bytes): u8 level, u8 abil(0 either,1 first,2 second), u16 species, u16 item, u16 moves[4], u8 ability1, u8 ability2
import json,re,struct,sys
from mv import narc,R
def consts(f,pre):
    d={}
    for l in open(R+'include/constants/'+f):
        m=re.match(r'#define (%s\w+)\s+(\d+)'%pre,l)
        if m: d[m.group(1)]=int(m.group(2))
    return d
SP=consts('species.h','SPECIES_');MV=consts('moves.h','MOVE_');IT=consts('items.h','ITEM_');AB=consts('abilities.h','ABILITY_')
tr=json.load(open(R+'files/poketool/trainer/trainers.json'))['trainers']
pers=json.load(open(R+'files/poketool/personal/personal.json'))['baseStats']
wo=narc(R+'files/poketool/personal/wotbl.narc')
def learn(sp,lv):
    if sp>=len(wo): return [0]*4
    d=wo[sp];ms=[]
    for i in range(0,len(d)-1,2):
        v=struct.unpack('<H',d[i:i+2])[0]
        if v==0xFFFF: break
        if (v>>9)<=lv and (v&0x1FF) not in ms: ms.append(v&0x1FF)
    ms=ms[-4:]
    return ms+[0]*(4-len(ms))
out=[];offs=[]
for t in tr:
    offs.append(len(out) and sum(len(x) for x in out) or 0) if False else None
blobs=[]
for t in tr:
    b=bytes([len(t['party']),1 if t['double'] else 0])
    for p in t['party']:
        sp=SP[p['species']]&0x3FF
        ab=2 if p.get('abilityOverride')=='TRPOKE_ABILITY_OVERRIDE_SECOND' else (1 if p.get('abilityOverride')=='TRPOKE_ABILITY_OVERRIDE_FIRST' else 0)
        item=IT.get(p['item'],0) if 'item' in p else 0
        mv=[MV.get(m,0) for m in p['moves']] if 'moves' in p else learn(sp,p['level'])
        mv=(mv+[0]*4)[:4]
        ab1,ab2=[AB.get(a,0) for a in (pers[sp]['abilities'] if sp<len(pers) else ['ABILITY_NONE']*2)]
        b+=struct.pack('<BBHH4HBB',p['level'],ab,sp,item,*mv,ab1,ab2)
    blobs.append(b)
# special-trainer ids: match the app's spTr table (class, name, party) to trainers
src=open(sys.argv[1]).read()
sptab=re.search(r'static const SpTr spTr\[\] = \{(.*?)\n\};',src,re.S).group(1)
names={}
for i,t in enumerate(tr):
    nm=re.sub(r'\{[A-Z]+\}','',t['name']).strip()
    key=(nm,tuple((SP[p['species']]&0x3FF,p['level']) for p in t['party'][:6]))
    names.setdefault(key,i)
spid=[]
for m in re.finditer(r'\{ "[^"]*", "([^"]*)", (\d+), \{([\d,]*)\}, \{([\d,]*)\} \}',sptab):
    n=int(m.group(2));lv=[int(x) for x in m.group(3).split(',')][:n];sp=[int(x) for x in m.group(4).split(',')][:n]
    spid.append(names.get((m.group(1),tuple(zip(sp,lv))),0xFFFF))
print('special',len(spid),'unmatched',spid.count(0xFFFF))
hdr=b'TRT1'+struct.pack('<HH',len(tr),len(spid))+b''.join(struct.pack('<H',x) for x in spid)
base=len(hdr)+4*(len(tr)+1)
o=base;ol=[]
for b in blobs: ol.append(o);o+=len(b)
ol.append(o)
open(sys.argv[2],'wb').write(hdr+b''.join(struct.pack('<I',x) for x in ol)+b''.join(blobs))
print(len(tr),o)
