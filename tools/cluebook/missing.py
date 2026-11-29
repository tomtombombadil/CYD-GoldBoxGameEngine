# The squares of each table map whose game walls the cluebook drawing lacks - another map's piece drawn there, or the
# map's own piece drawn elsewhere. missing.py <game> <pdf> (in the checker's folder: read_ / warp_ / geo_<game>)
# per table map: the squares whose game walls the drawing lacks (another map's piece there, drawn elsewhere?)
import sys, json, numpy as np
sys.path.insert(0,'.')
from cluemap import render
from locate import page_lines
from match import geo_blocks
from assign import side_val
g, pdf = sys.argv[1], sys.argv[2]
rd=json.load(open(f'read_{g}.json')); wp=json.load(open(f'warp_{g}.json'))
B={b['name']:b for b in geo_blocks(f'geo_{g}.txt')}
pages={}
for name in sorted(wp, key=lambda n: wp[n]['page']):
    if rd[name]['score']<0.6: continue
    p=rd[name]['page']
    if p not in pages: pages[p]=page_lines(render(pdf,p,100))
    L=pages[p]; s,X,Y,C=rd[name]['reg']; ox,oy,c=X/2,Y/2,C/2
    bk=B[name]; grid=[]
    miss=0
    for y in range(16):
        row=''
        for x in range(16):
            q=bk['sq'][y*16+x]
            sides=[(q[0],(x,y,x+1,y)),(q[6],(x,y+1,x+1,y+1)),(q[9],(x,y,x,y+1)),(q[3],(x+1,y,x+1,y+1))]
            ws=[side_val(L,ox+a*c,oy+b*c,ox+cc*c,oy+d*c) for w,(a,b,cc,d) in sides if w]
            ws=[v for v in ws if v is not None]
            if not ws: row+=' '
            elif np.mean(ws)<0.3: row+='.'; miss+=1
            else: row+='#'
        grid.append(row)
    if miss>=6:
        print(f'{g} {name} page {p} walls not drawn: {miss} squares')
        for r in grid: print('    |'+r+'|')
