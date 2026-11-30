import sys, json, numpy as np
geo, blk, regs_f, book_f = sys.argv[1:5]
W,H = int(sys.argv[5]), int(sys.argv[6])
L=open(geo).read().split("\n"); i=[k for k,l in enumerate(L) if l.startswith("B ") and l.split()[-2]==blk][0]
sq={}
for y in range(16):
    for x in range(16):
        v=list(map(int,L[i+1+y*16+x].split())); sq[x,y]=[v[3*d] for d in range(4)]
B=json.load(open(book_f)); Hb=np.array(B['H']); Vb=np.array(B['V'])
regs=json.load(open(regs_f))
def side_ink(bx,by,d):
    if d==0: return Hb[by,bx]
    if d==2: return Hb[by+1,bx]
    if d==3: return Vb[by,bx]
    return Vb[by,bx+1]
res={}
for name,cells in regs.items():
    cells=[tuple(c) for c in cells]
    xs=[c[0] for c in cells]; ys=[c[1] for c in cells]
    best=[]
    for oy in range(-min(ys), H-max(ys)):
        for ox in range(-min(xs), W-max(xs)):
            a=[]
            for (x,y) in cells:
                for d in range(4):
                    ink=side_ink(x+ox,y+oy,d)
                    a.append(ink if sq[x,y][d] else 1-ink)
            best.append((float(np.mean(a)),ox,oy))
    best.sort(reverse=True)
    res[name]=best[:3]
    print(name,len(cells),[(round(s,3),ox,oy) for s,ox,oy in best[:3]])
json.dump(res,open('/tmp/fc/place_out.json','w'))
