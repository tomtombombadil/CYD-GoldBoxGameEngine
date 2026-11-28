"""A cluebook's numbered map entries: where each one's words are on its pages (boxes only - the words stay in the
player's PDF). pdftotext -bbox-layout's blocks in reading order (columns, top to bottom); a section's entries follow
its MAP LOCATIONS heading, numbered 1, 2, 3 ... (a number the text layer lost is taken from the order)."""
import re, sys, json
def blocks(html):
    out=[]
    for pi,(pw,ph,body) in enumerate(re.findall(r'<page width="([\d.]+)" height="([\d.]+)">(.*?)</page>',html,re.S)):
        for b in re.findall(r'<block xMin="([\d.]+)" yMin="([\d.]+)" xMax="([\d.]+)" yMax="([\d.]+)">(.*?)</block>',body,re.S):
            words=re.findall(r'>([^<]+)</word>',b[4])
            out.append((pi+1,float(b[0]),float(b[1]),float(b[2]),float(b[3]),' '.join(words)))
    return out
def sections(bl):
    """MAP LOCATIONS runs: [(start index, end index)] - to the next heading of another section"""
    runs=[];cur=None
    for i,b in enumerate(bl):
        t=b[5].replace(' ','').upper()
        if t.startswith('MAPLOCATIONS'):
            if cur: runs.append(cur)
            cur=[i,None]
        elif cur and re.match(r'^[A-Z]{1,2}\s?\.\s+[A-Z]',b[5]) and len(b[5])<40:
            cur[1]=i; runs.append(cur); cur=None
    if cur: cur[1]=len(bl); runs.append(cur)
    return runs
def entries(bl,run):
    es=[];last=0
    for b in bl[run[0]+1:run[1]]:
        t=b[5].strip()
        m=re.match(r'^(\d{1,2})\s*(.*)$',t)
        if m and int(m.group(1))==last+1 and (b[3]-b[1])<40 or (m and int(m.group(1))==last+1 and m.group(2)):
            last=int(m.group(1)); es.append({'n':last,'boxes':[] ,'text':''})
            if m.group(2): es[-1]['boxes'].append(b[:5]); es[-1]['text']+=m.group(2)+' '
            continue
        if re.match(r'^\d{1,3}$',t): continue      # (a page number, or a number out of order)
        if es: es[-1]['boxes'].append(b[:5]); es[-1]['text']+=t+' '
    return es
bl=blocks(open(sys.argv[1]).read())
for r in sections(bl):
    es=entries(bl,r)
    head=bl[r[0]]
    print(f"== p{head[0]} MAP LOCATIONS: {len(es)} entries; last {es[-1]['n'] if es else '-'}")
    for e in es: print(f"   {e['n']:2d} p{e['boxes'][0][0] if e['boxes'] else '?'} {len(e['boxes'])} box  {e['text'][:70]}")
