import sys,json
exec(open('/tmp/fc/beam.py').read().split("cands={}")[0])
for a in sys.argv[8:]:
    n,o=a.split('@'); o=tuple(map(int,o.split(',')))
    print(n,o,round(score(n,o),3))
