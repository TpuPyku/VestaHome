"""vhir - VestaHome's C++ as deslop-please's IR (docs/ir.md of github.com/deterministic-machines/deslop-please,
version 0), so its lints (module-cycle, tangle, field-leak, shallow-module) judge the split into modules (the user
2026-12-11). A syntax-only producer: each source file is a module (home.cpp, the parts vh_*.inc, the modules *.cpp
with their *.h); defs are the top-level functions, the file-level variables, the structs with their fields, the
enums' values and the macros; a function's body is a flat block of what it names - calls, defs by name, fields read
(x.f, x->f), fields written (x.f = ...), with an op when it computes. A name is given a symbol only when one def has
it (rule 2: name always, symbol when sure); a field only when one struct has that field.

    python vhir.py [out.jsonl]     then: deslop-please --from-ir out.jsonl
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'VestaHome', 'native')
PKG = 'vh'
KW = set('if for while switch return case sizeof else do int void bool char long short unsigned signed static const '
         'struct enum union typedef default break continue goto extern volatile inline float double wchar_t new delete '
         'true false NULL this'.split())

FUNC = re.compile(r'^(?P<static>static\s+)?(?:inline\s+)?(?P<ret>[A-Za-z_][\w:<>,\s\*&]*?)[\s\*&]+(?P<name>[A-Za-z_]\w*)'
                  r'\s*\((?P<params>[^;{]*?)\)\s*(?:const\s*)?\{', re.M | re.S)
VAR = re.compile(r'^(?P<static>static\s+|extern\s+)?(?:const\s+|volatile\s+|unsigned\s+|struct\s+)*(?P<type>[A-Za-z_]\w*)'
                 r'[\s\*&]+(?P<name>[A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*(?:=|;|,)', re.M)
STRUCT = re.compile(r'^(?:typedef\s+)?struct\s+(?P<name>[A-Za-z_]\w*)\s*\{(?P<body>.*?)^\}', re.M | re.S)
ENUM = re.compile(r'^(?:typedef\s+)?enum\s*\w*\s*\{(?P<body>[^}]*)\}', re.M | re.S)
MACRO = re.compile(r'^#define\s+([A-Za-z_]\w*)', re.M)
FIELD = re.compile(r'^\s+(?:const\s+|unsigned\s+|volatile\s+|struct\s+)*[A-Za-z_][\w:<>]*[\s\*&]+'
                   r'(?P<names>[A-Za-z_]\w*(?:\s*\[[^\]]*\])*(?:\s*,\s*[\*&]*\s*[A-Za-z_]\w*(?:\s*\[[^\]]*\])*)*)\s*;', re.M)
WRITE = re.compile(r'\s*(?:=(?!=)|\+=|-=|\*=|/=|\|=|&=|\^=|<<=|>>=|\+\+|--)')


def clean(t):
    """Comments and strings blanked, the line count kept (a string's inside is never code)."""
    t = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), t, flags=re.S)
    t = re.sub(r'//[^\n]*', '', t)
    t = re.sub(r"'(?:\\.|[^'\\\n])*'", "' '", t)
    return re.sub(r'"(?:\\.|[^"\\\n])*"', '""', t)


def body_end(t, i):
    """The index after the brace closing the one at t[i]."""
    depth = 0
    for j in range(i, len(t)):
        if t[j] == '{':
            depth += 1
        elif t[j] == '}':
            depth -= 1
            if not depth:
                return j + 1
    return len(t)


def line_of(t, i):
    return t.count('\n', 0, i) + 1


def files():
    out = []
    for f in sorted(os.listdir(SRC)):
        if f.startswith('test_') or f in ('stb_image.h',):
            continue
        if f == 'home.cpp' or (f.startswith('vh_') and f.endswith('.inc')) or f.endswith(('.cpp', '.h')):
            out.append(f)
    return out


def module_of(f):
    stem = f.rsplit('.', 1)[0]
    return '%s::%s' % (PKG, stem)


def read_defs(f, t):
    """(name, kind, line, extra) of one file's defs; functions carry their body's span."""
    mod = module_of(f)
    defs = []
    spans = []
    for m in FUNC.finditer(t):
        name = m.group('name')
        if name in KW or m.start() and t[m.start() - 1] not in '\n':
            continue
        start = t.index('{', m.end() - 1)
        end = body_end(t, start)
        spans.append((m.start(), end))
        defs.append(dict(name=name, kind='function', line=line_of(t, m.start()), static=bool(m.group('static')),
                         body=t[start:end], body_line=line_of(t, start), params=m.group('params')))
    inside = lambda i: any(a <= i < b for a, b in spans)
    for m in STRUCT.finditer(t):
        if inside(m.start()):
            continue
        sname = m.group('name')
        defs.append(dict(name=sname, kind='type', line=line_of(t, m.start())))
        base = m.start('body')
        for fm in FIELD.finditer(m.group('body')):
            if '(' in fm.group(0):
                continue
            for part in fm.group('names').split(','):
                fname = re.sub(r'[\*&\s]|\[.*', '', part)
                if fname:
                    defs.append(dict(name=fname, kind='field', of=sname, line=line_of(t, base + fm.start())))
    for m in VAR.finditer(t):
        if inside(m.start()) or m.group('name') in KW or m.group('type') in ('return', 'typedef', 'struct', 'enum'):
            continue
        defs.append(dict(name=m.group('name'), kind='constant', line=line_of(t, m.start()),
                         static=(m.group('static') or '').strip() == 'static'))
    for m in ENUM.finditer(t):
        if inside(m.start()):
            continue
        for vm in re.finditer(r'([A-Za-z_]\w*)\s*(?:=[^,]*)?(?:,|$)', m.group('body')):
            defs.append(dict(name=vm.group(1), kind='constant', line=line_of(t, m.start()), static=False))
    for m in MACRO.finditer(t):
        defs.append(dict(name=m.group(1), kind='constant', line=line_of(t, m.start()), static=False))
    for d in defs:
        d['file'], d['module'] = f, mod
    return defs


def symbol(d):
    if d['kind'] == 'field':   # (a struct and a function may share a name: the struct's is "struct X")
        return '%s::struct %s::%s' % (d['module'], d['of'], d['name'])
    if d['kind'] == 'type':
        return '%s::struct %s' % (d['module'], d['name'])
    return '%s::%s' % (d['module'], d['name'])


def resolve(name, here, by_name, seen=None):
    """A def's symbol when sure: the one def of that name, or the one in this file among several (a module sees
    only the modules it includes, and the shell through vh.h)."""
    cands = by_name.get(name, [])
    if seen is not None:
        cands = [d for d in cands if d['module'] in seen or (shell(d) and name in seen_shell)]
    if len(cands) == 1:
        return symbol(cands[0])
    mine = [d for d in cands if d['file'] == here]
    return symbol(mine[0]) if len(mine) == 1 else None


LOCAL = re.compile(r'(?:^|[;{(,]|\b(?:const|unsigned|struct|static))\s*[A-Za-z_][\w:<>]*[\s\*&]+'
                   r'([A-Za-z_]\w*)\s*(?=[=;,\[)]|$)', re.M)


def locals_of(params, body):
    """The names a function declares itself (its parameters, its variables): never a def's."""
    names = set(LOCAL.findall(params or ''))
    for p in (params or '').split(','):
        m = re.search(r'([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*(?:=.*)?$', p.strip())
        if m:
            names.add(m.group(1))
    names |= set(LOCAL.findall(body))
    return names - KW


def lower(body, line0, here, by_name, fields, params=None, seen=None):
    """A function's body as one flat block: what it calls, names, reads and writes."""
    kids = []
    mine = locals_of(params, body)
    computes = False
    tok = re.compile(r'(->|\.)?\s*([A-Za-z_]\w*)')
    for m in tok.finditer(body):
        name = m.group(2)
        if name in KW:
            if name in ('if', 'for', 'while', 'switch'):
                computes = True
            continue
        line = line0 + body.count('\n', 0, m.start())
        after = body[m.end():m.end() + 4]
        if m.group(1):   # a member
            fs = [sy for mod, sy in fields.get(name, []) if seen is None or mod in seen]
            fsym = fs[0] if len(fs) == 1 else None   # (a field of a struct it sees, the only one of that name)
            node = {'kind': 'field', 'name': name, 'line': line, 'children': [{'kind': 'local', 'name': '_'}]}
            if fsym:
                node['symbol'] = fsym
            if after.lstrip().startswith('('):
                node = {'kind': 'call', 'line': line, 'children': [node]}
            elif WRITE.match(body, m.end()):
                node = {'kind': 'assign', 'line': line, 'children': [node, {'kind': 'op', 'name': '='}]}
            kids.append(node)
            continue
        if name in mine:
            continue
        sym = resolve(name, here, by_name, seen)
        if not sym:
            continue
        node = {'kind': 'name', 'name': name, 'symbol': sym, 'line': line}
        if after.lstrip().startswith('('):
            node = {'kind': 'call', 'line': line, 'children': [node]}
            computes = True
        kids.append(node)
    if computes or re.search(r'[+\-*/<>!=&|]', body):
        kids.append({'kind': 'op', 'name': 'op'})
    return {'kind': 'block', 'children': kids}


SHELL = '%s::home' % PKG   # (the parts are one module each, but vh.h's names are the shell's)
seen_shell = set()


def shell(d):
    """A def of the shell: home.cpp or one of its parts (vh.h's names are defined in either - Font in vh_draw.inc)."""
    return d['module'] == SHELL or d['file'].endswith('.inc')


def includes(f, texts, acc=None):
    """The modules a .cpp/.h sees: its own and its #include "x.h" ones, through them too."""
    acc = acc if acc is not None else set()
    if module_of(f) in acc:
        return acc
    acc.add(module_of(f))
    for inc in re.findall(r'^#include\s+"([^"]+)"', texts.get(f, ('', ''))[0], re.M):
        if inc in texts:
            includes(inc, texts, acc)
    return acc


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else 'vhir.jsonl'
    texts = {}
    alld = []
    for f in files():
        raw = open(os.path.join(SRC, f), encoding='utf-8-sig', errors='replace').read()
        texts[f] = (raw, clean(raw))
        alld += read_defs(f, texts[f][1])
    seen = set()
    defs = []
    for d in alld:   # one def per symbol (a declaration and its definition, the same name twice)
        s = symbol(d)
        if s not in seen:
            seen.add(s)
            defs.append(d)
    by_name = {}
    for d in defs:
        if d['kind'] != 'field':
            by_name.setdefault(d['name'], []).append(d)
    fcount = {}
    for d in defs:
        if d['kind'] == 'field':
            fcount.setdefault(d['name'], []).append((d['module'], symbol(d)))
    fields = fcount
    lines = [{'version': 0, 'producer': 'vhir'}]
    lines.append({'def': {'symbol': PKG, 'kind': 'package', 'name': PKG, 'language': 'cpp', 'file': 'home.cpp',
                          'line': 1}})
    mods = {}
    for f in texts:   # a .cpp and its .h: one module
        mods.setdefault(module_of(f), f)
    for m, f in mods.items():
        lines.append({'def': {'symbol': m, 'kind': 'module', 'name': m.split('::')[-1], 'in': PKG, 'file': f,
                              'line': 1, 'exported': True}})
    for f, (raw, _) in texts.items():
        lines.append({'file': {'path': f, 'lines': raw.split('\n'), 'module': module_of(f)}})
    global seen_shell
    if 'vh.h' in texts:
        seen_shell = set(re.findall(r'([A-Za-z_]\w*)\s*\(', texts['vh.h'][1])) | set(
            re.findall(r'extern\s+[^;]*?([A-Za-z_]\w*)\s*;', texts['vh.h'][1]))
    for d in defs:
        rec = {'symbol': symbol(d), 'kind': d['kind'], 'name': d['name'], 'in': d['module'], 'file': d['file'],
               'line': d['line']}
        part = d['file'].endswith('.inc') or d['file'] == 'home.cpp'
        rec['exported'] = d['kind'] == 'field' or d['kind'] == 'type' or part or not d.get('static')
        if d['kind'] == 'field':
            rec['of'] = '%s::struct %s' % (d['module'], d['of'])
        if d['kind'] == 'function':
            part = d['file'].endswith('.inc') or d['file'] == 'home.cpp'
            seen = None if part else includes(d['file'], texts) | (includes(d['file'][:-4] + '.h', texts)
                                                                    if d['file'].endswith('.cpp') else set())
            rec['body'] = lower(d['body'], d['body_line'], d['file'], by_name, fields, d.get('params'), seen)
        lines.append({'def': rec})
    with open(out, 'w', encoding='utf-8') as fh:
        for rec in lines:
            fh.write(json.dumps(rec, ensure_ascii=False) + '\n')
    print('%s: %d files, %d defs' % (out, len(texts), len(defs)))


if __name__ == '__main__':
    main()
