import sys
# mk.py out "tokens": dN down, uN up, x cross, o circle, t triangle, s square, l left, r right, a=l1, b=r1, wN wait, mTEXT mark
names={'d':'down','u':'up','x':'cross','o':'circle','t':'triangle','s':'square','l':'left','r':'right','a':'l1','b':'r1','S':'start'}
out=sys.argv[1]; L=[]
for tok in sys.argv[2].split():
    c=tok[0]; rest=tok[1:]
    if c=='w': L.append('wait '+rest)
    elif c=='m': L.append('mark '+rest)
    elif c in names:
        n=int(rest) if rest.isdigit() else 1
        for _ in range(n): L+=['press '+names[c],'wait 24']
    else: raise SystemExit('bad '+tok)
open(out,'w').write('\n'.join(L)+'\n')
