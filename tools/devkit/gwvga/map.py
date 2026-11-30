import sys
from pic import parse
from collections import Counter, defaultdict
def ppm(p):
    b=open(p,'rb').read(); i=b.index(b'\n'); _,w,h,_m=b[:i].split(); w,h=int(w),int(h); d=b[i+1:]
    return w,h,d
def match(picf, shot):
    h,w,fl,p8,p16,p24,px=parse(open(picf,'rb').read())
    W,H,d=ppm(shot)
    m=defaultdict(Counter)
    for y in range(h):
        for x in range(w):
            i=(y*W+x)*3; m[px[y][x]][tuple(d[i:i+3])]+=1
    return m,p24,p16
if __name__=='__main__':
    m,p24,p16=match(sys.argv[1],sys.argv[2])
    for v in sorted(m):
        top=m[v].most_common(2); n=sum(m[v].values())
        print(v, n, [ (tuple(c//4 for c in k), cnt) for k,cnt in top])
