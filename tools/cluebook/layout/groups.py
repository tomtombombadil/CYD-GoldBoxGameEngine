import sys, json, re, collections
regs_f, portals_f = sys.argv[1:3]
regs=json.load(open(regs_f)); owner={tuple(c):k for k,v in regs.items() for c in v}
dx=[0,1,0,-1]; dy=[-1,0,1,0]; D={"N":0,"E":1,"S":2,"W":3}
E=collections.defaultdict(list)
for l in open(portals_f):
    m=re.match(r"\s*PORTAL (\d+),(\d+) (\w) -> (\d+),(\d+)",l)
    if not m: continue
    x,y,d,tx,ty=int(m[1]),int(m[2]),D[m[3]],int(m[4]),int(m[5])
    if (tx,ty)==(0,0) or (x,y) not in owner or (tx,ty) not in owner: continue
    a,b=owner[x,y],owner[tx,ty]
    o=(x+dx[d]-tx, y+dy[d]-ty)    # off[b] - off[a]
    E[a].append((b,o,(x,y,"NESW"[d],tx,ty))); E[b].append((a,(-o[0],-o[1]),(x,y,"NESW"[d],tx,ty)))
seen={}
for s in regs:
    if s in seen: continue
    seen[s]=(0,0); q=[s]; grp=[s]; bad=[]
    while q:
        a=q.pop()
        for b,o,info in E[a]:
            w=(seen[a][0]+o[0],seen[a][1]+o[1])
            if b not in seen: seen[b]=w; q.append(b); grp.append(b)
            elif seen[b]!=w: bad.append((a,b,info,seen[b],w))
    print("group",[ (g,seen[g]) for g in grp])
    for x in bad: print("   conflict",x)
