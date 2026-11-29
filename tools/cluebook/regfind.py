# a map's region (its blank place in the book's drawing) looked for on every page of the book
import sys, json, numpy as np, subprocess
sys.path.insert(0,'.')
from piecefind import rect_template
from cluemap import render
from locate import wall_sides, page_lines
from match import geo_blocks
from scipy import fft
g, pdf, name = sys.argv[1], sys.argv[2], sys.argv[3]
rects=[tuple(map(int,r.split(','))) for r in sys.argv[4].split(';')]
c=float(sys.argv[5]) if len(sys.argv)>5 else 20.0
bk=[b for b in geo_blocks(f'geo_{g}.txt') if b['name']==name][0]; H,V=wall_sides(bk)
n=int(subprocess.run(['pdfinfo',pdf],capture_output=True,text=True).stdout.split('Pages:')[1].split()[0])
Ls={}
for p in range(2,n+1):
    L=page_lines(render(pdf,p,100))
    if L.mean()<0.02: continue
    Ls[p]=L
for r in rects:
    t,s=rect_template(H,V,r,c,3); res=[]
    for p,L in Ls.items():
        T=np.conj(fft.rfft2(t,s=L.shape)); S=np.conj(fft.rfft2(s,s=L.shape)); P=fft.rfft2(L)
        sc=fft.irfft2(P*T,s=L.shape)/t.sum()-fft.irfft2(P*S,s=L.shape)/max(s.sum(),1)
        i=np.unravel_index(np.argmax(sc),sc.shape)
        res.append((round(float(sc[i]),3),p,int(i[1])+3,int(i[0])+3))
    res.sort(reverse=True)
    print(name,r,res[:3],flush=True)
