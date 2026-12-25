import struct,json,numpy as np,os,math,sys
OUT=sys.argv[1] if len(sys.argv) > 1 else 'demos/creator/assets/models'
CT={5120:'b',5121:'B',5122:'h',5123:'H',5125:'I',5126:'f'}; NC={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}
def load_glb(fn):
    b=open(fn,'rb').read(); clen,ctype=struct.unpack_from('<II',b,12); d=json.loads(b[20:20+clen]); boff=20+clen+8
    def acc(i):
        a=d['accessors'][i]; bv=d['bufferViews'][a['bufferView']]; n=NC[a['type']]; fmt=CT[a['componentType']]; size=np.dtype(fmt).itemsize*n
        off=boff+bv.get('byteOffset',0)+a.get('byteOffset',0); arr=np.frombuffer(b,dtype=np.dtype(fmt),count=a['count']*n,offset=off)
        return arr.reshape(a['count'],n).astype(np.float64) if n>1 else arr
    return d, acc

def clamp01(x): return max(0.0,min(1.0,x))
def sstep(e0,e1,v):
    t=clamp01((v-e0)/(e1-e0)); return t*t*(3-2*t)
def gauss(x,s): return math.exp(-0.5*(x/s)**2)

def smile_delta(p):
    x,y,z=p
    if z < 0.06 or y < 1.25 or y > 1.38: return None
    sx=abs(x)
    wc=gauss(sx-0.032,0.030)*gauss(y-1.300,0.025)
    wk=gauss(sx-0.100,0.050)*gauss(y-1.335,0.040)
    w=wc+0.35*wk
    if w < 0.002: return None
    dy=0.030*wc + 0.010*wk
    dx=(1 if x>=0 else -1)*(0.014*wc + 0.006*wk)
    # mouth centre dips a touch for a clear smile arc
    wm=gauss(x,0.032)*gauss(y-1.300,0.025)
    dy -= 0.006*wm
    return (dx,dy,0.0)

def build_delta(p):
    x,y,z=p
    if y < 0.28 or y > 1.28: return None
    w=sstep(0.28,0.42,y)*(1.0-sstep(1.16,1.28,y))
    if w < 0.002: return None
    return (x*0.18*w, 0.0, z*0.10*w)

def shape_entries(glb, spec):
    d, acc = load_glb(glb)
    mat_names=[m['name'] for m in d.get('materials',[])]
    mesh_entries=[]
    for mi,m in enumerate(d.get('meshes',[])):
        for pi,pr in enumerate(m['primitives']):
            P=acc(pr['attributes']['POSITION'])
            mat=mat_names[pr['material']] if 'material' in pr else ''
            shapes=[]
            for name, fn in spec:
                if name=='Smile' and mat not in ('skin','mouth','blush'): continue
                verts=[]; deltas=[]
                for vi,p in enumerate(P):
                    dd=fn(p)
                    if dd is None: continue
                    if abs(dd[0])+abs(dd[1])+abs(dd[2]) < 1e-5: continue
                    verts.append(vi); deltas.append(dd)
                if verts:
                    shapes.append((name,verts,deltas))
            if shapes:
                mesh_entries.append((mi,pi,len(P),shapes))
    return mesh_entries

def small(v):
    """Seven bits a byte, the lowest first; the top bit says that more follow."""
    out=bytearray()
    while v > 127: out.append(v & 127 | 128); v >>= 7
    out.append(v); return out

def packed(verts, deltas):
    """The moves of one shape as docs/characters.md tells them; these shapes leave normals alone."""
    if not verts: return struct.pack('<I', 0)
    step=max(2e-5, 2*max(abs(x) for d in deltas for x in d)/32766); out=bytearray(struct.pack('<Iff', len(verts), step, .004))
    at=nxt=0
    while at < len(verts):
        run=1
        while at+run < len(verts) and verts[at+run] == verts[at]+run: run+=1
        out+=small(verts[at]-nxt)+small(run-1); nxt=verts[at]+run; at+=run
    bits=bytearray()
    for at in range(0, len(verts), 32):
        rows=np.round(np.array(deltas[at:at+32])/step).astype(int).T; low=rows.min(1); wide=[int(x).bit_length() for x in rows.max(1)-low]
        out+=struct.pack('<6h', *low, 0, 0, 0)+bytes((wide[0] | wide[1] << 4, wide[2], 0))
        word=n=0
        for row, base, w in zip(rows, low, wide):
            for x in row: word|=int(x-base) << n; n+=w
        bits+=word.to_bytes((n+7)//8, 'little')
    return bytes(out+bits)

def write_shapes(path, entries):
    out=bytearray(b'SHAPES02')
    def u32(v): out.extend(struct.pack('<I',v))
    u32(len(entries))
    for mesh,prim,vc,shapes in entries:
        u32(mesh); u32(prim); u32(vc); u32(len(shapes))
        for name,verts,deltas in shapes:
            nb=name.encode(); u32(len(nb)); out.extend(nb); u32(0); out.extend(packed(verts, deltas))
    open(path,'wb').write(out)
    print(path, len(entries), [(e[1], [(s[0],len(s[1])) for s in e[3]]) for e in entries])

body=shape_entries(OUT+'/creator_body.glb', [('Smile', smile_delta), ('Broad', build_delta), ('Slim', lambda p: tuple(-v for v in build_delta(p)) if build_delta(p) else None)])
write_shapes(OUT+'/creator_body.shapes', body)
clothes=shape_entries(OUT+'/creator_clothes.glb', [('Broad', build_delta), ('Slim', lambda p: tuple(-v for v in build_delta(p)) if build_delta(p) else None)])
write_shapes(OUT+'/creator_clothes.shapes', clothes)
write_shapes(OUT+'/creator_hat.shapes', [])

# Hair stand-in shapes: each piece carries the shapes it is asked for or sliders move.
def visible(fn):
    def out(p):
        d = fn(p)
        if d is None: return None
        if abs(d[0]) + abs(d[1]) + abs(d[2]) < 1e-5: return None
        return d
    return out

def base_tuck(p):
    x, y, z = p
    w = sstep(0.02, 0.14, z) * (1.0 - sstep(1.43, 1.52, y))
    return (0.0, 0.012 * w, -0.045 * w)
def base_comb(p):
    x, y, z = p
    w = sstep(0.0, 0.13, z) * sstep(1.42, 1.53, y)
    return (0.0, 0.05 * w, -0.025 * w)
def base_len(p):
    x, y, z = p
    w = 1.0 - sstep(1.40, 1.50, y)
    return (0.0, -0.045 * w, 0.0)
def base_volume(p):
    x, y, z = p
    w = sstep(1.29, 1.45, y)
    return (x * 0.18 * w, 0.0, z * 0.10 * w)
def fringe_len(p):
    x, y, z = p
    w = 1.0 - sstep(1.46, 1.56, y)
    return (0.0, -0.045 * w, 0.01 * w)
def top_height(p):
    x, y, z = p
    w = 0.2 + 0.8 * sstep(1.52, 1.64, y)
    return (0.0, 0.045 * w, 0.0)
def sides_len(p):
    x, y, z = p
    w = 1.0 - sstep(1.18, 1.42, y)
    return (0.0, -0.065 * w, 0.0)
def back_len(p):
    x, y, z = p
    w = 1.0 - sstep(1.15, 1.42, y)
    return (0.0, -0.07 * w, -0.01 * w)
def back_gather(p):
    x, y, z = p
    w = 1.0 - sstep(1.15, 1.45, y)
    return (-x * 0.55 * w, 0.035 * w, 0.015 * w)
def tied_len(p):
    x, y, z = p
    w = 1.0 - sstep(1.18, 1.45, y)
    return (0.0, -0.07 * w, 0.0)

hair_specs = {
    'creator_hair_base_short': [('CombUp', base_comb), ('TuckBangs', base_tuck), ('HairLength', base_len), ('HairVolume', base_volume)],
    'creator_hair_base_buzz': [('CombUp', base_comb), ('TuckBangs', base_tuck), ('HairLength', base_len), ('HairVolume', base_volume)],
    'creator_hair_front_fringe': [('FringeLength', fringe_len)],
    'creator_hair_front_swept': [],
    'creator_hair_top_quiff': [('TopHeight', top_height)],
    'creator_hair_top_bun': [('TopHeight', top_height)],
    'creator_hair_sides_locks': [('SidesLength', sides_len)],
    'creator_hair_sides_braids': [('SidesLength', sides_len)],
    'creator_hair_back_bob': [('BackLength', back_len), ('GatherBack', back_gather)],
    'creator_hair_back_long': [('BackLength', back_len), ('GatherBack', back_gather)],
    'creator_hair_tied_ponytail': [('TiedLength', tied_len)],
    'creator_hair_tied_twintails': [('TiedLength', tied_len)],
}
for hname, hspec in hair_specs.items():
    wrapped = [(name, visible(fn)) for name, fn in hspec]
    entries = shape_entries(OUT + '/' + hname + '.glb', wrapped)
    write_shapes(OUT + '/' + hname + '.shapes', entries)
