# track.py <wav> [t0 t1]: the pitch track (20 ms windows, zero crossings) of a WAV, 8- or 16-bit
import sys,wave,array
w=wave.open(sys.argv[1]); r=w.getframerate(); ch=w.getnchannels(); sw=w.getsampwidth()
raw=w.readframes(w.getnframes())
a=(array.array('h',raw) if sw==2 else array.array('B',raw))[::ch]
a=[x-128 for x in a] if sw==1 else list(a)
t0=float(sys.argv[2]) if len(sys.argv)>2 else 0; t1=float(sys.argv[3]) if len(sys.argv)>3 else 1e9
win=r//50; out=[]
for i in range(int(t0*r),min(len(a),int(t1*r))-win,win):
    s=a[i:i+win]; m=sum(s)/len(s); amp=max(s)-min(s)
    cross=sum(1 for k in range(1,len(s)) if (s[k-1]-m)*(s[k]-m)<0)
    out.append('%d'%(cross*25) if amp>(2000 if sw==2 else 8) else '.')
print(len(out)*20,'ms:',' '.join(out))
