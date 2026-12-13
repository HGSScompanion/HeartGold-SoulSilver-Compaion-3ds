import re,json,struct,textwrap,collections,csv
R='/home/claude/pret/pokeheartgold/'
# ---------- helpers ----------
sp=json.load(open(R+'files/msgdata/msg/msg_0237.json'))['messages']
def SP(c):
    n=int(re.search(r'\d+',[l for l in open(R+'include/constants/species.h') if re.match(r'#define %s\s'%c,l)][0].split()[2]).group())
    return spname(n)
def spname(n):
    t=''.join(sp[n]['en_US'])
    t=t.replace('♀','(F)').replace('♂','(M)').title().replace("'D","'d").replace('Mr. Mime','Mr. Mime')
    return t
SPNUM={}
for l in open(R+'include/constants/species.h'):
    m=re.match(r'#define (SPECIES_\w+)\s+(\d+)\s*$',l)
    if m: SPNUM[m.group(1)]=int(m.group(2))
def S(c): return spname(SPNUM[c])
DAY=['Sun','Mon','Tue','Wed','Thu','Fri','Sat']
DAYF=['Sunday','Monday','Tuesday','Wednesday','Thursday','Friday','Saturday']
def mask(days): return sum(1<<d for d in days)
ALL=0x7F
STY={'n':0,'h':1,'d':2,'g':3,'r':4,'c':5,'y':6}
class Page:
    def __init__(s,name,grp,dyn=0): s.name=name;s.grp=grp;s.dyn=dyn;s.lines=[]
    def add(s,style,text,dm=ALL,flag=None,w=56,indent=''):
        text=text.replace('é','e').replace('’',"'").replace('‘',"'").replace('“','"').replace('”','"').replace('…','...').replace('–','-').replace('—','-').replace('♂','(M)').replace('♀','(F)')
        parts=text.split('\x01')
        if len(parts)==1:
            for i,l in enumerate(textwrap.wrap(text,w,subsequent_indent=indent) or ['']):
                s.lines.append((STY[style],dm,(flag+1) if (flag is not None and i==0) else 0,l))
        else:
            s.lines.append((STY[style],dm,(flag+1) if flag is not None else 0,text))
    def blank(s): s.lines.append((0,ALL,0,''))
pages=[]
def page(name,grp,dyn=0):
    p=Page(name,grp,dyn);pages.append(p);return p
GROUPS=['Today','Contests and Safari','Your game']
# ---------- bug contest ----------
bc=page('Bug-Catching Contest',1)
bc.add('h','BUG-CATCHING CONTEST')
bc.add('n','Held in the National Park on Tuesday, Thursday and Saturday. Talk to the man at the gate. You get 20 Sport Balls and can only bring your lead Pokemon. The contest ends after a time limit or when the balls run out; you can keep only one caught Pokemon.',indent='  ')
bc.add('n','The judges score your bug on its species, level, HP and stats. Each species has a base score (the points below).',indent='  ')
bc.blank()
bc.add('h','PRIZES')
bc.add('n','1st place: Sun Stone (before the National Dex). After the National Dex: one of Sun, Moon, Fire, Thunder, Water, Leaf, Shiny, Dusk, Dawn or Oval Stone, picked at random.',indent='  ')
bc.add('n','2nd: Everstone    3rd: Sitrus Berry    4th and below: Shed Shell')
bc.blank()
rows=list(csv.reader(open(R+'files/data/mushi/mushi_encount.csv')))[1:]
sets=[('Before the National Dex (every contest day)',rows[0:10]),('Tuesday (after the National Dex)',rows[10:20]),('Thursday (after the National Dex)',rows[20:30]),('Saturday (after the National Dex)',rows[30:40])]
for title,rs in sets:
    bc.add('h',title.upper())
    prev=100
    for i,(c,lo,hi,rate,score) in enumerate(rs):
        pct=(100-int(rate)) if i==0 else int(rows[0][0] and 0) or 0
        rates=[int(r[3]) for r in rs]
        pct=100-rates[0] if i==0 else rates[i-1]-rates[i] if i<9 else rates[8]
        bc.add('n','%s\x01Lv %s-%s   %d%%   %s pts'%(S(c),lo,hi,pct,score))
    bc.blank()
tr=list(csv.reader(open(R+'files/data/mushi/mushi_trainer.csv')))[1:]
bc.add('h','THE OTHER CONTESTANTS')
bc.add('n','Five of ten rival bug catchers enter each time, each with a bug and a score. Rivals who bring a Scyther or Pinsir score around 300-320, so those two are the best catches.',indent='  ')
# ---------- safari ----------
J=json.load(open(R+'files/arc/safari_enc.json'))['encounters']
sf=page('Safari Zone overview',1)
sf.add('h','SAFARI ZONE')
sf.add('n','The Safari Zone has 12 areas: Plains, Meadow, Savannah, Peak, Rocky Beach, Wetland, Forest, Swamp, Marshland, Wasteland, Mountain and Desert. You set up six at a time at the gate. Every area has its own Pokemon, which change with the time of day.',indent='  ')
sf.blank()
sf.add('h','OBJECTS')
sf.add('n','You can place up to 30 objects in the Safari Zone. They decide which extra Pokemon show up (see each area page). The object types:',indent='  ')
sf.add('n','Plains: Shrubbery, Red Flower, White Flower',indent='    ')
sf.add('n','Forest: Tree, Stump, Branches',indent='    ')
sf.add('n','Peak: Small Rock, Big Rock, Mossy Rock',indent='    ')
sf.add('n','Water: Puddle, Fountain, Water Hole',indent='    ')
sf.add('n','Decor only (no effect on Pokemon): Bench, fences, Signboard, statue, flag, lamp, guideposts, Trash Can.',indent='    ')
sf.blank()
sf.add('h','OBJECT POINTS')
sf.add('n','Each Plains, Forest, Peak or Water object in an area earns points of its type: 1 point at first, up to 7 as that area levels up (Plains rises first, Water last). An extra Pokemon shows up once your points of the listed type are high enough. Decor never counts.',indent='  ')
sf.blank()
sf.add('n','The area pages list the Pokemon in slot order (the first listed is the most common). Levels and species are for the Pokemon that appear without objects, followed by the objects needed for each extra one.',indent='  ')
AREAN={'PLAINS':'Plains','MEADOW':'Meadow','SAVANNAH':'Savannah','PEAK':'Peak','ROCKY_BEACH':'Rocky Beach','WETLAND':'Wetland','FOREST':'Forest','SWAMP':'Swamp','MARSHLAND':'Marshland','WASTELAND':'Wasteland','MOUNTAIN':'Mountain','DESERT':'Desert'}
OT={'PLAINS':'Plains','FOREST':'Forest','PEAK':'Peak','WATER':'Water'}
def merge(lst):
    d=collections.OrderedDict()
    for m in lst:
        n=S(m['species']);lv=m['level']
        if n in d: d[n]=(min(d[n][0],lv),max(d[n][1],lv))
        else: d[n]=(lv,lv)
    return d
def fmtd(d): return ', '.join('%s %d'%(n,a) if a==b else '%s %d-%d'%(n,a,b) for n,(a,b) in d.items())
for a in J:
    key=a['area'].replace('SAFARI_ZONE_AREA_','')
    p=page('Safari: '+AREAN[key],1)
    p.add('h','SAFARI ZONE: '+AREAN[key].upper())
    for meth,title in (('land','WALKING'),('surf','SURFING'),('oldrod','OLD ROD'),('goodrod','GOOD ROD'),('superrod','SUPER ROD')):
        m=a[meth]
        p.blank();p.add('c',title)
        for tb,lab in (('morn','Morning'),('day','Day'),('nite','Night')):
            p.add('n','%s: %s'%(lab,fmtd(merge(m['mons'][tb]))),indent='    ')
        if m['bonus_mons']:
            p.add('d','Extra Pokemon (needs object points):')
            for b in m['bonus_mons']:
                cond=' + '.join('%d %s'%(c['count'],OT[c['object_type'].replace('SAFARI_ZONE_OBJECT_TYPE_','')]) for c in b['conditions']) or 'none'
                sm=[b[t] for t in ('morn','day','nite')]
                if len({x['species'] for x in sm})==1:
                    lv=sorted({x['level'] for x in sm}); txt='%s Lv %s'%(S(sm[0]['species']),'-'.join(map(str,[lv[0],lv[-1]])) if lv[0]!=lv[-1] else lv[0])
                else:
                    txt='morn %s, day %s, night %s (Lv %d)'%(S(sm[0]['species']),S(sm[1]['species']),S(sm[2]['species']),sm[1]['level'])
                p.add('n','%s pts: %s'%(cond,txt),indent='      ')
# ---------- events data ----------
mn=json.load(open('mapnames.json'))
def MN(I):
    c,sec=mn[I]
    nm=' '.join(w if re.match(r'^B?\d+F$',w) else w.capitalize() for w in c[4:].split('_')).replace(' 1f',' 1F').replace(' 2f',' 2F').replace(' 5f',' 5F').replace(' B1f',' B1F').replace(' B2f',' B2F')
    return nm
ev=page('~events',0)
def E(title,where,days,note,flag=None,style='n'):
    ev.lines.append((STY[style],mask(days) if days is not None else ALL,(flag+1) if flag is not None else 0,'%s\x01%s'%(title,where)))
    if note: ev.lines.append((STY['d'],mask(days) if days is not None else ALL,0,'    '+note))
cam=json.load(open('cam.json'))
E("Bug-Catching Contest","National Park",[2,4,6],"20 Sport Balls; 1st prize is a stone. See Contests.",0xAA7)
E("Goldenrod Underground: Pokemon Salon (older brother)","Goldenrod Tunnel",[2,4,6],"Grooming, $500. One haircut per day.",0xAA0)
E("Goldenrod Underground: Pokemon Salon (younger brother)","Goldenrod Tunnel",[0,3,5],"Grooming, $300. One haircut per day.",0xAA0)
E("Goldenrod Underground: Herbal medicine","Goldenrod Tunnel",[0,6],"Energy Powder, Energy Root, Heal Powder, Revival Herb.")
E("Goldenrod Underground: Bargain shop","Goldenrod Tunnel",[1],"Rare items, one of each, once a day.",0xAB7)
E("Lapras appears","Union Cave B2F",[5],"Level 20 Lapras, once per day.",0xAB8)
E("Buena's Password","Radio Tower 2F",None,"One try a day; listen to the radio show for the word.",0xAA3)
E("Lottery Corner: draw a Loto ticket","Radio Tower 1F",None,"Check the lucky number with the radio too.",0xAA6)
E("Kurt makes Poke Balls","Azalea Town",None,"Gives him Apricorns; he takes a day.",0xAA2)
E("Daisy: Pokemon grooming","Blue's house, Pallet Town",None,"Raises a Pokemon's friendship once a day.",0xAA8)
E("Trendy phrase man","Route 16 house",None,"Teaches a new Easy Chat phrase each day.",0xABA)
E("Kirk's Shuckle","Cianwood City",None,"Borrow a Shuckle for the day.",0xABD)
E("S.S. Aqua captain's gift","S.S. Aqua",None,"One gift per day on your trip.",0xABB)
# this week page
wk=page('This week',0)
for d in range(7):
    wk.add('h',DAYF[d].upper())
    for st,dm,fl,t in ev.lines:
        if (dm>>d)&1 and ((st==0 and '\x01' in t) or st==5):
            wk.lines.append((0,ALL,0,t))
    wk.blank()

# ---------- breeding data (hidden page ~egg, line i = species i+1) ----------
_pers=json.load(open(R+'files/poketool/personal/personal.json'))['baseStats']
_evo=json.load(open(R+'files/poketool/personal/evo.json'))['evoTable']
_targets=set(t['target'] for e in _evo for t in e['evos'])
_enc=json.load(open(R+'files/fielddata/encountdata/gs_enc_data.json'))['encounters']
_mn=json.load(open('mapnames.json'))
EGN=['NONE','MONSTER','WATER_1','BUG','FLYING','FIELD','FAIRY','GRASS','HUMAN_LIKE','WATER_3','MINERAL','AMORPHOUS','WATER_2','DITTO','DRAGON','UNDISCOVERED']
_loc=collections.defaultdict(collections.Counter)
def _mapname(m):
    v=_mn.get(m)
    if v and v[1]!='Mystery Zone': return v[1]
    mm=re.match(r'R(\d+)$',m)
    return ('Route %d'%int(mm.group(1))) if mm else None
def _addloc(sp,m,meth,w=1):
    nm=_mapname(m)
    if nm: _loc[sp][(nm,meth)]+=w
def _flat(v):
    if isinstance(v,dict):
        for y in v.values(): yield from _flat(y)
    else: yield v
for e in _enc:
    m=e['map']
    for meth,key in (('grass','land'),('surf','surf'),('rock smash','rock_smash')):
        for x in e[key]['mons']:
            for c in set(_flat(x['species'])): _addloc(c,m,meth)
    for rod,k in (('old rod','old_rod'),('good rod','good_rod'),('super rod','super_rod')):
        for x in e['fishing'][k]['mons']: [_addloc(c,m,rod) for c in set(_flat(x['species']))]
egg=page('~egg',2)
for n in range(1,494):
    b=_pers[n]; g=[EGN.index(x[10:]) for x in b['eggGroups']]
    r=b['genderRatio']; rt=255 if r>1.5 else (0 if r==0 else (254 if r==1.0 else 127))
    code=[c for c,v in SPNUM.items() if v==n and not c.endswith('_NUM')][0]
    top=[]
    seen=set()
    for (nm,meth),w in _loc[code].most_common(6):
        if nm in seen: continue
        seen.add(nm); top.append('%s (%s)'%(nm,meth))
        if len(top)==2: break
    egg.lines.append((0,ALL,0,'%d %d %d %d %d %d|%s'%(g[0],g[1],rt,b['eggCycles'],0 if code in _targets else 1,b['catchRate'],'; '.join(top))))
# staging: evolved flag must mean "is an evolution"; baby test uses it
page('Breeding helper',2,4)


# ---------- items, TMs, gifts ----------
GROUPS.append('Items and gifts')
_m2=json.load(open('mapnames2.json'))
_flags=[]
for l in open(R+'include/constants/flags.h'):
    m=re.match(r'#define (FLAG_\w+)\s+(0x[0-9A-Fa-f]+|\d+)\s*$',l)
    if m: _flags.append((m.group(1),int(m.group(2),0)))
TMN='Focus Punch,Dragon Claw,Water Pulse,Calm Mind,Roar,Toxic,Hail,Bulk Up,Bullet Seed,Hidden Power,Sunny Day,Taunt,Ice Beam,Blizzard,Hyper Beam,Light Screen,Protect,Rain Dance,Giga Drain,Safeguard,Frustration,SolarBeam,Iron Tail,Thunderbolt,Thunder,Earthquake,Return,Dig,Psychic,Shadow Ball,Brick Break,Double Team,Reflect,Shock Wave,Flamethrower,Sludge Bomb,Sandstorm,Fire Blast,Rock Tomb,Aerial Ace,Torment,Facade,Secret Power,Rest,Attract,Thief,Steel Wing,Skill Swap,Snatch,Overheat,Roost,Focus Blast,Energy Ball,False Swipe,Brine,Fling,Charge Beam,Endure,Dragon Pulse,Drain Punch,Will-O-Wisp,Silver Wind,Embargo,Explosion,Shadow Claw,Payback,Recycle,Giga Impact,Rock Polish,Flash,Stone Edge,Avalanche,Thunder Wave,Gyro Ball,Swords Dance,Stealth Rock,Psych Up,Captivate,Dark Pulse,Rock Slide,X-Scissor,Sleep Talk,Natural Gift,Poison Jab,Dream Eater,Grass Knot,Swagger,Pluck,U-turn,Substitute,Flash Cannon,Trick Room'.split(',')
HMN=['Cut','Fly','Surf','Strength','Defog','Rock Smash','Waterfall','Rock Climb']
assert len(TMN)==92
def tmname(n): return 'TM%02d %s'%(n,TMN[n-1])
def itemname(tok):
    m=re.match(r'^TM(\d+)$',tok)
    if m: return tmname(int(m.group(1)))
    m=re.match(r'^HM(\d+)$',tok)
    if m: return 'HM%02d %s'%(int(m.group(1)),HMN[int(m.group(1))-1])
    t=tok.replace('_',' ').title()
    for a,b in ((' Pp ',' PP '),('Pp ','PP '),(' Hp ',' HP '),('Hp Up','HP Up'),('Poke ','Poke '),("'S","'s"),('Thunderstone','Thunderstone')): t=t.replace(a,b)
    t=re.sub(r' (\d)$','',t)
    return t
MAPRE=re.compile(r'^[RTWDP]\d+(?:[A-Z]+\d+)?$')
def split_loc(rest):
    toks=rest.split('_'); locs=[]
    i=0
    while i<len(toks) and MAPRE.match(toks[i]): locs.append(toks[i]); i+=1
    nm=[]
    for c in locs:
        n=_m2.get(c)
        if n and n not in nm: nm.append(n)
    return nm,'_'.join(toks[i:])
ib=page('Item balls',3)
ib.add('h','ITEM BALLS  ([x] = picked up)')
order=[];byloc=collections.OrderedDict()
tmsrc=collections.defaultdict(list)
for n,v in _flags:
    if n.startswith('FLAG_HIDE_ITEMBALL_'):
        nm,it=split_loc(n[len('FLAG_HIDE_ITEMBALL_'):])
        loc=' / '.join(nm[:2]) or 'Unknown'
        it=re.sub(r'_\d+$','',it)
        byloc.setdefault(loc,[]).append((itemname(it),v))
        mm=re.match(r'^TM(\d+)$',it) or re.match(r'^HM(\d+)$',it)
        if mm: tmsrc[it].append(('Item ball: '+loc,v))
for loc,its in byloc.items():
    ib.add('h',loc)
    for name,v in its: ib.add('n',name,flag=v)
hi=page('Hidden items',3)
hi.add('h','HIDDEN ITEMS  (use the Itemfinder)')
hi.add('d','[x] = already found, going by your last save.')
byloc=collections.OrderedDict()
for n,v in _flags:
    if n.startswith('FLAG_HIDDENITEM_'):
        nm,it=split_loc(n[len('FLAG_HIDDENITEM_'):])
        loc=' / '.join(nm[:2]) or 'Unknown'
        byloc.setdefault(loc,[]).append((itemname(re.sub(r'_\d+$','',it)),v))
        mm=re.match(r'^(TM|HM)\d+$',re.sub(r'_\d+$','',it))
        if mm: tmsrc[re.sub(r'_\d+$','',it)].append(('Hidden item: '+loc,v))
for loc,its in byloc.items():
    hi.add('h',loc)
    for name,v in its: hi.add('n',name,flag=v)
# gifts
gf=page('Gifts and events',3)
gf.add('h','GIFTS AND EVENTS  ([x] = received)')
SKIP=('BAG','TRAINER_CARD','SAVE_BUTTON','OPTIONS_BUTTON','EXPN_CARD','POKEGEAR','POKEDEX','JUDGE','UNOWN_REPORT','SCRATCH','CALL','PANIC','RADIO_CARD','PICK_UP','POWER_PLANT','FRONTIER','STORY','INFO','EXPLANATION')
def pretty(rest):
    w=rest.lower().split('_'); out=[]
    for x in w:
        out.append({'from':'from','the':'the','of':'of','at':'at','in':'in','to':'to','a':'a'}.get(x,x.capitalize()))
    t=' '.join(out)
    t=re.sub(r'\bTm(\d+)',lambda m:'TM'+m.group(1),t); t=re.sub(r'\bHm(\d+)',lambda m:'HM'+m.group(1),t)
    t=t.replace(' Pp ',' PP ').replace('Pp Max','PP Max').replace('Ss ','S.S. ')
    return t
for n,v in _flags:
    if n.startswith('FLAG_GOT_') or n.startswith('FLAG_RECEIVED_'):
        rest=n.split('_',2)[2]
        if re.match(r'^(TM|HM)\d+',rest):
            mm=re.match(r'^((?:TM|HM)\d+)(?:_FROM_(.*))?$',rest)
            if mm: tmsrc[mm.group(1)].append(('Reward: '+(pretty(mm.group(2)) if mm.group(2) else 'story event'),v))
            continue
        if any(k in rest for k in SKIP): continue
        gf.add('n',pretty(rest),flag=v)
# TMs and HMs
SCR=R+'files/fielddata/script/scr_seq/'
scrsrc=collections.defaultdict(list)
import glob,os
for f in sorted(glob.glob(SCR+'*.s')):
    mc=re.match(r'scr_seq_\d+_(\w+)\.s',os.path.basename(f))
    if not mc: continue
    code=mc.group(1)
    nm=_m2.get(code)
    if not nm: continue
    for l in open(f):
        m=re.search(r'(?:GiveItemNoCheck|HasSpaceForItem|GoToIfNoItemSpace)\s+ITEM_((?:TM|HM)\d+)',l)
        if m:
            k=m.group(1); gym='GYM' in code
            src=('Gym leader reward: ' if gym else 'Gift: ')+nm
            if (src,0) not in scrsrc[k]: scrsrc[k].append((src,0))
mart1=[70,17,54,83,16,33,22,52,38,25,14,15]; mart2=[21,27,87,78,12,41,20,28,76,55,72,79]
for k in mart1+mart2: tmsrc['TM%02d'%k].append(('Sold at a Department Store TM counter',0))
tm=page('TMs and HMs',3)
tm.add('h','TM AND HM LOCATIONS  ([x] = already got it)')
for kind,N,names in (('HM',8,HMN),('TM',92,TMN)):
    for n in range(1,N+1):
        k='%s%02d'%(kind,n)
        srcs=[]
        cur=list(tmsrc.get(k,[]))
        ss=scrsrc.get(k,[])
        if ss:
            if any(t=='Reward: story event' for t,f in cur):
                cur=[(ss[0][0],f) if t=='Reward: story event' else (t,f) for t,f in cur]
            elif not any(t.startswith('Reward') for t,f in cur): cur+=ss
        for t,f in cur:
            if (t,f) not in srcs: srcs.append((t,f))
        tm.add('h',('%s %s'%(k,names[n-1])))
        if not srcs: tm.add('d','  (no location data)')
        for t,f in srcs[:4]: tm.add('n','  '+t,flag=f if f else None)


# ---------- moves and abilities ----------
import importlib.util
_sp=importlib.util.spec_from_file_location('mv','mv.py');_mv=importlib.util.module_from_spec(_sp);_sp.loader.exec_module(_mv)
GROUPS.append('Move and ability data')
_moves=_mv.load()
_types=['Normal','Fire','Water','Electric','Grass','Ice','Fighting','Poison','Ground','Flying','Psychic','Bug','Rock','Ghost','Dragon','Dark','Steel']
_tp={t:page('Moves: '+t,4) for t in _types}
for t,p in _tp.items(): p.add('h','%s MOVES'%t.upper()); p.add('d','Category, power, accuracy, PP. Alphabetical.')
for i,name,ty,cat,pw,acc,pp,pri,desc in sorted(_moves,key=lambda x:x[1].lower()):
    if ty not in _tp: continue
    p=_tp[ty]
    stats='%s  Pow %s  Acc %s  PP %d'%(cat,pw if pw else '--',acc if acc else '--',pp)
    if pri: stats+='  Pri %+d'%pri
    p.add('c',name+'\x01'+stats)
    p.add('d','  '+desc,w=58,indent='  ')
_ab=json.load(open(R+'files/msgdata/msg/msg_0720.json'))['messages']
_ad=json.load(open(R+'files/msgdata/msg/msg_0722.json'))['messages']
abp=page('Abilities',4)
abp.add('h','ABILITIES')
for i in range(1,len(_ab)):
    nm=''.join(_ab[i]['en_US']); ds=' '.join(''.join(_ad[i]['en_US']).replace('\\n',' ').split())
    if not nm.strip(): continue
    abp.add('c',nm)
    abp.add('d','  '+ds,w=58,indent='  ')
ob=page('Abilities outside battle',4)
ob.add('h','ABILITY EFFECTS OUTSIDE BATTLE')
ob.add('d','Only the lead Pokemon in your party counts, unless noted.')
def sec(t,items):
    ob.add('h',t)
    for a,b in items: ob.add('c',a+'\x01'+b)
sec('WILD ENCOUNTER RATE',[('Stench','halves'),('White Smoke','halves'),('Sand Veil','halves in a sandstorm'),('Snow Cloak','halves in hail'),('Arena Trap','doubles'),('Illuminate','doubles'),('No Guard','doubles')])
sec('WHICH POKEMON APPEAR',[('Static','Electric types appear more often'),('Magnet Pull','Steel types appear more often'),('Hustle','higher-level wild Pokemon'),('Pressure','higher-level wild Pokemon'),('Vital Spirit','higher-level wild Pokemon'),('Intimidate','weak wild Pokemon stay away'),('Keen Eye','weak wild Pokemon stay away'),('Cute Charm','wild Pokemon often the opposite gender'),('Synchronize','wild Pokemon often share your Nature')])
sec('ITEMS',[('Compoundeyes','wild Pokemon hold items more often'),('Pickup','finds items after battles (any party slot)'),('Honey Gather','finds Honey after battles')])
sec('EGGS AND TRAVEL',[('Flame Body','eggs hatch in half the steps (any party slot)'),('Magma Armor','eggs hatch in half the steps (any party slot)'),('Run Away','always escapes wild battles')])
ob.add('d','Check the game itself for exact odds; these are the Gen IV effects.')


# ---------- berries, apricorns, phone rematches ----------
_item=json.load(open(R+'files/msgdata/msg/msg_0222.json'))['messages']
_ber=_mv.narc(R+'files/a/0/6/6')
_bl=[]
for i,e in enumerate(_ber):
    size,firm,yl,gi,dr,sp,dy,sw,bi,so,sm=struct.unpack('<HBBBBBBBBBB',e[:12])
    nm=''.join(_item[149+i]['en_US'])
    fl=[(n,v) for n,v in (('Spicy',sp),('Dry',dy),('Sweet',sw),('Bitter',bi),('Sour',so)) if v]
    _bl.append((gi*4,nm,dr,size,fl))
bp=page('Berry growth times',3)
bp.add('h','BERRY GROWTH TIMES')
bp.add('d','Plant in a berry pot (soft soil). Total hours = time to ripen. Thirst: how fast the soil dries out (lower is easier).',indent='  ')
last=None
for tot,nm,dr,size,fl in sorted(_bl,key=lambda x:(x[0],x[1])):
    if tot!=last: bp.add('h','%d HOURS'%tot); last=tot
    bp.add('c',nm+'\x01Thirst %d   %.1f in'%(dr,size/25.4) if False else nm+'\x01Thirst %d   %s'%(dr,', '.join('%s %d'%x for x in fl) or 'no flavor'))
_ap=['Black','Pink','Yellow','Green','Blue','Green','Green','Pink','Black','Pink','Black','Green','Blue','Red','Blue','Black','White','Green','Pink','Green','Yellow','Black','Red','Green','Green','Yellow','Blue','White','Red','Yellow','White']
_apl=['Route 1','Route 2 (north)','Route 8','Route 11','Route 26','Route 29','Route 30','Route 30','Route 31','Route 33','Route 33','Route 35','Route 36','Route 37','Route 37','Route 37','Route 38','Route 39','Route 42','Route 42','Route 42','Route 43','Route 44','Route 45','Route 46','Route 46','Pewter City','Pewter City','Fuchsia City','Violet City','Azalea Town']
_ball={'Red':'Level Ball','Blue':'Lure Ball','Yellow':'Moon Ball','Green':'Friend Ball','Pink':'Love Ball','White':'Fast Ball','Black':'Heavy Ball'}
apg=page('Apricorn trees',3)
apg.add('h','APRICORN TREES  (31 trees)')
apg.add('d','Give Apricorns to Kurt in Azalea Town to make the Poke Ball shown.',indent='  ')
for col in ('Red','Blue','Yellow','Green','Pink','White','Black'):
    locs=[l for c,l in zip(_ap,_apl) if c==col]
    apg.add('h','%s APRICORN  ->  %s'%(col.upper(),_ball[col]))
    cnt=collections.OrderedDict()
    for l in locs: cnt[l]=cnt.get(l,0)+1
    apg.add('n',', '.join(l+(' x%d'%c if c>1 else '') for l,c in cnt.items()),indent='  ')
# phone rematches
_pb=json.load(open(R+'files/tel/pmtel_book.json'))['pmtel_book']
_sec={}
for k,v in json.load(open('mapnames.json')).items(): _sec.setdefault(v[0],v[1])
_cls=lambda c:c.replace('TRAINERCLASS_','').replace('_GS','').replace('_',' ').title()
_dn=['SUNDAY','MONDAY','TUESDAY','WEDNESDAY','THURSDAY','FRIDAY','SATURDAY']
_tod={'MORN':'morning','DAY':'daytime','NITE':'night','MAX':'any time'}
rows=[]
for x in _pb:
    if x['type']!=0 and x['type']!=12: continue
    nm=x['id'][len('PHONE_CONTACT_'):].replace('__','. ').replace('_AND_',' and ').replace('_',' ').title().replace('Lt. ','Lt. ')
    cl=_cls(x['trainerClass'][:]) if x['type']==0 else 'Gym Leader'
    if x['type']==12: cl='Gym Leader'
    loc='their Gym' if x['type']==12 else (_sec.get(x['mapId'],x['mapId'][4:].replace('_',' ').title()))
    wd=x['rematchWeekday'][len('RTC_WEEK_'):]
    td=_tod[x['rematchTimeOfDay'][len('TIMEOFDAY_WILD_'):]]
    gift=x['gift'][5:].replace('_',' ').title() if x['gift']!='ITEM_NONE' else ''
    rows.append((wd,nm,cl,loc,td,gift))
rp=page('Phone rematch calendar',3)
rp.add('h','PHONE REMATCH CALENDAR')
rp.add('d','Trainers in your Pokegear phone book. They only challenge you after they call, on the day and time shown. Gifts are given when they call.',indent='  ')
for di,d in enumerate(_dn):
    rp.add('h',d.title())
    for wd,nm,cl,loc,td,gift in rows:
        if wd==d: rp.add('n','%s (%s)\x01%s, %s%s'%(nm,cl,loc,td,'  [gift: %s]'%gift if gift else ''))
rp.add('h','Any day')
for wd,nm,cl,loc,td,gift in rows:
    if wd=='MAX': rp.add('n','%s (%s)\x01%s, %s%s'%(nm,cl,loc,td,'  [gift: %s]'%gift if gift else ''))
# also into Today's data page
ev.lines.append((1,ALL,0,'PHONE REMATCHES (only after they have called you)'))
for di,d in enumerate(_dn):
    for wd,nm,cl,loc,td,gift in rows:
        if wd==d: ev.lines.append((0,1<<di,0,'%s (%s)\x01%s, %s'%(nm,cl,loc,td)))

# Today (dynamic)
td=page('Today',0,1)
page('Progress dashboard',2,3)
page('EV and IV checker',2,2)
pages.sort(key=lambda p:(p.grp,0 if p.name=='Today' else 1 if p.name=='This week' else 2))
# ---------- write ----------
body=b'';entries=[]
for p in pages:
    off=len(body)
    for st,dm,fl,t in p.lines: body+=struct.pack('<BBH',st,dm,fl)+t.encode('ascii','replace').replace(b'\0',b' ')+b'\0'
    entries.append((p.name,p.grp,p.dyn,off,len(body)-off))
hdr=8+24*len(GROUPS)+36*len(entries)
out=b'GDE1'+struct.pack('<HH',len(GROUPS),len(entries))
for g in GROUPS: out+=g.encode().ljust(24,b'\0')
for n,g,d,o,s in entries: out+=n.encode().ljust(26,b'\0')+struct.pack('<BB',g,d)+struct.pack('<II',hdr+o,s)
out+=body
open('guide.bin','wb').write(out)
print(len(entries),len(out))
for n,g,d,o,s in entries: print(g,d,n,s)
