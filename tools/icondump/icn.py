import struct,sys
def parse(path):
    b=open(path,'rb').read(); o=0
    magic,shapes,tex,unk,verts=struct.unpack_from('<IIIfI',b,o); o+=20
    V=[]
    for v in range(verts):
        pos=[struct.unpack_from('<4h',b,o+8*s) for s in range(shapes)]; o+=8*shapes
        n=struct.unpack_from('<4h',b,o); o+=8
        uv=struct.unpack_from('<2h',b,o); o+=4
        col=struct.unpack_from('<4B',b,o); o+=4
        V.append((pos,n,uv,col))
    # animation header
    aid,flen,anispeed,offset,nframes=struct.unpack_from('<IIfII',b,o); o+=20
    for f in range(nframes):
        shape,keys=struct.unpack_from("<2I",b,o); o+=8; o+=8*keys
    texoff=o
    return dict(magic=hex(magic),shapes=shapes,tex=hex(tex),unk=unk,verts=verts,frames=nframes,flen=flen,texoff=texoff,rest=len(b)-o,V=V,b=b)
for p in sys.argv[1:]:
    d=parse(p); V=d['V']
    print(p, {k:d[k] for k in ('magic','shapes','tex','unk','verts','frames','flen','texoff','rest')})
    xs=[v[0][0][0] for v in V]; ys=[v[0][0][1] for v in V]; zs=[v[0][0][2] for v in V]
    print(' pos x',min(xs),max(xs),'y',min(ys),max(ys),'z',min(zs),max(zs),'w',set(v[0][0][3] for v in V[:50]))
    us=[v[2][0] for v in V]; vs=[v[2][1] for v in V]
    print(' uv u',min(us),max(us),'v',min(vs),max(vs))
    cols=[v[3] for v in V]; print(' colours sample',cols[:6], 'distinct',len(set(cols)))
    print(' normals sample',[v[1] for v in V[:4]])
