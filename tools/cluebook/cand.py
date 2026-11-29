# a candidate piece: the page cut at its place (affine) beside the game's walls of that rectangle
import sys, numpy as np
sys.path.insert(0,'.')
from cluemap import render
from match import geo_blocks
from PIL import Image, ImageDraw
g,pdf,name,page,ox,oy,c,rect,out=sys.argv[1:10]
page=int(page); ox=float(ox); oy=float(oy); c=float(c); x0,y0,x1,y1=map(int,rect.split(','))
bk=[b for b in geo_blocks(f'geo_{g}.txt') if b['name']==name][0]
im=Image.fromarray(render(pdf,page,100).astype(np.uint8))
S=24
crop=im.crop((int(ox+(x0-0.5)*c),int(oy+(y0-0.5)*c),int(ox+(x1+0.5)*c),int(oy+(y1+0.5)*c))).resize((int((x1-x0+1)*S),int((y1-y0+1)*S)))
W=(x1-x0+1)*S; H=(y1-y0+1)*S
gm=Image.new('RGB',(W,H),'white'); d=ImageDraw.Draw(gm)
for y in range(y0,y1):
    for x in range(x0,x1):
        q=bk['sq'][y*16+x]; X=(x-x0+0.5)*S; Y=(y-y0+0.5)*S
        for w,(a,b,cc,e) in ((q[0],(X,Y,X+S,Y)),(q[3],(X+S,Y,X+S,Y+S)),(q[6],(X,Y+S,X+S,Y+S)),(q[9],(X,Y,X,Y+S))):
            if w: d.line((a,b,cc,e),fill='black',width=2)
sheet=Image.new('RGB',(2*W+10,H+20),'grey'); sheet.paste(crop,(0,20)); sheet.paste(gm,(W+10,20))
ImageDraw.Draw(sheet).text((4,4),f'{g} {name} p{page} {rect}',fill='white')
sheet.save(out)
