import sys, json, re, numpy as np
exec(open('/tmp/fc/beam.py').read().split("cands={}")[0])
placed=dict(seed); taken={(x+o[0],y+o[1]) for n,o in placed.items() for x,y in regs[n]}
changed=True
while changed:
    changed=False
    for a,b,rel in P:
        for s,t,r in ((a,b,rel),(b,a,(-rel[0],-rel[1]))):
            if s in placed and t not in placed:
                o=(placed[s][0]+r[0],placed[s][1]+r[1])
                cs={(x+o[0],y+o[1]) for x,y in regs[t]}
                inb=all(0<=x<W and 0<=y<H for x,y in cs)
                sc=score(t,o) if inb else 0
                ok=inb and not (cs&taken) and sc>=float(__import__("os").environ.get("TH","0.6"))
                print(("ACCEPT" if ok else "reject"), s,"->",t,o,round(sc,3), "overlap" if inb and cs&taken else "")
                if ok: placed[t]=o; taken|=cs; changed=True
json.dump({k:list(v) for k,v in placed.items()},open(out_f,'w'))
print(len(placed),"placed:",sorted(placed,key=lambda n:int(n[1:])))
