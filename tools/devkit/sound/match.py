# match.py <dosbox.wav> <effect wavs...>: each sound in the recording (10 ms pitch track) against the effects'
import sys,wave,array,math
def load(f):
    w=wave.open(f); r=w.getframerate(); ch=w.getnchannels(); sw=w.getsampwidth()
    raw=w.readframes(w.getnframes()); a=(array.array('h',raw) if sw==2 else array.array('B',raw))[::ch]
    a=[x-128 for x in a] if sw==1 else list(a); return r,a,(2000 if sw==2 else 8)
def track(r,a,th,t0=0,t1=None):
    win=r//100; t1=len(a) if t1 is None else min(len(a),t1); out=[]
    for i in range(t0,t1-win,win):
        s=a[i:i+win]; m=sum(s)/len(s); amp=max(s)-min(s)
        c=sum(1 for k in range(1,len(s)) if (s[k-1]-m)*(s[k]-m)<0)
        out.append(c*50 if amp>th else 0)
    return out
r,a,th=load(sys.argv[1]); full=track(r,a,th)
segs=[]; i=0
while i<len(full):
    if full[i]>=100:
        j=i; gap=0
        while j<len(full) and gap<6:
            gap = gap+1 if full[j]<100 else 0; j+=1
        segs.append((i,j-gap)); i=j
    else: i+=1
effs={}
for f in sys.argv[2:]:
    rr,aa,tt=load(f); t=track(rr,aa,tt)
    while t and t[0]==0: t.pop(0)
    effs[f.split('/')[-1]]=t[2:]   # (the first windows: the start's transient)
for s0,s1 in segs:
    seg=full[s0:s1]
    if len(seg)<5: continue
    best=[]
    for k,t in effs.items():
        if len(t)<3: continue
        bs=9
        for off in range(0,4):
            n=min(len(seg)-off,len(t))
            if n<4: continue
            d=[abs(math.log((seg[off+x]+25)/(t[x]+25))) for x in range(n)]
            bs=min(bs,sum(d)/n)
        best.append((bs,k,len(t)))
    best.sort()
    print('%.2f s %3d ms: %s (%.2f) next %s (%.2f)'%(s0/100,(s1-s0)*10,best[0][1],best[0][0],best[1][1],best[1][0]))
