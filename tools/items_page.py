#!/usr/bin/env python3
"""Adds the 'Items' page (dyn 7) to the HGSS guide.bin (GDE1): every item that cannot be bought in a shop, with all its sources.
Usage: items_page.py in.bin out.bin main.c
Page format (same as the 'TMs and HMs' page): header line (style 1) 'Item name\\1Label', label = Renewable | Pokewalker | One time;
source lines (style 0) 'text\\1O' (one time), '\\1R' (renewable) or '\\1P' (renewable, Pokewalker only), with the event flag of the
item ball / hidden item / gift so the app can tick it.
Sources: item balls, hidden items, gifts (pages already in guide.bin, from the decomp flags), Pokewalker courses (main.c), Pokeathlon
prize exchange, Bug-Catching Contest prizes, shard trades, Apricorn trees and Kurt, growing Berries, and Pokemon holding the item in the wild
(decomp personal data, species that appear in the wild encounter tables)."""
import re, json, csv, struct, sys, unicodedata, collections
R = '/home/claude/pret/pokeheartgold/'
src_bin, dst_bin, main_c = sys.argv[1], sys.argv[2], sys.argv[3]


def norm(s):
    s = unicodedata.normalize('NFKD', s)
    s = ''.join(c for c in s if not unicodedata.combining(c))
    return s.replace("'", '').replace('’', '')


def key(s): return re.sub(r'[^a-z0-9]', '', norm(s).lower())


# ---------------- item names, pockets, shops ----------------
tok2id = {}
for l in open(R + 'include/constants/items.h'):
    m = re.match(r'#define (ITEM_\w+)\s+(\d+)', l)
    if m: tok2id[m.group(1)] = int(m.group(2))
imsg = json.load(open(R + 'files/msgdata/msg/msg_0222.json'))['messages']


def iname(i):
    t = imsg[i]['en_US']
    return norm(''.join(t) if isinstance(t, list) else t)


tok2name = {t: iname(i) for t, i in tok2id.items() if i < len(imsg)}
pocket = {}
for r in csv.DictReader(open(R + 'files/itemtool/itemdata/item_data.csv')): pocket[r['item']] = r['fieldPocket']
name2tok = {}
for t, n in tok2name.items():
    if t in pocket: name2tok.setdefault(key(n), t)
mart = open(R + 'src/scrcmd_mart.c').read()
shop = set()
for m in re.finditer(r'const u16 _02\w+\[\] = \{([^}]*)\}', mart):
    for t in re.findall(r'ITEM_\w+', m.group(1)): shop.add(t)
for t in re.findall(r'ITEM_\w+', re.search(r'_020FBF22\[\] = \{(.*?)\};', mart, re.S).group(1)): shop.add(t)
shopkeys = {key(tok2name[t]) for t in shop if t in tok2name}
# the items of the TM page and key items / mail are not on this page
EXC = {'POCKET_KEY_ITEMS', 'POCKET_TMHMS', 'POCKET_MAIL'}


def allowed(k):
    t = name2tok.get(k)
    return t is not None and pocket.get(t) not in EXC and k not in shopkeys


disp = {}                                         # key -> display name


def D(k, fallback=None):
    t = name2tok.get(k)
    return disp.get(k) or (tok2name[t] if t else fallback)


# ---------------- the existing guide.bin ----------------
b = open(src_bin, 'rb').read()
ng, n = struct.unpack('<HH', b[4:8]); eo = 8 + 24 * ng
groups = [b[8 + 24 * g:8 + 24 * g + 24] for g in range(ng)]
pages = []
for i in range(n):
    e = b[eo + 36 * i:eo + 36 * i + 36]; off, sz = struct.unpack('<II', e[28:36])
    pages.append([e[:26], e[26], e[27], b[off:off + sz]])


def pname(p): return p[0].split(b'\0')[0].decode()


def plines(name):
    p = [p for p in pages if pname(p) == name][0]
    d = p[3]; pos = 0; r = []
    while pos + 4 <= len(d):
        q = d.index(b'\0', pos + 4)
        r.append((d[pos], d[pos + 2] | (d[pos + 3] << 8), d[pos + 4:q].decode('latin1')))
        pos = q + 1
    return r


S = collections.defaultdict(list)                 # key -> [(order, text, kind, flag)]


def add(k, order, text, kind, flag=0):
    if allowed(k) and (order, text, kind, flag) not in S[k]: S[k].append((order, text, kind, flag))


# 1. item balls and hidden items (one time)
for pg, lab, od in (('Item balls', 'Item ball', 0), ('Hidden items', 'Hidden item', 1)):
    loc = ''
    for st, fl, t in plines(pg):
        if st == 1: loc = t if not t.startswith(('ITEM BALLS', 'HIDDEN ITEMS')) else loc; continue
        if st == 0 and not re.match(r'(TM|HM)\d\d ', t):
            k = key(t)
            if k in name2tok: disp.setdefault(k, t)
            add(k, od, '%s: %s' % (lab, loc), 'O', fl)

# 2. gifts (one time): 'Item from Person'
for st, fl, t in plines('Gifts and events'):
    if st != 0: continue
    m = re.match(r'(.+?) from (.+)$', t)
    nm, who = (m.group(1), m.group(2)) if m else (t, '')
    k = key(nm)
    if k in name2tok:
        disp.setdefault(k, nm)
        add(k, 2, 'Gift: ' + who if who else 'Gift (story event)', 'O', fl)

# 3. Pokewalker items (renewable, Pokewalker)
mc = open(main_c, encoding='latin1').read()
cn = re.findall(r'DATA\("([^"]+)", "([^"]*)", "[^"]*", c(\d\d)_p, c\d\d_i\)', mc)
for course, unlock, num in cn:
    ev = int(num) >= 20 and not unlock.startswith('Trade')
    body = re.search(r'static const Entry c%s_i\[\] = \{(.*?)\};' % num, mc, re.S).group(1)
    for nm, steps, w in re.findall(r'I\("([^"]+)", (\d+), (\d+)\)', body):
        k = key(nm)
        if k not in name2tok:
            k2 = key(nm.replace('Defense', 'Defend'))
            k = k2 if k2 in name2tok else k
        add(k, 9, 'Pokewalker: %s%s%s' % (course, ' (event course)' if ev else '', ', %s steps' % format(int(steps), ',') if int(steps) else ', any walk'), 'P')

# 4. Pokeathlon prize exchange (renewable)
days = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat']
dayfull = {'Sunday': 0, 'Monday': 1, 'Tuesday': 2, 'Wednesday': 3, 'Thursday': 4, 'Friday': 5, 'Saturday': 6}
pa = collections.defaultdict(lambda: collections.defaultdict(set))     # key -> (nat, points) -> days
for m in re.finditer(r'sPokeathlonPrizeExchangePriceOverrides_(\w+?)(_NatDex)?\[\] = \{(.*?)\};', mart, re.S):
    d = dayfull[m.group(1)]
    for tk, pts in re.findall(r'\{ (ITEM_\w+),\s+(\d+)\s*\}', m.group(3)):
        pa[key(tok2name[tk])][(1 if m.group(2) else 0, int(pts))].add(d)
for k, v in pa.items():
    # a day listed both before and after the National Dex counts as 'always'
    base = {d for (nat, p), ds in v.items() if nat == 0 for d in ds}
    for (nat, p), ds in sorted(v.items()):
        ds2 = sorted(ds - base) if nat else sorted(ds)
        if nat and not ds2: continue
        txt = 'Pokeathlon Dome prize (%s pts): %s%s' % (format(p, ','), ', '.join(days[d] for d in ds2), ' (after the National Dex)' if nat else '')
        add(k, 5, txt, 'R')

# 5. Bug-Catching Contest prizes (renewable)
for nm, txt in (('Sun Stone', '1st place (before the National Dex; a random stone after it)'), ('Moon Stone', '1st place (random stone, after the National Dex)'), ('Fire Stone', '1st place (random stone, after the National Dex)'),
                ('Thunderstone', '1st place (random stone, after the National Dex)'), ('Water Stone', '1st place (random stone, after the National Dex)'),
                ('Leaf Stone', '1st place (random stone, after the National Dex)'), ('Shiny Stone', '1st place (random stone, after the National Dex)'),
                ('Dusk Stone', '1st place (random stone, after the National Dex)'), ('Dawn Stone', '1st place (random stone, after the National Dex)'),
                ('Oval Stone', '1st place (random stone, after the National Dex)'), ('Everstone', '2nd place'), ('Sitrus Berry', '3rd place'),
                ('Shed Shell', '4th place and below')):
    add(key(nm), 6, 'Bug-Catching Contest prize: ' + txt, 'R')

# 6. shard trades (renewable): the Berry traders
SC = R + 'files/fielddata/script/scr_seq/'
import glob, os
mn = json.load(open(sys.argv[4])) if len(sys.argv) > 4 else {}
for f in glob.glob(SC + '*.s'):
    base = os.path.basename(f)
    mm = re.match(r'scr_seq_\d+_(\w+)\.s', base)
    if not mm: continue
    code = mm.group(1)
    txt = open(f).read()
    if 'TakeItem ITEM_RED_SHARD' not in txt or 'GiveItemNoCheck ITEM_' not in txt: continue
    where = mn.get(code, code)
    for blk in re.findall(r'((?:\tGiveItemNoCheck ITEM_\w+, 1\n)+)\tTakeItem (ITEM_\w+_SHARD)', txt):
        for tk in re.findall(r'ITEM_\w+', blk[0]):
            add(key(tok2name[tk]), 4, 'Shard trade (%s): give a %s' % (where, tok2name[blk[1]].replace('Shard', 'Shard')), 'R')

# 7. Apricorns and Kurt's balls (renewable), growing Berries (renewable)
cur = None
ap = plines('Apricorn trees')
i = 0
while i < len(ap):
    st, fl, t = ap[i]
    m = re.match(r'(\w+) APRICORN\s+->\s+(.+)$', t)
    if st == 1 and m:
        col, ball = m.group(1).title(), m.group(2).strip()
        routes = []
        i += 1
        while i < len(ap) and ap[i][0] == 0:
            routes.append(ap[i][2].strip()); i += 1
        rt = ' '.join(routes)
        ak = key(col + ' Apricorn')
        if ak not in name2tok: ak = key({'Yellow': 'Ylw', 'Blue': 'Blu', 'Green': 'Grn', 'White': 'Wht', 'Black': 'Blk', 'Pink': 'Pnk', 'Red': 'Red'}[col] + ' Apricorn')
        add(ak, 3, 'Apricorn trees (grow back): ' + rt, 'R')
        add(key(ball), 3, 'Kurt, Azalea Town: turns a %s Apricorn into one a day' % col, 'R')
        continue
    i += 1
for st, fl, t in plines('Berry growth times'):
    m = re.match(r'(\w+ Berry)\x01', t)
    if st == 5 and m: add(key(m.group(1)), 3, 'Plant it in a berry pot and grow more (Berry Pots)', 'R')

# 8. Pokemon holding the item in the wild (renewable)
pers = json.load(open(R + 'files/poketool/personal/personal.json'))['baseStats']
smsg = json.load(open(R + 'files/msgdata/msg/msg_0237.json'))['messages']
wild = set(re.findall(r'SPECIES_(\w+)', open(R + 'files/fielddata/encountdata/gs_enc_data.json').read()))
wild |= set(re.findall(r'SPECIES_(\w+)', open(R + 'files/arc/headbutt.json').read()))


def sname(i):
    t = smsg[i]['en_US']; t = ''.join(t) if isinstance(t, list) else t
    t = norm(t).replace('♀', ' F').replace('♂', ' M')
    return t.title().replace("'S", 's')


txt_extra = ' '.join(t for pn in [pname(p) for p in pages if pname(p).startswith('Safari:') or pname(p) == 'Bug-Catching Contest'] for _, _, t in plines(pn))
for i, p in enumerate(pers):
    if 0 < i < 494 and re.search(r'(?<![A-Za-z])' + re.escape(sname(i)) + r'(?![a-z])', txt_extra): wild.add(p['species'])
held = collections.defaultdict(lambda: {0: [], 1: [], 2: []})            # key -> {0:50%, 1:5%, 2:always} -> species
for i, p in enumerate(pers):
    if i == 0 or i > 493 or p['species'] not in wild: continue
    a, c = p['items']
    if a == 'ITEM_NONE' and c == 'ITEM_NONE': continue
    if a == c: held[key(tok2name[a])][2].append(sname(i)); continue
    if a != 'ITEM_NONE': held[key(tok2name[a])][0].append(sname(i))
    if c != 'ITEM_NONE': held[key(tok2name[c])][1].append(sname(i))
for k, v in held.items():
    for typ, lab in ((2, 'always'), (0, '50%'), (1, '5%')):
        L = sorted(v[typ])
        if not L: continue
        shown = ', '.join(L[:6]) + (' and %d more' % (len(L) - 6) if len(L) > 6 else '')
        add(k, 7 + (typ == 1) * 0.5, 'Held by wild Pokemon (%s): %s' % (lab, shown), 'R')

# ---------------- build the page ----------------
def rec(st, t, fl=0): return bytes([st, 0x7f, fl & 255, fl >> 8]) + t.encode('latin1') + b'\0'


ents = []
for k, v in S.items():
    if not v: continue
    v.sort(key=lambda x: (x[0], x[1]))
    kinds = {x[2] for x in v}
    lab = 'Renewable' if 'R' in kinds else 'Pokewalker' if 'P' in kinds else 'One time'
    ents.append((D(k), lab, v))
ents.sort(key=lambda e: e[0].lower())
out = bytearray()
cnt = collections.Counter()
for nm, lab, v in ents:
    cnt[lab] += 1
    out += rec(1, nm + '\1' + lab)
    for od, t, kd, fl in v: out += rec(0, t + '\1' + kd, fl)
newp = [b'Items'.ljust(26, b'\0'), 4, 0, bytes(out)]
newp[2] = 7
idx = [i for i, p in enumerate(pages) if pname(p) == 'TMs and HMs'][0]
pages = [p for p in pages if pname(p) != 'Items']
pages.insert(idx + 1, newp)
head = b'GDE1' + struct.pack('<HH', ng, len(pages)) + b''.join(groups)
base = len(head) + 36 * len(pages)
tab = b''; blob = b''
for p in pages:
    tab += p[0][:26] + bytes([p[1], p[2]]) + struct.pack('<II', base + len(blob), len(p[3])); blob += p[3]
open(dst_bin, 'wb').write(head + tab + blob)
print(len(ents), 'items;', dict(cnt), '; page bytes', len(out), '; lines', sum(len(e[2]) + 1 for e in ents))
if len(sys.argv) > 5:
    for nm, lab, v in ents:
        print('%-22s %-10s' % (nm, lab)); [print('     ', x[2], x[1], x[3] or '') for x in v]
