import re,json
R='/home/claude/pret/pokeheartgold/'
h=open(R+'src/data/map_headers.h').read()
ms=json.load(open(R+'files/msgdata/msg/msg_0279.json'))['messages']
secs={}
for m in re.finditer(r'#define (MAPSEC_\w+)\s+(\d+)',open(R+'include/constants/map_sections.h').read()): secs[m.group(1)]=int(m.group(2))
def secname(s):
    i=secs.get(s)
    return ''.join(ms[i]['en_US']) if i is not None and i<len(ms) else s
out={}
parts=re.split(r'\n    \[(MAP_\w+)\] = \{',h)
for pi in range(1,len(parts),2):
    class M: pass
    body=parts[pi+1].split('\n    [MAP_')[0]
    mname=parts[pi]
    sb=re.search(r'scriptsBank = scr_seq_\d+_(\w+?)_bin',body)
    sec=re.search(r'mapsec = (\w+)',body)
    if sb: out[sb.group(1)]=(mname,secname(sec.group(1)) if sec else '')
json.dump(out,open('mapnames.json','w'))
for k in ['D11R0102','D22R0101','D27R0106','D32R0102','D39R0101','D41R0101','D47','D49','R01','T11','W21','T07R0102','D25R0103','T23R0501','D23R0102','T01R0201','D23R0101','T24R0201','R16R0101','P01R0302','D37R0102','T31']: print(k,out.get(k))
