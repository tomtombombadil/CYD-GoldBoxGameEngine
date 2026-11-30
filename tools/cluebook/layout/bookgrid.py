import sys, json, numpy as np
from PIL import Image
# the Teshwave book grid: 24 x 15 on Curse's page 25 (pt geometry from the text layer)
im=np.asarray(Image.open('/tmp/fc/c25-25.png').convert('RGB')).astype(int)
S=150/72
X0,DX=416.6,12.20
Y0,DY=58.2,12.23
W,H=24,15
def blue(px,py):
    r,g,b=im[py,px]; return b>150 and r<120 and g<150
def edge_ink(x0,y0,x1,y1):
    # fraction of samples along the middle of an edge where a band of +-2px has strong blue
    n=12; hit=0
    for t in np.linspace(0.25,0.75,n):
        px=x0+(x1-x0)*t; py=y0+(y1-y0)*t
        horiz = y0==y1
        ok=False
        for o in range(-3,4):
            qx=int(round(px*S)) + (0 if horiz else o); qy=int(round(py*S)) + (o if horiz else 0)
            if blue(qx,qy): ok=True; break
        hit+=ok
    return hit/n
Hw=np.zeros((H+1,W)); Vw=np.zeros((H,W+1))
for r in range(H+1):
    for c in range(W):
        Hw[r,c]=edge_ink(X0+c*DX,Y0+r*DY,X0+(c+1)*DX,Y0+r*DY)
for r in range(H):
    for c in range(W+1):
        Vw[r,c]=edge_ink(X0+c*DX,Y0+r*DY,X0+c*DX,Y0+(r+1)*DY)
json.dump({'H':Hw.tolist(),'V':Vw.tolist()},open('/tmp/fc/tesh_book.json','w'))
for r in range(H):
    print("".join(("--" if Hw[r,c]>.8 else ".." if Hw[r,c]>.3 else "  ") for c in range(W)))
    print("".join(("|" if Vw[r,c]>.8 else ":" if Vw[r,c]>.3 else " ")+" " for c in range(W+1)))
