# (checker tool) pieces of one block drawn over their page - to check them by eye
# pieces of one block drawn over their page(s): ovp.py <game> <pdf> <pieces json(name:[...])> <out>
import sys, json, numpy as np
sys.path.insert(0,'.')
from cluemap import render
from match import geo_blocks
from PIL import Image, ImageDraw
g,pdf,jf,out=sys.argv[1:5]
(name,pcs),=json.load(open(jf)).items()
bk=[b for b in geo_blocks(f'geo_{g}.txt') if b['name']==name][0]
COL=[(255,0,0),(0,160,0),(0,0,255),(200,0,200),(0,150,150),(220,120,0),(120,60,0),(100,100,100)]
pages=sorted({pc['page'] for pc in pcs if pc['page']})
ims=[]
for p in pages:
    im=Image.fromarray(render(pdf,p,100).astype(np.uint8)).convert('RGB'); d=ImageDraw.Draw(im)
    for k,pc in enumerate(pcs):
        if pc['page']!=p: continue
        ox,oy=pc['at']; c=pc.get('c',20)
        for x0,y0,x1,y1 in pc['rects']:
            for y in range(y0,y1):
                for x in range(x0,x1):
                    q=bk['sq'][y*16+x]; X=ox+x*c; Y=oy+y*c
                    for w,(a,b,cc,e) in ((q[0],(X,Y,X+c,Y)),(q[3],(X+c,Y,X+c,Y+c)),(q[6],(X,Y+c,X+c,Y+c)),(q[9],(X,Y,X,Y+c))):
                        if w: d.line((a+2,b+2,cc+2,e+2),fill=COL[k%8],width=2)
    ims.append(im)
W=sum(i.width for i in ims); s=Image.new('RGB',(W,max(i.height for i in ims))); x=0
for i in ims: s.paste(i,(x,0)); x+=i.width
s.save(out)
