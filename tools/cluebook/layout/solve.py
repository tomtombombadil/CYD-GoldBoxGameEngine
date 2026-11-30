import sys, json, re, numpy as np
geo, blk, regs_f, book_f, portals_f = sys.argv[1:6]; W,H=int(sys.argv[6]),int(sys.argv[7])
exec(open('/tmp/fc/place.py').read().split("res={}")[0].replace("geo, blk, regs_f, book_f = sys.argv[1:5]\nW,H = int(sys.argv[5]), int(sys.argv[6])",""))
regs={k:[tuple(c) for c in v] for k,v in regs.items()}
owner={c:k for k,v in regs.items() for c in v}
def score(name,ox,oy):
    a=[]
    for (x,y) in regs[name]:
        bx,by=x+ox,y+oy
        if not (0<=bx<W and 0<=by<H): return 0
        for d in range(4):
            ink=side_ink(bx,by,d); a.append(ink if sq[x,y][d] else 1-ink)
    return float(np.mean(a))
dx=[0,1,0,-1]; dy=[-1,0,1,0]; D={"N":0,"E":1,"S":2,"W":3}
P=[]
for l in open(portals_f):
    m=re.match(r"\s*PORTAL (\d+),(\d+) (\w) -> (\d+),(\d+) said (\d+)",l)
    if m:
        x,y,d,tx,ty=int(m[1]),int(m[2]),D[m[3]],int(m[4]),int(m[5])
        if (tx,ty)==(0,0): continue
        if (x,y) in owner and (tx,ty) in owner: P.append((owner[x,y],x,y,d,owner[tx,ty],tx,ty))
# best placement per region (exhaustive)
best={}
for n in regs:
    xs=[c[0] for c in regs[n]]; ys=[c[1] for c in regs[n]]
    cand=[(score(n,ox,oy),ox,oy) for oy in range(-min(ys),H-max(ys)) for ox in range(-min(xs),W-max(xs))]
    cand.sort(reverse=True); best[n]=cand
# greedy: place regions by confidence (score margin * size), propagate by portals
placed={}
order=sorted(regs, key=lambda n: -(best[n][0][0]-best[n][1][0])*len(regs[n]) - best[n][0][0]*len(regs[n])*0.1)
def occupied(n,ox,oy):
    taken={(x+placed[m][0],y+placed[m][1]) for m in placed for (x,y) in regs[m]}
    return any((x+ox,y+oy) in taken for (x,y) in regs[n])
changed=True
for n in order:
    if n in placed: continue
    # implied by portals from placed regions
    imp={}
    for a,x,y,d,b,tx,ty in P:
        if a in placed and b==n:
            o=(placed[a][0]+x+dx[d]-tx, placed[a][1]+y+dy[d]-ty); imp[o]=imp.get(o,0)+1
        if b in placed and a==n:
            o=(placed[b][0]+tx-x-dx[d], placed[b][1]+ty-y-dy[d]); imp[o]=imp.get(o,0)+1
    opts=[(score(n,o[0],o[1])+0.05*c,o) for o,c in imp.items()]
    opts+= [(s,(ox,oy)) for s,ox,oy in best[n][:5]]
    opts.sort(reverse=True)
    for s,o in opts:
        if s>=0.75 and not occupied(n,*o): placed[n]=o; break
for n in regs: print(n, len(regs[n]), placed.get(n), round(score(n,*placed[n]),3) if n in placed else None)
# consistency of portals
ok=bad=0
for a,x,y,d,b,tx,ty in P:
    if a in placed and b in placed:
        if (placed[a][0]+x+dx[d], placed[a][1]+y+dy[d])==(placed[b][0]+tx, placed[b][1]+ty): ok+=1
        else: bad+=1
print("portals consistent",ok,"not",bad)
json.dump({n:list(o) for n,o in placed.items()},open('/tmp/fc/solve_out.json','w'))
