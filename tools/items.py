import re,json,collections
exec(open('maps.py').read().split("json.dump")[0])
# second key: events bank / encounter bank
out2={}
for pi in range(1,len(parts),2):
    body=parts[pi+1].split('\n    [MAP_')[0]
    sec=re.search(r'mapsec = (\w+)',body)
    nm=secname(sec.group(1)) if sec else ''
    for pat in (r'eventsBank = NARC_zone_event_\d+_(\w+?)_bin',r'wildEncounterBank = ENCDATA_(\w+)',r'matrixId = NARC_map_matrix_map_matrix_\d+_(\w+?)_bin'):
        m=re.search(pat,body)
        if m and nm: out2.setdefault(m.group(1),nm)
for k,v in out.items(): out2.setdefault(k,v[1])
json.dump(out2,open('mapnames2.json','w'))
print(len(out2),[out2.get(k) for k in ('D38R0102','D03R0101','R30','W20','T22')])
