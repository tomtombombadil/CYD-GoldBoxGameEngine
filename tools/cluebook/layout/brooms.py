import json,numpy as np
B=json.load(open('tesh_book2.json')); Hb=np.array(B['H']); Vb=np.array(B['V'])
H,W=15,24; T=0.5
print(Hb.shape,Vb.shape)
# open side: ink<T
def nb(x,y):
    if y>0 and Hb[y,x]<T: yield x,y-1
    if y<H-1 and Hb[y+1,x]<T: yield x,y+1
    if x>0 and Vb[y,x]<T: yield x-1,y
    if x<W-1 and Vb[y,x+1]<T: yield x+1,y
# outside: cells on border with open outer side, flood
out=set(); st=[]
for x in range(W):
    if Hb[0,x]<T: st.append((x,0))
    if Hb[H,x]<T: st.append((x,H-1))
for y in range(H):
    if Vb[y,0]<T: st.append((0,y))
    if Vb[y,W]<T: st.append((W-1,y))
while st:
    c=st.pop()
    if c in out: continue
    out.add(c); st+=list(nb(*c))
seen=set(); rooms=[]
for y in range(H):
  for x in range(W):
    if (x,y) in out or (x,y) in seen: continue
    r=[];st=[(x,y)]
    while st:
        c=st.pop()
        if c in seen or c in out: continue
        seen.add(c); r.append(c); st+=list(nb(*c))
    rooms.append(sorted(r))
pl=json.load(open('cand6.json')); regs=json.load(open('tesh_regs.json'))
taken={(x+o[0],y+o[1]) for n,o in pl.items() for x,y in regs[n]}
for i,r in enumerate(rooms):
    free=[c for c in r if c not in taken]
    if free: print(i,len(r),len(free),free)
json.dump(rooms,open('brooms.json','w'))
