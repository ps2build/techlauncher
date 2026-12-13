import struct,sys,zlib
sys.path.insert(0,'.')
from icn import parse
def decode(b,o):
    size,=struct.unpack_from('<I',b,o); o+=4; end=o+size; out=[]
    while o<end and len(out)<16384:
        code,=struct.unpack_from('<H',b,o); o+=2
        if code >= 0x8000:
            n=0x10000-code; out+=list(struct.unpack_from('<%dH'%n,b,o)); o+=2*n
        else:
            v,=struct.unpack_from('<H',b,o); o+=2; out+=[v]*code
    return out,size
def png(path,w,h,px):
    raw=b''.join(b'\0'+bytes(sum(([(p&31)*255//31,((p>>5)&31)*255//31,((p>>10)&31)*255//31] for p in px[y*w:(y+1)*w]),[])) for y in range(h))
    def ch(t,d): c=t+d; return struct.pack('>I',len(d))+c+struct.pack('>I',zlib.crc32(c)&0xffffffff)
    open(path,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw))+ch(b'IEND',b''))
for p in sys.argv[1:]:
    d=parse(p); px,size=decode(d['b'],d['texoff'])
    print(p,'rle bytes',size,'texels',len(px),'distinct',len(set(px)),'alpha bits set',sum(1 for x in px if x&0x8000))
    png(p.replace('.icn','_tex.png'),128,128,px)
