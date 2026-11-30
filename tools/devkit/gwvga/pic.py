import sys
def parse(b):
    h=b[0]|b[1]<<8; w=b[2]|b[3]<<8; fl=b[9]; p=10
    p8=p16=p24=None
    if fl&1: p8=b[p:p+8]; p+=8
    if fl&2: p16=b[p:p+16]; p+=16
    if fl&8: p24=b[p:p+24]; p+=24
    px=[[0]*(w*8) for _ in range(h)]
    for y in range(h):
        for pl in range(5):
            row=b[p:p+w]; p+=w
            for x in range(w*8):
                if row[x>>3]>>(7-(x&7))&1: px[y][x]|=1<<pl
    return h,w*8,fl,p8,p16,p24,px
if __name__=='__main__':
    h,w,fl,p8,p16,p24,px=parse(open(sys.argv[1],'rb').read())
    from collections import Counter
    c=Counter(v for r in px for v in r)
    print(h,w,hex(fl),'used',sorted(c.items()))
    print('ega',[ (p16[i>>1]>>(4*(i&1)))&15 for i in range(32)])
    print('24 ',p24.hex())
