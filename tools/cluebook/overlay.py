# the game's map drawn in red over the page at a place: overlay.py <game> <pdf> <block> <page> <ox> <oy> <c> <out> [k turn]
import sys, numpy as np
sys.path.insert(0,'.')
from cluemap import render
from match import geo_blocks
from PIL import Image, ImageDraw
g,pdf,name,page,ox,oy,c,out=sys.argv[1:9]; page=int(page); ox=float(ox); oy=float(oy); c=float(c)
bk=[b for b in geo_blocks(f'geo_{g}.txt') if b['name']==name][0]
im=Image.fromarray(render(pdf,page,100).astype(np.uint8)).convert('RGB'); d=ImageDraw.Draw(im)
for y in range(16):
    for x in range(16):
        q=bk['sq'][y*16+x]; X=ox+x*c; Y=oy+y*c
        for w,(a,b,cc,e) in ((q[0],(X,Y,X+c,Y)),(q[3],(X+c,Y,X+c,Y+c)),(q[6],(X,Y+c,X+c,Y+c)),(q[9],(X,Y,X,Y+c))):
            if w: d.line((a,b,cc,e),fill=(255,0,0),width=1)
pad=int(c)
im.crop((max(0,int(ox-pad)),max(0,int(oy-pad)),int(ox+17*c),int(oy+17*c))).save(out)
