import sys,re,json
geo, blk, portals = sys.argv[1:4]
L=open(geo).read().split("\n"); i=[k for k,l in enumerate(L) if l.startswith("B ") and l.split()[-2]==blk][0]
sq={}
for y in range(16):
    for x in range(16):
        v=list(map(int,L[i+1+y*16+x].split())); sq[x,y]=[(v[3*d],v[3*d+1],v[3*d+2]) for d in range(4)]
dx=[0,1,0,-1]; dy=[-1,0,1,0]; D={"N":0,"E":1,"S":2,"W":3}
ps=set()
for l in open(portals):
    m=re.match(r"\s*PORTAL (\d+),(\d+) (\w) -> (\d+),(\d+) said (\d+)",l)
    if m: ps.add((int(m[1]),int(m[2]),D[m[3]]))
reg={}; regs=[]
for s in sorted(sq, key=lambda p:(p[1],p[0])):
    if s in reg: continue
    st=[s]; reg[s]=len(regs); c=[]
    while st:
        a=st.pop(); c.append(a)
        for d in range(4):
            w,door,pas=sq[a][d]
            if (a[0],a[1],d) in ps: continue
            if w and not door: continue
            n=(a[0]+dx[d],a[1]+dy[d])
            if n in sq and n not in reg and (n[0],n[1],(d+2)%4) not in ps: reg[n]=len(regs); st.append(n)
    regs.append(c)
json.dump({"g%d"%k:c for k,c in enumerate(regs) if len(c)>=3}, open(sys.argv[4],'w'))
for y in range(16): print(" ".join("%2d"%reg[x,y] for x in range(16)))
