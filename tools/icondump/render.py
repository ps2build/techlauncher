import sys,struct,zlib,math
sys.path.insert(0,'.')
from icn import parse
from tex import decode,png
def render(path,out,yaw):
    d=parse(path); px,_=decode(d['b'],d['texoff']); V=d['V']
    W=H=256; img=[0x7C00|0x3E0]*(W*H); zb=[1e9]*(W*H)
    pts=[]
    for pos,n,uv,col in V:
        x,y,z,w=[c/4096 for c in pos[0]]
        c,s=math.cos(yaw),math.sin(yaw); x,z=x*c+z*s,-x*s+z*c
        pts.append((W/2+x*48, H*0.85+y*48, z, uv[0]/4096*128, uv[1]/4096*128))
    for t in range(0,len(pts),3):
        a,b,c=pts[t:t+3]
        minx=int(max(0,min(a[0],b[0],c[0]))); maxx=int(min(W-1,max(a[0],b[0],c[0])))
        miny=int(max(0,min(a[1],b[1],c[1]))); maxy=int(min(H-1,max(a[1],b[1],c[1])))
        den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
        if abs(den)<1e-9: continue
        for yy in range(miny,maxy+1):
            for xx in range(minx,maxx+1):
                l1=((b[1]-c[1])*(xx-c[0])+(c[0]-b[0])*(yy-c[1]))/den
                l2=((c[1]-a[1])*(xx-c[0])+(a[0]-c[0])*(yy-c[1]))/den
                l3=1-l1-l2
                if min(l1,l2,l3)<0: continue
                z=l1*a[2]+l2*b[2]+l3*c[2]
                if z>=zb[yy*W+xx]: continue
                zb[yy*W+xx]=z
                u=l1*a[3]+l2*b[3]+l3*c[3]; v=l1*a[4]+l2*b[4]+l3*c[4]
                img[yy*W+xx]=px[min(127,max(0,int(v)))*128+min(127,max(0,int(u)))]
    png(out,W,H,img)
render('files/PS1_DKWDRV__list.icn','files/dkw_front.png',0.0)
render('files/PS1_DKWDRV__list.icn','files/dkw_turn.png',0.6)
render('files/BOOT__BOOT.icn','files/boot_front.png',0.0)
