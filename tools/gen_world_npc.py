import re,json,numpy as np
exec(open('/tmp/mi/gen.py').read().split('rows=[]')[0])

import glob,os,json as _j
_R='/home/claude/pret/pokeheartgold/'
MSG={}
for f in glob.glob(_R+'files/msgdata/msg/msg_*.json'):
    for m in _j.load(open(f)).get('messages',[]):
        t=m.get('en_US')
        if t is not None: MSG[m['id']]=''.join(t)
def clean(t):
    t=t.replace('\r',' ').replace('\f',' / ').replace('\n',' ').replace('\u000b',' ')
    t=re.sub(r'\{[^}]*\}','[...]',t)
    t=re.sub(r'[\x00-\x1f\ue000-\uf8ff]','',t)
    import unicodedata
    for a,b in (('\u2019',"'"),('\u2018',"'"),('\u201c','"'),('\u201d','"'),('\u2026','...'),('\u2013','-'),('\u2014','-'),('\u2640','(F)'),('\u2642','(M)'),('\u00e9','e'),('\u00c9','E')): t=t.replace(a,b)
    t=unicodedata.normalize('NFKD',t).encode('ascii','ignore').decode()
    return re.sub(r'\s+',' ',t).strip()
LAB={};
for f in sorted(glob.glob(_R+'files/fielddata/script/scr_seq/scr_seq_*.s')):
    b=os.path.basename(f);m=re.match(r'scr_seq_(\d+)_(\w+)\.s$',b)
    if not m or b.endswith('_hdr.s'): continue
    lab={};cur=None
    for ln in open(f).read().split('\n'):
        mm=re.match(r'^(\w+):',ln)
        if mm: cur=mm.group(1);lab[cur]=[];continue
        if cur and ln.startswith('\t'): lab[cur].append(ln.strip())
    LAB[m.group(2)]=lab
CMDS=('NPCMsg','SimpleNPCMsg','GenderMsgBox','TrainerTipsEx','DirectionSignpostEx','NonNPCMsg','NPCMsgVar')
def msgs_of(I,n):
    lab=LAB.get(I,{});L='scr_seq_%s_%03d'%(I,n)
    if L not in lab: return []
    out=[];seen=set()
    def walk(x,d=0):
        if x in seen or x not in lab or len(seen)>40: return
        seen.add(x)
        for ln in lab[x]:
            t=[a for a in re.split(r'[\s,]+',ln) if a]
            if not t: continue
            if t[0] in CMDS:
                for a in t[1:]:
                    if a.startswith('msg_') and a in MSG:
                        c=clean(MSG[a])
                        if c and c not in out: out.append(c)
                        break
            elif t[0].startswith(('GoTo','Call')) and t[0]!='CallStd' and t[-1] in lab: walk(t[-1],d+1)
    walk(L)
    return out

RIB={'SHOCK':'Shock','RELAX':'Relax','CARELESS':'Careless','SMILE':'Smile','ALERT':'Alert','DOWNCAST':'Downcast','SNOOZE':'Snooze'}
def fallback(I,n,sp):
    sp=str(sp)
    f=glob.glob(_R+'files/fielddata/script/scr_seq/scr_seq_*_%s.s'%I)
    if not f: return []
    t=open(f[0]).read();i=t.find('scr_seq_%s_%03d:'%(I,n))
    if i<0: return []
    j=t.find('\nscr_seq_',i+10);blk=t[i:j if j>0 else None]
    m=re.search(r'MonHasRibbon \w+, \w+, RIBBON_(\w+)',blk)
    if m: return ['Ribbon giver: if your lead Pokemon meets the condition, gives the %s Ribbon (once the Weekday Siblings are all met).'%RIB.get(m.group(1),m.group(1).title())]
    if 'PhotoAlbumIsFull' in blk: return ['Photographer: takes a photo of you and your Pokemon for the Pokegear photo album.']
    m=re.search(r'PlayCry SPECIES_(\w+)',blk)
    if m and 'FOLLOWER_MON_STATIC' in sp: return ['%s (legendary Pokemon, battle it by talking to it).'%m.group(1).title()]
    if 'PCWOMAN' in sp: return ['Nurse Joy: heals your Pokemon for free.']
    return []
NTXT=[];NTI={}
def ntxt(msgs):
    s=' | '.join(msgs[:3])
    if len(s)>420: s=s[:417]+'...'
    if s not in NTI: NTI[s]=len(NTXT);NTXT.append(s)
    return NTI[s]
def spr(n):
    n=n.replace('SPRITE_','').replace('_',' ').title()
    return n[:18]

sc=json.load(open('/tmp/sp/scripts.json'))
lm=json.load(open('/tmp/mi/lm.json'))
ids={}
for l in open(R+'include/constants/maps.h'):
    m=re.match(r'#define (MAP_\w+)\s+(\d+)',l)
    if m: ids[m.group(1)]=int(m.group(2))
idname={v:k for k,v in ids.items()}
man1=[x for x in json.load(open('/mnt/user-data/uploads/application/worldpack/manifest.json')) if x[2]>=0]
man2=json.load(open('/mnt/user-data/uploads/application/manifest2.json'))+json.load(open('/mnt/user-data/uploads/application/manifest3.json'))
Z1=np.load('/mnt/user-data/uploads/application/heights.npz');Z2=np.load('/mnt/user-data/uploads/application/heights2.npz');Z3=np.load('/mnt/user-data/uploads/application/heights3.npz')
def H(idx):
    Z=Z1 if 'h%d'%idx in Z1.files else (Z2 if 'h%d'%idx in Z2.files else Z3)
    return Z['h%d'%idx],Z['o%d'%idx]
# shops
mart=open(R+'src/scrcmd_mart.c').read()
arr={m.group(1):re.findall(r'ITEM_\w+',m.group(2)) for m in re.finditer(r'const u16 (_\w+)\[\] = \{(.*?)\};',mart,re.S)}
order=re.findall(r'_[0-9A-F]{8}',re.search(r'const u16 \*_0210FA3C\[\] = \{(.*?)\};',mart,re.S).group(1))
std=[(a,int(b)) for a,b in re.findall(r'\{ (ITEM_\w+),\s*(\d+) \}',re.search(r'_020FBF22\[\] = \{(.*?)\};',mart,re.S).group(1))]
tierbadge={1:0,2:1,3:3,4:5,5:7,6:8}
def iname(c):
    s=c[5:]
    n=itemFrom(s.lower().replace('_',''))
    return n or pretty(c[5:])
shops=[];shopidx={}
def shop(kind,n):
    k=(kind,n)
    if k in shopidx: return shopidx[k]
    if kind=='std':
        txt=', '.join(iname(a)+('' if t==1 else ' (%db)'%tierbadge[t]) for a,t in std)
    else:
        txt=', '.join(iname(a) for a in arr[order[n]]) if n<len(order) else ''
    shops.append(txt);shopidx[k]=len(shops)-1;return shopidx[k]
# special trainers
sptr=[];spidx={}
def sptrainer(c):
    if c in spidx: return spidx[c]
    t=tr[tconst[c]]
    cls=pretty(t['class'].replace('TRAINERCLASS_',''))
    nm=re.sub(r'\{[A-Z]+\}','',t['name']).strip()
    party=[(sconst.get(p['species'],0),p['level']) for p in t['party']][:6]
    sptr.append((cls,nm,party));spidx[c]=len(sptr)-1;return spidx[c]
def lab(t):
    cls=pretty(t['class'].replace('TRAINERCLASS_',''));nm=re.sub(r'\{[A-Z]+\}','',t['name']).strip()
    return cls if nm.lower() in cls.lower() else '%s %s'%(cls,nm)
def dest(h):
    s=pretty(h[4:]).replace('Pokecenter','Pokemon Center').replace('Pokemart','Poke Mart')
    return re.sub(r' 1f$','',s,flags=re.I).replace(' Jp','')
src=open('/tmp/claude-0/s/578215348061/scratchpad/p6/main_gfx.c').read()
mapnames=re.findall(r'\{"([^"]+)", *-?\d+, *-?\d+, *\d+, *\d+, *\d+, *\d+\}',re.search(r'static const MapLoc mapLoc\[NUM_MAPLOC\] = \{(.*?)\n\};',src,re.S).group(1))
# entries grouped per location in order: man1 first then man2
ents=[]
for x in man1+man2: ents.append(x)
ents.sort(key=lambda x:mapnames.index(x[0]))  # stable: man1 before man2 within loc
gidx={ (e[0],e[1]):i for i,e in enumerate(ents)}   # (loc,mapid) -> global index
P=[];out_ents=[];first={};cnt={}
for gi,(loc,mid,idx,w,h,ox,oy) in enumerate(ents):
    const=idname[mid];I=cons[const];z=zones.get(I) or {}
    Hm,o=H(idx)
    def pos(x,zz):
        tx=int(x)-int(o[0]);tz=int(zz)-int(o[1]);hh=0.0
        if 0<=tz<Hm.shape[0] and 0<=tx<Hm.shape[1]: hh=float(Hm[tz,tx])
        return int(round((x+0.5)*8-ox)),int(round((zz+0.5)*(16*0.5*0.8660254)-oy-hh*4.0))
    pts=[]
    for ob in z.get('objects',[]):
        s=str(ob['scriptId'])
        m=re.match(r'std_trainer\((TRAINER_\w+)\)',s)
        if m and m.group(1) in tconst:
            t=tr[tconst[m.group(1)]]
            pts.append((*pos(ob['x'],ob['z']),0,tconst[m.group(1)],lab(t)));continue
        m=re.match(r'std_itemball_(\w+)',s)
        if m:
            it=itemFrom(m.group(1))
            if it: pts.append((*pos(ob['x'],ob['z']),1,0,it))
    for b in z.get('bgs',[]):
        m=re.match(r'std_hiddenitem_(\w+)',str(b['scriptId']))
        if m:
            it=itemFrom(m.group(1))
            if it: pts.append((*pos(b['x'],b['z']),2,0,it))
    for wp in z.get('warps',[]):
        hd=wp.get('header','')
        if hd.startswith('MAP_') and 'UNUSED' not in hd and hd in ids:
            tgt=gidx.get((loc,ids[hd]),-1)
            pts.append((*pos(wp['x'],wp['z']),3,tgt+1,dest(hd)))
    # scripted
    spots={}
    for k in ('objects','bgs','coords'):
        for ob in z.get(k,[]):
            m=re.match(r'_EV_scr_seq_%s_(\d+) \+ 1$'%re.escape(I),str(ob.get('scriptId')))
            if m:
                x=ob['x'];zz=ob['z']
                if k=='coords': x+=ob.get('w',1)//2;zz+=ob.get('h',1)//2
                spots.setdefault(int(m.group(1)),[]).append((x,zz))
    for n,f in sc.get(I,{}).items():
        for (x,zz) in spots.get(int(n),[])[:1]:
            px,py=pos(x,zz)
            for c in dict.fromkeys(f['battle']):
                t=tr[tconst[c]];pts.append((px,py,4,sptrainer(c),lab(t)))
            for sp,lv in f['giftmon'][:2]: pts.append((px,py,5,0,'Gift: %s Lv%d'%(pretty('X_'+sp[8:]),lv)))
            for it in dict.fromkeys(f['giftitem']):
                pts.append((px,py,5,0,'Gift: %s'%iname(it)))
            if f['shop']: pts.append((px,py,6,shop(*f['shop']),'Shop: %s'%('Poke Mart' if f['shop'][0]=='std' else 'Special shop')))
    for ob in z.get('objects',[]):
        sid=str(ob.get('scriptId'))
        m=re.match(r'_EV_scr_seq_%s_(\d+) \+ 1$'%re.escape(I),sid)
        if not m or ob.get('type')==1 and False: continue
        ms=msgs_of(I,int(m.group(1))) or fallback(I,int(m.group(1)),ob.get('spriteId',''))
        if ms: pts.append((*pos(ob['x'],ob['z']),7,ntxt(ms),'NPC: '+spr(ob.get('spriteId','NPC'))))
    for b in z.get('bgs',[]):
        sid=str(b.get('scriptId'))
        m=re.match(r'_EV_scr_seq_%s_(\d+) \+ 1$'%re.escape(I),sid)
        if m and b.get('type') in (0,1):
            ms=msgs_of(I,int(m.group(1)))
            if ms: pts.append((*pos(b['x'],b['z']),8,ntxt(ms),'Sign'))
    pts=[p for p in pts if -30<=p[0]<=w+30 and -30<=p[1]<=h+30]
    pts.sort(key=lambda a:(a[2],a[1],a[0]))
    li=mapnames.index(loc)
    first.setdefault(li,len(out_ents));cnt[li]=cnt.get(li,0)+1
    nm=' '.join(w if re.match(r'^B?\d+F$',w) else w.capitalize() for w in const[4:].split('_'))
    out_ents.append((idx,w,h,ox,oy,nm[:23],len(P),len(pts)));P+=pts
def q(s): return s.replace('\\','').replace('"','')
out='/* generated: world views from the ROM (romfs/world/NNN.pww) with exact spots of trainers, items, doors, special battles, gifts and shops */\n'
out+='typedef struct { short px, py; unsigned char kind; unsigned short ref; const char *lab; } WorldPt;\ntypedef struct { short file; unsigned short w, h; int ox, oy; const char *lab; unsigned short pt0, ptn; } WorldEnt;\n'
out+='typedef struct { const char *cls, *name; unsigned char n, lv[6]; unsigned short sp[6]; } SpTr;\n'
out+='static const char *const shopList[] = {\n'+''.join('    "%s",\n'%q(s) for s in shops)+'};\n'
out+='static const SpTr spTr[] = {\n'
for cls,nm,party in sptr:
    pl=party+[(0,0)]*(6-len(party))
    out+='    { "%s", "%s", %d, {%s}, {%s} },\n'%(q(cls),q(nm),len(party),','.join(str(l) for s,l in pl),','.join(str(s) for s,l in pl))
out+='};\nstatic const WorldPt worldPt[] = {\n'
for p in P: out+='    { %d, %d, %d, %d, "%s" },\n'%(p[0],p[1],p[2],p[3],q(p[4]))
out+='};\nstatic const WorldEnt worldEnt[] = {\n'
for e in out_ents: out+='    { %d, %d, %d, %d, %d, "%s", %d, %d },\n'%e
out+='};\nstatic const unsigned short worldFirst[NUM_MAPLOC] = {%s};\nstatic const unsigned char worldN[NUM_MAPLOC] = {%s};\n'%(','.join(str(first.get(i,0)) for i in range(len(mapnames))),','.join(str(cnt.get(i,0)) for i in range(len(mapnames))))
open('/tmp/sp/world4.c','w').write(out)
import collections
print(len(P),len(out_ents),len(shops),len(sptr),collections.Counter(p[2] for p in P),max(e[7] for e in out_ents))

print(len(NTXT),sum(len(t) for t in NTXT),collections.Counter(p[2] for p in P)[7],max(len(t) for t in NTXT))
import struct
offs=[];blob=b''
for t in NTXT: offs.append(len(blob));blob+=t.encode('ascii','replace')+b'\0'
hdr=8+4*(len(NTXT)+1)
o=b'NPT1'+struct.pack('<I',len(NTXT))+b''.join(struct.pack('<I',hdr+x) for x in offs)+struct.pack('<I',hdr+len(blob))+blob
open('/tmp/sp/npc.bin','wb').write(o);print(len(o))
