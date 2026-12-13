import sys,struct;sys.path.insert(0,'.')
from nds import *
import numpy as np
from PIL import Image
def dec(data):
    w=struct.unpack('<%dH'%(len(data)//2),data); out=[]; k=w[0]
    for v in w:
        out.append(v^(k&0xFFFF)); k=(k*0x41C64E6D+0x6073)&0xFFFFFFFF
    return struct.pack('<%dH'%len(out),*out)
def palette(d):
    c=struct.unpack('<16H',d[0x28:0x48])
    return [((v&31)*255//31,((v>>5)&31)*255//31,((v>>10)&31)*255//31) for v in c]
def tiles(d,wt,ht):
    px=np.zeros((ht*8,wt*8),np.uint8); p=0
    for ty in range(ht):
        for tx in range(wt):
            for y in range(8):
                for x in range(0,8,2):
                    b=d[p];p+=1
                    px[ty*8+y,tx*8+x]=b&15; px[ty*8+y,tx*8+x+1]=b>>4
    return px
def sprite(n,sp,k,shiny):
    s=n[6*sp+k]; h,w=struct.unpack('<HH',s[0x18:0x1c])
    d=dec(s[0x30:0x30+h*w*32]) 
    px=tiles(d,w,h); pl=palette(n[6*sp+(5 if shiny else 4)])
    rgba=np.zeros(px.shape+(4,),np.uint8)
    for i in range(16): rgba[px==i,:3]=pl[i]; rgba[px==i,3]=255
    rgba[px==0,3]=0
    return rgba
if __name__=='__main__':
    files,read=open_nds('../../shared/roms/POKEMON_HG_IPKE01_00.nds'); n=narc(read('a/0/0/4'))
    for sp,k in ((1,3),(25,3),(6,3),(1,1)):
        Image.fromarray(sprite(n,sp,k,0)).resize((320,160),Image.NEAREST).save('t_%d_%d.png'%(sp,k))
