import sys, json, re, numpy as np
geo, blk, regs_f, book_f, portals_f, seed_f, out_f = sys.argv[1:8]; W,H=24,15
L=open(geo).read().split("\n"); i=[k for k,l in enumerate(L) if l.startswith("B ") and l.split()[-2]==blk][0]
sq={}
for y in range(16):
    for x in range(16):
        v=list(map(int,L[i+1+y*16+x].split())); sq[x,y]=[v[3*d] for d in range(4)]
B=json.load(open(book_f)); Hb=np.array(B['H']); Vb=np.array(B['V'])
regs={k:[tuple(c) for c in v] for k,v in json.load(open(regs_f)).items()}
seed={k:tuple(v) for k,v in json.load(open(seed_f)).items()}
owner={c:k for k,v in regs.items() for c in v}
def side_ink(bx,by,d): return [Hb[by,bx],Vb[by,bx+1],Hb[by+1,bx],Vb[by,bx]][d]
def score(n,o):
    a=[]
    for (x,y) in regs[n]:
        for d in range(4):
            ink=side_ink(x+o[0],y+o[1],d); a.append(ink if sq[x,y][d] else 1-ink)
    return float(np.mean(a))
dx=[0,1,0,-1]; dy=[-1,0,1,0]; D={"N":0,"E":1,"S":2,"W":3}
P=[]
for l in open(portals_f):
    m=re.match(r"\s*PORTAL (\d+),(\d+) (\w) -> (\d+),(\d+)",l)
    if not m: continue
    x,y,d,tx,ty=int(m[1]),int(m[2]),D[m[3]],int(m[4]),int(m[5])
    if (tx,ty)==(0,0) or (x,y) not in owner or (tx,ty) not in owner: continue
    P.append((owner[x,y],owner[tx,ty],(x+dx[d]-tx,y+dy[d]-ty)))   # off[b]-off[a]
cands={}
for n in regs:
    if n in seed: cands[n]=[(1.0,seed[n])]; continue
    xs=[c[0] for c in regs[n]]; ys=[c[1] for c in regs[n]]
    c=[(score(n,(ox,oy)),(ox,oy)) for oy in range(-min(ys),H-max(ys)) for ox in range(-min(xs),W-max(xs))]
    c.sort(reverse=True); cands[n]=c[:25]+[(0.45,None)]   # None: not drawn in the book
order=sorted(regs,key=lambda n:(n not in seed,-len(regs[n])))
def total(state):
    s=0
    for n,(sc,o) in state.items(): s+=(sc-0.5)*len(regs[n]) if o else 0
    for a,b,rel in P:
        if a in state and b in state and state[a][1] and state[b][1]:
            oa,ob=state[a][1],state[b][1]
            s+= 2.0 if (ob[0]-oa[0],ob[1]-oa[1])==rel else 0
    return s
beam=[({},set())]
for n in order:
    nb=[]
    for st,taken in beam:
        for sc,o in cands[n]:
            if o is None: nb.append(({**st,n:(sc,None)},taken)); continue
            cs={(x+o[0],y+o[1]) for x,y in regs[n]}
            if cs & taken: continue
            nb.append(({**st,n:(sc,o)},taken|cs))
    nb.sort(key=lambda t:-total(t[0])); beam=nb[:60]
best=beam[0][0]
for n in sorted(best,key=lambda n:int(n[1:])): print(n,len(regs[n]),best[n][1],round(best[n][0],3))
cons=sum(1 for a,b,rel in P if best[a][1] and best[b][1] and (best[b][1][0]-best[a][1][0],best[b][1][1]-best[a][1][1])==rel)
print("portals agreeing",cons,"of",len(P))
json.dump({n:list(v[1]) for n,v in best.items() if v[1]},open(out_f,'w'))
