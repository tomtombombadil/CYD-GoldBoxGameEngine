"""ovr.py <book> <map> [+x,y,n ...] [-x,y,n ...] [ok]   - notes a looked-over map's corrections"""
import sys, json, os
p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'overrides.json')
d = json.load(open(p)) if os.path.exists(p) else {}
book, nm = sys.argv[1], sys.argv[2]
e = d.setdefault(book, {}).setdefault(nm, {'add': [], 'del': []})
for a in sys.argv[3:]:
    if a == 'ok': continue
    v = [int(t) for t in a[1:].split(',')]
    k = 'add' if a[0] == '+' else 'del'
    if v not in e[k]: e[k].append(v)
json.dump(d, open(p, 'w'), indent=0, sort_keys=True)
print(book, nm, e)
