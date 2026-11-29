# jcmp.py <eng.txt> <raw.txt>: each section's text (jbook t) found in pdftotext -raw's, in 60-letter pieces
import re,sys
norm=lambda t: re.sub(r'[^a-z0-9]','',t.lower())
R=norm(open(sys.argv[2],errors='replace').read())
secs=re.split(r'^== ([JTPI]\d+)\n',open(sys.argv[1],errors='replace').read(),flags=re.M)[1:]
bad=[]
for k,t in zip(secs[0::2],secs[1::2]):
    lines=[l for l in t.split('\n') if l.strip()]
    n=norm(' '.join(lines[1:])); miss=0; tot=0
    for i in range(0,len(n),60):
        c=n[i:i+60]
        if len(c)<20: continue
        tot+=1; miss+= c not in R
    if len(n)<40: bad.append('%s short (%d letters)'%(k,len(n)))
    elif miss: bad.append('%s %d of %d pieces not in the PDF text'%(k,miss,tot))
print('%d sections; %d to look at'%(len(secs)//2,len(bad)))
for b in bad: print('  '+b)
