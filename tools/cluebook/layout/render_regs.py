import sys,json,re
from PIL import Image, ImageDraw
geo, blk, regs_f, portals_f, out = sys.argv[1:6]
L=open(geo).read().split("\n"); i=[k for k,l in enumerate(L) if l.startswith("B ") and l.split()[-2]==blk][0]
sq={}
for y in range(16):
    for x in range(16):
        v=list(map(int,L[i+1+y*16+x].split())); sq[x,y]=[(v[3*d],v[3*d+1]) for d in range(4)]
regs=json.load(open(regs_f)); owner={tuple(c):k for k,v in regs.items() for c in v}
D={"N":0,"E":1,"S":2,"W":3}; ps={}
for l in open(portals_f):
    m=re.match(r"\s*PORTAL (\d+),(\d+) (\w) -> (\d+),(\d+)",l)
    if m: ps[int(m[1]),int(m[2]),D[m[3]]]=(int(m[4]),int(m[5]))
S=40; im=Image.new("RGB",(16*S+40,16*S+40),"white"); d=ImageDraw.Draw(im)
import colorsys
for (x,y),k in owner.items():
    h=(int(k[1:])*0.137)%1; r,g,b=colorsys.hsv_to_rgb(h,0.25,1)
    d.rectangle((30+x*S,30+y*S,30+x*S+S,30+y*S+S),fill=(int(r*255),int(g*255),int(b*255)))
    d.text((30+x*S+3,30+y*S+3),k,fill="black")
for (x,y),s in sq.items():
    ox,oy=30+x*S,30+y*S
    for dd in range(4):
        w,door=s[dd]
        if not w: continue
        seg={0:(ox,oy,ox+S,oy),1:(ox+S,oy,ox+S,oy+S),2:(ox,oy+S,ox+S,oy+S),3:(ox,oy,ox,oy+S)}[dd]
        col="red" if (x,y,dd) in ps else ("blue" if door else "black")
        d.line(seg,fill=col,width=3 if door else 2)
        if (x,y,dd) in ps:
            t=ps[x,y,dd]; tx={0:(ox+S//2-8,oy+2),1:(ox+S-22,oy+S//2),2:(ox+S//2-8,oy+S-12),3:(ox+2,oy+S//2)}[dd]
            d.text(tx,"%d,%d"%t,fill="red")
for k in range(16):
    d.text((30+k*S+S//2-4,10),str(k),fill="black"); d.text((8,30+k*S+S//2-6),str(k),fill="black")
im.save(out)
