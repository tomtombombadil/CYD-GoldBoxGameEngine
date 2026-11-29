"""Maps found by hand (fullscale / regfind, checked by eye) read as readall.py reads them and added to read_<game>.json:
readsome.py <game> <pdf> name:page:c:x:y[:score] ..."""
import sys, json, collections
sys.path.insert(0,'.')
from cluemap import render, ink
from sides import oriented, features, kind
from refine import refine
from match import geo_blocks
g,pdf=sys.argv[1],sys.argv[2]
blocks={b['name']:b for b in geo_blocks(f'./geo_{g}.txt')}
out=json.load(open(f'./read_{g}.json'))
pages={}
for spec in sys.argv[3:]:
    f=spec.split(':'); name=f[0]+':'+f[1]; p=int(f[2]); c=float(f[3]); ox=float(f[4]); oy=float(f[5])
    sc=float(f[6]) if len(f)>6 else 0.6
    if p not in pages: pages[p]=ink(render(pdf,p,200))
    S=pages[p]; s,X,Y,C=refine(S,blocks[name],ox*2,oy*2,c*2)
    sides={}
    for yy in range(16):
        for xx in range(16):
            for d in (0,2,4,6):
                pt=oriented(S,X,Y,C,xx,yy,d)
                if pt is None: continue
                sides[f'{xx},{yy},{d}']=kind(features(pt,C))
    out[name]={'page':p,'score':sc,'reg':[float(s),float(X),float(Y),float(C)],'sides':sides,'by_hand':True}
    print(name,p,round(float(s),2),collections.Counter(sides.values()).most_common(4),flush=True)
json.dump(out,open(f'./read_{g}.json','w'))
