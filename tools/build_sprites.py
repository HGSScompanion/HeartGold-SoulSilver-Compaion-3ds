import sys;sys.path.insert(0,'.')
from spr import *
files,read=open_nds('../../shared/roms/POKEMON_HG_IPKE01_00.nds'); n=narc(read('a/0/0/4'))
def frame(sp,shiny):
    k=3 if len(n[6*sp+3]) else 2
    s=n[6*sp+k]; d=dec(s[0x30:0x30+6400]); a=np.frombuffer(d,np.uint8)
    lo=np.stack([a&15,a>>4],1).reshape(-1).reshape(80,160)[:, :80]
    pl=palette(n[6*sp+(5 if shiny else 4)])
    rgba=np.zeros((80,80,4),np.uint8)
    for i in range(1,16): rgba[lo==i,:3]=pl[i]; rgba[lo==i,3]=255
    return rgba,lo
x0=y0=99;x1=y1=-1
for sp in range(1,494):
    r,lo=frame(sp,0); ys,xs=np.nonzero(lo)
    x0=min(x0,xs.min());x1=max(x1,xs.max());y0=min(y0,ys.min());y1=max(y1,ys.max())
print('bbox',x0,x1,y0,y1)
C=int(sys.argv[1]) if len(sys.argv)>1 else 64
ox=(80-C)//2; oy=(80-C)//2
import os
os.makedirs('../gfx',exist_ok=True)
sheets=[Image.new('RGBA',(1024,1024),(0,0,0,0)) for _ in range(4)]
cells=1024//C
per=cells*cells
for shiny in (0,1):
    for sp in range(1,494):
        r,lo=frame(sp,shiny)
        idx=(sp-1)+shiny*493
        im=Image.fromarray(r[oy:oy+C,ox:ox+C])
        sh=sheets[idx//per]; j=idx%per
        sh.paste(im,((j%cells)*C,(j//cells)*C))
print('per',per)
for i,sh in enumerate(sheets):
    sh.save('../gfx/sprites%d.png'%i)
    open('../gfx/sprites%d.t3s'%i,'w').write('-f rgba5551 -z auto\nsprites%d.png\n'%i)
