import struct,sys
def info(path):
    d=open(path,'rb').read()
    ps,ppc=struct.unpack_from('<HH',d,0x28); cpc,alloc_off,alloc_end,rootc=struct.unpack_from('<IIII',d,0x30)
    ifc=struct.unpack_from('<32I',d,0x50); spare=16
    def page(n): return d[n*(ps+spare):n*(ps+spare)+ps]
    def cluster(c): return b''.join(page(c*ppc+i) for i in range(ppc))
    cs=ps*ppc; per=cs//4; fc={}
    def fat(c):
        k=c//per
        if k not in fc:
            ind=struct.unpack_from('<%dI'%per,cluster(ifc[k//per]))
            fc[k]=struct.unpack_from('<%dI'%per,cluster(ind[k%per]))
        return fc[k][c%per]
    free=sum(1 for c in range(alloc_end) if not fat(c)&0x80000000)
    def chain(c):
        out=b''
        while True:
            out+=cluster(c+alloc_off); v=fat(c)
            if v==0xffffffff or not v&0x80000000: break
            c=v&0x7fffffff
        return out
    def readdir(c,n):
        data=chain(c); r=[]
        for i in range(n):
            e=data[i*512:(i+1)*512]
            mode=struct.unpack_from('<H',e,0)[0]; ln=struct.unpack_from('<I',e,4)[0]; cl=struct.unpack_from('<I',e,0x10)[0]
            r.append((e[0x40:0x60].split(b'\0')[0].decode('latin1'),mode,ln,cl))
        return r
    def walk(c,n,pre):
        out=[]
        for name,mode,ln,cl in readdir(c,n):
            if name in('.','..') or not mode&0x8000: continue
            if mode&0x20: out+=walk(cl,ln,pre+name+'/')  or [pre+name+'/']
            else: out.append(f'{pre}{name}({ln})')
        return out
    n=readdir(rootc,1)[0][2]
    return free, walk(rootc,n,'')
for p in sys.argv[1:]:
    f,l=info(p); print(p.split('/')[-1], 'free_kib',f, '= %.2f MB'%(f/1024), l)
