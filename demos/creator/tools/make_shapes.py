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

def write_shapes(path, entries):
    out=bytearray(b'SHAPES01')
    def u32(v): out.extend(struct.pack('<I',v))
    def f32(v): out.extend(struct.pack('<f',float(v)))
    u32(len(entries))
    for mesh,prim,vc,shapes in entries:
        u32(mesh); u32(prim); u32(vc); u32(len(shapes))
        for name,verts,deltas in shapes:
            nb=name.encode(); u32(len(nb)); out.extend(nb); u32(len(verts))
            for v in verts: u32(v)
            for d in deltas:
                f32(d[0]); f32(d[1]); f32(d[2])
            for _ in deltas:
                f32(0); f32(0); f32(0)
    open(path,'wb').write(out)
    print(path, len(entries), [(e[1], [(s[0],len(s[1])) for s in e[3]]) for e in entries])

body=shape_entries(OUT+'/creator_body.glb', [('Smile', smile_delta), ('Broad', build_delta), ('Slim', lambda p: tuple(-v for v in build_delta(p)) if build_delta(p) else None)])
write_shapes(OUT+'/creator_body.shapes', body)
clothes=shape_entries(OUT+'/creator_clothes.glb', [('Broad', build_delta), ('Slim', lambda p: tuple(-v for v in build_delta(p)) if build_delta(p) else None)])
write_shapes(OUT+'/creator_clothes.shapes', clothes)
write_shapes(OUT+'/creator_hat.shapes', [])
