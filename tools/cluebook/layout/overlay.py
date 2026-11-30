import sys,json
from PIL import Image, ImageDraw
geo, blk, regs_f, place_f, out = sys.argv[1:6]
L=open(geo).read().split("\n"); i=[k for k,l in enumerate(L) if l.startswith("B ") and l.split()[-2]==blk][0]
sq={}
for y in range(16):
    for x in range(16):
        v=list(map(int,L[i+1+y*16+x].split())); sq[x,y]=[v[3*d] for d in range(4)]
regs=json.load(open(regs_f)); pl=json.load(open(place_f))
im=Image.open('/tmp/fc/c25-25.png').convert('RGB'); d=ImageDraw.Draw(im)
S=150/72; X0,DX=416.6,12.20; Y0,DY=58.2,12.23
for k,(ox,oy) in pl.items():
    for (x,y) in regs[k]:
        bx,by=x+ox,y+oy
        X=(X0+bx*DX)*S; Y=(Y0+by*DY)*S; w=DX*S; h=DY*S
        for dd in range(4):
            if not sq[x,y][dd]: continue
            seg={0:(X+3,Y+2,X+w-3,Y+2),1:(X+w-2,Y+3,X+w-2,Y+h-3),2:(X+3,Y+h-2,X+w-3,Y+h-2),3:(X+2,Y+3,X+2,Y+h-3)}[dd]
            d.line(seg,fill=(255,0,0),width=2)
        d.text((X+4,Y+6),k,fill=(200,0,0))
im.crop((int(395*S),int(40*S),int(720*S),int(270*S))).resize((975,690)).save(out)
