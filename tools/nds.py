import struct
def open_nds(p):
    f=open(p,'rb'); h=f.read(0x200)
    fnt_off,fnt_sz,fat_off,fat_sz=struct.unpack('<IIII',h[0x40:0x50])
    f.seek(fnt_off); fnt=f.read(fnt_sz); f.seek(fat_off); fat=f.read(fat_sz)
    files={}
    def walk(dirid,path):
        e=fnt[(dirid&0xFFF)*8:(dirid&0xFFF)*8+8]; sub,first,_=struct.unpack('<IHH',e)
        pos=sub;fid=first
        while True:
            t=fnt[pos];pos+=1
            if t==0:break
            ln=t&0x7F;nm=fnt[pos:pos+ln].decode();pos+=ln
            if t&0x80:
                did=struct.unpack('<H',fnt[pos:pos+2])[0];pos+=2; walk(did,path+nm+'/')
            else:
                s,e2=struct.unpack('<II',fat[fid*8:fid*8+8]); files[path+nm]=(s,e2); fid+=1
    walk(0xF000,'')
    def read(n):
        s,e=files[n]; f.seek(s); return f.read(e-s)
    return files,read
def narc(d):
    i=16;ents=None
    while i<len(d):
        tag=d[i:i+4];sz=struct.unpack('<I',d[i+4:i+8])[0]
        if tag==b'BTAF':
            n=struct.unpack('<H',d[i+8:i+10])[0];ents=[struct.unpack('<II',d[i+12+8*k:i+20+8*k]) for k in range(n)]
        if tag==b'GMIF':base=i+8
        i+=sz
    return [d[base+a:base+b] for a,b in ents]
