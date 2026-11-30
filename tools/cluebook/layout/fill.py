import sys, json, numpy as np
geo, blk, regs_f, book_f, seed_f, out_f = sys.argv[1:7]; W,H=24,15
L=open(geo).read().split("\n"); i=[k for k,l in enumerate(L) if l.startswith("B ") and l.split()[-2]==blk][0]
sq={}
for y in range(16):
    for x in range(16):
        v=list(map(int,L[i+1+y*16+x].split())); sq[x,y]=[v[3*d] for d in range(4)]
B=json.load(open(book_f)); Hb=np.array(B['H']); Vb=np.array(B['V'])
regs={k:[tuple(c) for c in v] for k,v in json.load(open(regs_f)).items()}
placed={k:tuple(v) for k,v in json.load(open(seed_f)).items()}
def side_ink(bx,by,d):
    return [Hb[by,bx],Vb[by,bx+1],Hb[by+1,bx],Vb[by,bx]][d]
# exterior: flood from outside through sides with ink < 0.5
ext=set(); st=[]
for bx in range(W):
    for by in (0,H-1):
        st.append((bx,by,'e'))
grid_in=np.zeros((H,W),bool)
seen=set()
from collections import deque
q=deque()
for bx in range(W):
    if Hb[0,bx]<.5: q.append((bx,0))
    if Hb[H,bx]<.5: q.append((bx,H-1))
for by in range(H):
    if Vb[by,0]<.5: q.append((0,by))
    if Vb[by,W]<.5: q.append((W-1,by))
while q:
    c=q.popleft()
    if c in seen: continue
    seen.add(c); bx,by=c
    for d,(nx,ny) in enumerate([(bx,by-1),(bx+1,by),(bx,by+1),(bx-1,by)]):
        if 0<=nx<W and 0<=ny<H and side_ink(bx,by,d)<.5 and (nx,ny) not in seen: q.append((nx,ny))
inside={(x,y) for x in range(W) for y in range(H) if (x,y) not in seen}
print("inside cells",len(inside))
def cells_of(n,o): return [(x+o[0],y+o[1]) for x,y in regs[n]]
def score(n,o):
    a=[]
    for (x,y) in regs[n]:
        bx,by=x+o[0],y+o[1]
        for d in range(4):
            ink=side_ink(bx,by,d); a.append(ink if sq[x,y][d] else 1-ink)
    return float(np.mean(a))
taken={c for n,o in placed.items() for c in cells_of(n,o)}
todo=[n for n in sorted(regs,key=lambda n:-len(regs[n])) if n not in placed]
for n in todo:
    xs=[c[0] for c in regs[n]]; ys=[c[1] for c in regs[n]]
    cands=[]
    for oy in range(-min(ys),H-max(ys)):
        for ox in range(-min(xs),W-max(xs)):
            cs=cells_of(n,(ox,oy))
            if any(c not in inside or c in taken for c in cs): continue
            cands.append((score(n,(ox,oy)),ox,oy))
    cands.sort(reverse=True)
    print(n,len(regs[n]),[(round(s,3),a,b) for s,a,b in cands[:3]])
    if cands and cands[0][0]>0.7 and (len(cands)==1 or cands[0][0]-cands[1][0]>0.02):
        placed[n]=(cands[0][1],cands[0][2]); taken|=set(cells_of(n,placed[n]))
json.dump({k:list(v) for k,v in placed.items()},open(out_f,'w'))
print("left",[n for n in regs if n not in placed], "free inside", len(inside-taken))
