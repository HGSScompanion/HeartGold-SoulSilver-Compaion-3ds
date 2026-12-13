import struct,os,sys,json,re,collections
from sdat import *
from names import display
S=SDAT('gs.sdat')
MV={int(k):v for k,v in json.load(open('mv.json')).items()}
TAG={'DP':'DP','PL':'Pt','GS':'HGSS'}
WORD={'BUTTON':'Button','DECIDE':'Decide','CANCEL':'Cancel','WARP':'Warp','COIN':'Coin','ALERT':'Alert','ZUKAN':'Pokedex','ZKN':'Pokedex',
'KOUKAN':'Trade','DENSI':'Electronic','BAG':'Bag','CARD':'Card','SLOT':'Slot','BOX':'Box','SHIP':'Ship','TRAIN':'Train','CON':'Contest',
'UG':'Underground','HIROBA':'Plaza','FLOAT':'Float','BALLOON':'Balloon','TIMER':'Timer','VSDEMO':'Versus demo','THLON':'Pokeathlon',
'VOICE':'Voice','KIRAKIRA':'Sparkle','GASA':'Rustle','MEKURU':'Page turn','MIGAKU':'Polish','BOWA':'Bubble','NIGERU':'Run away',
'IREKAE':'Swap','KOUKA':'Effect','POKETCH':'Poketch','SELECT':'Select','CUSTOM':'Customize','CLIMAX':'Climax','CALL':'Call','FCALL':'Phone call',
'BADGE':'Badge','NAMEIN':'Name entry','POKELIST':'Pokemon list','SYU':'Swish','SUTYA':'Throw','LINEAR':'Magnet train','POINT':'Point',
'TAMA':'Ball','IWAOTOSHI':'Rockfall','TERERE':'Chime','EFF':'Effect','FW':'Fireworks','KEZURI':'Scrape','PINPON':'Ding dong','LO':'Lo','ON':'On'}
out=[];seen=set()
for i,nm in enumerate(S.names[0]):
    if S.info[0][i] is None or nm is None or not nm.startswith('SEQ_SE') or 'DUMMY' in nm: continue
    q=S.seq(i)
    if q['fid'] in seen: continue
    seen.add(q['fid'])
    r=nm[7:]; tag=''
    m=re.match(r'(DP|PL|GS)_(.*)',r)
    if m: tag=TAG[m.group(1)]; r=m.group(2)
    m=re.match(r'W(\d+)(.*)$',r)
    if m and int(m.group(1)) in MV:
        d='Move: '+MV[int(m.group(1))]+(' '+m.group(2).strip('_') if m.group(2).strip('_') else '')
    else:
        toks=[t for t in r.split('_') if t]
        o=[]
        for t in toks:
            mm=re.match(r'([A-Za-z]+?)(\d+)?$',t)
            if mm and mm.group(1).upper() in WORD: o.append(WORD[mm.group(1).upper()]+((' '+mm.group(2)) if mm.group(2) else ''))
            else: o.append(t.capitalize() if not t.isdigit() else t)
        d=' '.join(o)
    if re.match(r'\d',d): d='Effect '+d
    if tag: d+=' ('+tag+')'
    if d in ('End','N Seseragi (HGSS)'): continue
    out.append((d[:39],i,q))
out.sort(key=lambda x:x[0].lower())
# make unique
cnt=collections.Counter(d for d,_,_ in out);k=collections.Counter();res=[]
for d,i,q in out:
    if cnt[d]>1:
        k[d]+=1; d=(d[:36]+' '+str(k[d]))[:39]
    res.append((d,i,q))
# merge into existing pack
data=open('music.bin','rb').read()
assert data[:4]==b'PWM1'
ns,nb,nw=struct.unpack('<HHH',data[4:10])
hdr0=16+ns*52+nb*16+nw*8
songs=[data[16+52*j:16+52*j+52] for j in range(ns)]
bls=[data[16+52*ns+16*j:16+52*ns+16*j+16] for j in range(nb)]
wrs=[data[16+52*ns+16*nb+8*j:16+52*ns+16*nb+8*j+8] for j in range(nw)]
blob=bytearray(data[hdr0:]); base0=hdr0
# existing offsets are absolute (hdr0 included); new header larger -> shift all by delta
wid={};bid={}
def addb(b):
    off=len(blob); blob.extend(b)
    while len(blob)%4: blob.append(0)
    return off
newsongs=[];newb=[];neww=[]
def war(w):
    if w not in wid: wid[w]=nw+len(neww)//2; d=S.file(w); neww.append(addb(d)); neww.append(len(d))
    return wid[w]
def bank(b):
    if b not in bid:
        fid,wa=S.bank(b); bid[b]=nb+len(newb)//3; d=S.file(fid); off=addb(d)
        ws=[war(S.wa(w)) if w!=0xFFFF else 0xFFFF for w in wa]; ws=(ws+[0xFFFF]*4)[:4]
        newb.append((off,len(d),ws)); newb.append(None); newb.append(None)
    return bid[b]
for d,i,q in res:
    b=bank(q['bank']); dd=S.file(q['fid']); off=addb(dd)
    newsongs.append((d,b,q['vol'],4,off,len(dd)))
bl2=[x for x in newb if x is not None]
# fix war ids offsets list
wl=[(neww[j],neww[j+1]) for j in range(0,len(neww),2)]
N=ns+len(newsongs);B=nb+len(bl2);W=nw+len(wl)
hdr=16+N*52+B*16+W*8
delta=hdr-hdr0
out=bytearray(b'PWM1'+struct.pack('<HHHH',N,B,W,0)+b'\0'*4)
def shift(rec,fmt_off_positions,size):
    r=bytearray(rec)
    for p in fmt_off_positions:
        v=struct.unpack('<I',r[p:p+4])[0]; r[p:p+4]=struct.pack('<I',v+delta)
    return bytes(r)
for s in songs: out+=shift(s,[44],52)
for d,b,v,c,off,sz in newsongs:
    out+=d.encode()[:39].ljust(40,b'\0')+struct.pack('<HBBII',b,v,c,hdr+off,sz)
for b in bls: out+=shift(b,[0],16)
for off,sz,ws in bl2: out+=struct.pack('<II',hdr+off,sz)+struct.pack('<4H',*ws)
for w in wrs: out+=shift(w,[0],8)
for off,sz in wl: out+=struct.pack('<II',hdr+off,sz)
assert len(out)==hdr
out+=blob
open('music_se.bin','wb').write(out)
print(len(newsongs),len(bl2),len(wl),len(out))
for d,*_ in res[:60]: print(d)
