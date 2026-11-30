import sys,json
exec(open('/tmp/fc/beam.py').read().split("cands={}")[0])
placed={k:tuple(v) for k,v in json.load(open('prop_out.json')).items()}
taken={(x+o[0],y+o[1]) for n,o in placed.items() for x,y in regs[n]}
for n in sorted(regs,key=lambda n:-len(regs[n])):
    if n in placed: continue
    xs=[c[0] for c in regs[n]]; ys=[c[1] for c in regs[n]]
    c=[]
    for oy in range(-min(ys),H-max(ys)):
        for ox in range(-min(xs),W-max(xs)):
            cs={(x+ox,y+oy) for x,y in regs[n]}
            if cs&taken: continue
            c.append((round(score(n,(ox,oy)),3),(ox,oy)))
    c.sort(reverse=True); print(n,len(regs[n]),c[:4])
# portals touching unplaced
for a,b,rel in P:
    if (a in placed)!=(b in placed): print("P",a,b,rel)
