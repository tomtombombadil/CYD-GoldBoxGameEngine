import sys, re
from PIL import Image, ImageDraw
geo, blk, portals, out = sys.argv[1:5]
L=open(geo).read().split("\n"); i=[k for k,l in enumerate(L) if l.startswith("B ") and l.split()[-2]==blk][0]
sq={}
for y in range(16):
    for x in range(16):
        v=list(map(int,L[i+1+y*16+x].split())); sq[x,y]=[(v[3*d],v[3*d+1],v[3*d+2]) for d in range(4)]
dx=[0,1,0,-1]; dy=[-1,0,1,0]; D={"N":0,"E":1,"S":2,"W":3}
P=[]
for l in open(portals):
    m=re.match(r"\s*PORTAL (\d+),(\d+) (\w) -> (\d+),(\d+) said (\d+)",l)
    if m:
        x,y,d,tx,ty,said=int(m[1]),int(m[2]),D[m[3]],int(m[4]),int(m[5]),int(m[6])
        if (tx,ty)==(0,0) or said&4: continue
        P.append((x,y,d,tx,ty))
# regions: connected through open sides AND ordinary doors (not portal sides)
psides={(x,y,d) for x,y,d,_,_ in P}
reg={}; regs=[]
for s in sq:
    if s in reg: continue
    st=[s]; reg[s]=len(regs); c=[]
    while st:
        a=st.pop(); c.append(a)
        for d in range(4):
            w,door,pas=sq[a][d]
            if (a[0],a[1],d) in psides: continue
            if w and not door: continue
            n=(a[0]+dx[d],a[1]+dy[d])
            if n in sq and n not in reg and (n[0],n[1],(d+2)%4) not in psides: reg[n]=len(regs); st.append(n)
    regs.append(c)
# place regions: offsets
off={reg[(0,0)] if False else None:None}
off={}
import collections
links=collections.defaultdict(list)
for x,y,d,tx,ty in P:
    a=reg[x,y]; b=reg[tx,ty]
    # b's (tx,ty) is at a's (x,y)+d
    links[a].append((b,(x+dx[d]-tx, y+dy[d]-ty)))
    links[b].append((a,(tx-x-dx[d], ty-y-dy[d])))
conf=0
for start in range(len(regs)):
    if start in off: continue
    off[start]=(0,0) if not off else (100*len(off),0)  # separate components far apart
    q=[start]
    while q:
        a=q.pop()
        for b,(ox,oy) in links[a]:
            want=(off[a][0]+ox, off[a][1]+oy)
            if b not in off: off[b]=want; q.append(b)
            elif off[b]!=want: conf+=1
print("regions",len(regs),"links",len(P),"conflicts",conf)
for k,c in enumerate(regs): print(k,len(c),off[k])
# render main component
S=24
comp=[k for k in off if abs(off[k][0])<50]
pts=[(x+off[k][0],y+off[k][1]) for k in comp for (x,y) in regs[k]]
mnx=min(p[0] for p in pts); mny=min(p[1] for p in pts); mxx=max(p[0] for p in pts); mxy=max(p[1] for p in pts)
im=Image.new("RGB",((mxx-mnx+1)*S+40,(mxy-mny+1)*S+40),"white"); dr=ImageDraw.Draw(im)
for k in comp:
    for (x,y) in regs[k]:
        X=(x+off[k][0]-mnx)*S+20; Y=(y+off[k][1]-mny)*S+20
        dr.text((X+4,Y+6),"%d"%k,fill=(200,200,200))
        for d in range(4):
            w,door,pas=sq[x,y][d]
            if not w: continue
            seg={0:(X,Y,X+S,Y),1:(X+S,Y,X+S,Y+S),2:(X,Y+S,X+S,Y+S),3:(X,Y,X,Y+S)}[d]
            col="red" if (x,y,d) in psides else ("blue" if door else "black")
            dr.line(seg,fill=col,width=2)
im.save(out); print("span", mxx-mnx+1, mxy-mny+1)
