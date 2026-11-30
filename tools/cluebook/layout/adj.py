import sys,json
exec(open('/tmp/fc/beam.py').read().split("cands={}")[0])
dr={}
for y in range(16):
    for x in range(16):
        v=list(map(int,L[i+1+y*16+x].split())); dr[x,y]=[v[3*d+1] for d in range(4)]
placed={k:tuple(v) for k,v in json.load(open(sys.argv[8])).items()}
seenp=set()
for n,o in placed.items():
    for (x,y) in regs[n]:
        for d in range(4):
            nx,ny=x+dx[d],y+dy[d]
            if not(0<=nx<16 and 0<=ny<16): continue
            m=owner.get((nx,ny))
            if m is None or m==n: continue
            if not (dr[x,y][d] or not sq[x,y][d]): continue
            key=(n,m)
            if key in seenp: continue
            seenp.add(key)
            st= "placed"+str(placed[m]) if m in placed else ""
            print(n,o,"->",m,"door" if dr[x,y][d] else "open","same-offset score",round(score(m,o),3) if all(0<=a+o[0]<W and 0<=b+o[1]<H for a,b in regs[m]) else "oob",st, "agree" if m in placed and placed[m]==o else "")
