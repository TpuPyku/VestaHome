# vhdeps - VestaHome's parts (home.cpp + vh_*.inc, one translation unit): per part, the top-level names it defines,
# which other parts use them (exports), and the other parts' names it uses (imports).
# The lever of splitting VestaHome into modules: the least tied part goes first. Usage: vhdeps.py [part]
import os, re, sys
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'VestaHome', 'native')
parts = ['home.cpp'] + sorted(f for f in os.listdir(D) if f.startswith('vh_') and f.endswith('.inc'))
src = {}
for f in parts:
    t = open(os.path.join(D, f), encoding='utf-8-sig', errors='replace').read()
    t = re.sub(r'//[^\n]*', '', t)
    t = re.sub(r'/\*.*?\*/', '', t, flags=re.S)
    t = re.sub(r'"(?:\\.|[^"\\\n])*"', '""', t)
    src[f] = t
DEF = re.compile(r'^(?:static\s+|extern\s+)?(?:const\s+|volatile\s+|unsigned\s+|struct\s+|enum\s+)*[A-Za-z_][\w:<>]*[\s\*&]+(?:\*\s*)?([A-Za-z_]\w*)\s*(?:\(|\[|=|;|,)', re.M)
TYPE = re.compile(r'^(?:typedef\s+)?(?:struct|enum|union|class)\s+([A-Za-z_]\w*)', re.M)
MACRO = re.compile(r'^#define\s+([A-Za-z_]\w*)', re.M)
ENUMV = re.compile(r'^enum\s*\w*\s*\{([^}]*)\}', re.M | re.S)
KW = set('if for while switch return case sizeof else do int void bool char long short unsigned static const struct enum'.split())
defs = {}
for f, t in src.items():
    names = set(m.group(1) for m in DEF.finditer(t)) | set(TYPE.findall(t)) | set(MACRO.findall(t))
    for body in ENUMV.findall(t):
        names |= set(re.findall(r'([A-Za-z_]\w*)\s*(?:=[^,]*)?(?:,|$)', body))
    for n in names - KW:
        defs.setdefault(n, f)
words = {f: set(re.findall(r'[A-Za-z_]\w*', t)) for f, t in src.items()}
rows = []
for f in parts:
    mine = [n for n, g in defs.items() if g == f]
    exp = {}
    for n in mine:
        for g in parts:
            if g != f and n in words[g]:
                exp.setdefault(n, []).append(g)
    imp = {}
    for n in words[f]:
        g = defs.get(n)
        if g and g != f:
            imp.setdefault(g, []).append(n)
    rows.append((f, len(src[f].splitlines()), exp, imp))
if len(sys.argv) > 1:
    for f, n, exp, imp in rows:
        if f == sys.argv[1]:
            print('%s: %d lines' % (f, n))
            print('EXPORTS (%d):' % len(exp))
            for k, v in sorted(exp.items()):
                print('  %s -> %s' % (k, ', '.join(v)))
            print('IMPORTS from %d parts, %d names:' % (len(imp), sum(len(v) for v in imp.values())))
            for g, v in sorted(imp.items()):
                print('  %s: %s' % (g, ' '.join(sorted(v))))
else:
    for f, n, exp, imp in sorted(rows, key=lambda r: (sum(len(v) for v in r[3].values()) + len(r[2]))):
        print('%-22s %5d lines  exports %3d  imports %3d names from %2d parts' % (f, n, len(exp), sum(len(v) for v in imp.values()), len(imp)))
