"""border_check.py FILE.png ...: a border must be 640x480 RGBA and fully transparent at x 64-575, y 48-431, because it
is drawn over the game: anything left there tints the picture (rounded corners in the outer 12 pixels are fine)."""
import sys,zlib,struct,collections
def load(p):
    d=open(p,'rb').read(); i=8; z=b''
    while i<len(d):
        n,t=struct.unpack('>I4s',d[i:i+8]); c=d[i+8:i+8+n]; i+=12+n
        if t==b'IHDR': w,h=struct.unpack('>II',c[:8])
        if t==b'IDAT': z+=c
    r=zlib.decompress(z); st=w*4; prev=bytearray(st); rows=[]; o=0
    for y in range(h):
        f=r[o]; a=bytearray(r[o+1:o+1+st]); o+=1+st
        for x in range(st):
            l=a[x-4] if x>3 else 0; u=prev[x]; ul=prev[x-4] if x>3 else 0
            if f==1:a[x]=(a[x]+l)&255
            elif f==2:a[x]=(a[x]+u)&255
            elif f==3:a[x]=(a[x]+(l+u)//2)&255
            elif f==4:
                q=l+u-ul;A=abs(q-l);B=abs(q-u);C=abs(q-ul)
                a[x]=(a[x]+(l if A<=B and A<=C else u if B<=C else ul))&255
        rows.append(a); prev=a
    return w,h,rows
for p in sys.argv[1:]:
    w,h,R=load(p)
    if (w,h)!=(640,480): print(p,"is",w,"x",h,"and must be 640 x 480"); continue
    ins=[(R[y][x*4+3],tuple(R[y][x*4:x*4+3]),x,y) for y in range(48,432) for x in range(64,576)]
    core=[q for q in ins if 76<=q[2]<564 and 60<=q[3]<420]
    nz=[q for q in core if q[0]]
    edge=[q for q in ins if q[0]>8 and q not in ()  and not (76<=q[2]<564 and 60<=q[3]<420)]
    out=[R[y][x*4+3] for y in range(h) for x in range(w) if not(64<=x<576 and 48<=y<432)]
    print(p.split('/')[-1],'core px alpha>0:',len(nz),'max',max([q[0] for q in nz],default=0),collections.Counter(q[0] for q in nz).most_common(4),'| edge band >8:',len(edge),'| outside not opaque:',sum(a<255 for a in out),'min',min(out))
