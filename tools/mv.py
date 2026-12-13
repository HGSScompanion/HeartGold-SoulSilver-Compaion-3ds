import struct,json
R='/home/claude/pret/pokeheartgold/'
def narc(path):
    d=open(path,'rb').read()
    # find BTAF, GMIF
    i=16; ents=None
    while i<len(d):
        tag=d[i:i+4]; sz=struct.unpack('<I',d[i+4:i+8])[0]
        if tag==b'BTAF':
            n=struct.unpack('<H',d[i+8:i+10])[0]; ents=[struct.unpack('<II',d[i+12+8*k:i+20+8*k]) for k in range(n)]
        if tag==b'GMIF': base=i+8
        i+=sz
    return [d[base+a:base+b] for a,b in ents]
TY=['Normal','Fighting','Flying','Poison','Ground','Rock','Bug','Ghost','Steel','???','Fire','Water','Grass','Electric','Psychic','Ice','Dragon','Dark']
CAT=['Physical','Special','Status']
def load():
    ents=narc(R+'files/poketool/waza/waza_tbl.narc')
    mn=json.load(open(R+'files/msgdata/msg/msg_0750.json'))['messages']
    md=json.load(open(R+'files/msgdata/msg/msg_0749.json'))['messages']
    out=[]
    for i,e in enumerate(ents):
        if i==0 or i>=len(mn): continue
        eff,cat,pw,ty,acc,pp,ec,rng,pri=struct.unpack('<HBBBBBBHb',e[:11])
        name=''.join(mn[i]['en_US']).replace('\n',' ')
        desc=' '.join(''.join(md[i]['en_US']).replace('\\n',' ').split())
        out.append((i,name,TY[ty] if ty<len(TY) else '?',CAT[cat] if cat<3 else '?',pw,acc,pp,pri,desc))
    return out
if __name__=='__main__':
    m=load(); print(len(m)); 
    for x in m[:3]+m[85:88]+m[-2:]: print(x)
