#!/usr/bin/env python3
"""Function census over the ACB port ladder (v101a..v200c) - the data source for
docs/GENEALOGY.md and docs/genealogy_functions.tsv. Originally produced for
the port/fam/ extraction (ход 807; the piece tree was folded back into the
committed sources at ход 811, `745c09f` - the census over the final sources
is unchanged).

What it does
------------
For every port source (v101a..v108b: acb.c, the whole port; v113b..v200c: ac_port.c, the
engine TU) it extracts the TOP-LEVEL function definitions, normalises each
body (comments stripped, whitespace collapsed) and records:

    rung, version, file, family, name, line range, body md5

plus a presence matrix: for every (family, name) it lists the rungs that
define it and whether the bodies are identical there.

Family is inferred from the function-name prefix (g113 -> 113b, g117 -> 117a,
g123 -> 123c, g129 -> 129b, g200 -> 200c, acb108_ -> 108b, acb11?_ctx etc.
fall back to the rung's own version).  The table is written to
docs/genealogy_functions.tsv; the human summary goes to stdout.

Usage:  python3 tools/port_function_census.py [--tsv PATH]
Exit:   0 always (data report, not a gate).
"""

import argparse
import collections
import hashlib
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..'))

# rung -> (native versions carried, source files: engine TU + CLI)
PORTS = [
    ('v101a', '1.01a/1.02c', 'port/v101a_acb/ac_port.c', 'port/v101a_acb/acb.c'),
    ('v102c', '1.02c', 'port/v102c_acb/ac_port.c', 'port/v102c_acb/acb.c'),
    ('v108b', '1.08b', 'port/v108b_acb/ac_port.c', 'port/v108b_acb/acb.c'),
    ('v113b', '1.13b', 'port/v113b_acb/ac_port.c', 'port/v113b_acb/acb.c'),
    ('v117a', '1.17a', 'port/v117a_acb/ac_port.c', 'port/v117a_acb/acb.c'),
    ('v123c', '1.23c', 'port/v123c_acb/ac_port.c', 'port/v123c_acb/acb.c'),
    ('v129b', '1.29b', 'port/v129b_acb/ac_port.c', 'port/v129b_acb/acb.c'),
    ('v200c', '2.00c', 'port/v200c_acb/ac_port.c', 'port/v200c_acb/acb.c'),
]

FAM_BY_PREFIX = [('g200', '200c'), ('g129', '129b'), ('g123', '123c'),
                 ('g117', '117a'), ('g113', '113b'), ('acb108', '108b'),
                 ('g108', '108b')]

DEF_RE = re.compile(
    r'^(?P<rt>(static\s+)?[A-Za-z_][A-Za-z0-9_ \*]*?)\s'
    r'\*?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*\(')


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    text = re.sub(r'(?m)//.*$', '', text)
    return text


def census(path):
    """[(name, family, line_start, line_end, bodyhash)] - top-level defs."""
    text = open(path, encoding='utf-8').read()
    lines = text.split('\n')
    out = []
    i = 0
    n = len(lines)
    while i < n:
        m = DEF_RE.match(lines[i])
        if not m:
            i += 1
            continue
        name = m.group('name')
        if name == '__attribute__':
            i += 1
            continue                 # attribute syntax, not a definition
        poff = lines[i].find('(', m.end() - len(m.group('name')) - 1)
        if poff < 0:
            i += 1
            continue
        start = sum(len(x) + 1 for x in lines[:i]) + poff
        pos = start
        depth = 0
        started = False
        while pos < len(text):
            c = text[pos]
            if c == '"' or c == "'":
                q = c
                pos += 1
                while pos < len(text):
                    if text[pos] == '\\':
                        pos += 2
                        continue
                    if text[pos] == q:
                        break
                    pos += 1
                pos += 1
                continue
            if c == '/' and pos + 1 < len(text) and text[pos + 1] == '*':
                p2 = text.find('*/', pos + 2)
                pos = len(text) if p2 < 0 else p2 + 2
                continue
            if c == '/' and pos + 1 < len(text) and text[pos + 1] == '/':
                p2 = text.find('\n', pos)
                pos = len(text) if p2 < 0 else p2
                continue
            if c == '(':
                depth += 1
            elif c == ')':
                depth -= 1
            elif c == ';' and not started:
                break                      # forward declaration
            elif c == '{':
                depth += 1
                started = True
            elif c == '}':
                depth -= 1
                if started and depth <= 0:
                    break
            pos += 1
        if not started or depth > 0:
            i += 1
            continue
        k = text.count('\n', 0, pos)       # last line of the body
        body = '\n'.join(lines[i:k + 1])
        body = re.sub(r'\s+', ' ', strip_comments(body)).strip()
        fam = 'port'
        for pref, f in FAM_BY_PREFIX:
            if name.startswith(pref):
                fam = f
                break
        else:
            mm = re.match(r'acb(1[0-9]{2}|200)_', name)
            if mm:
                fam = {'108': '108b', '117': '117a', '123': '123c',
                       '129': '129b', '200': '200c'}.get(mm.group(1), 'port')
        h = hashlib.md5(body.encode('utf-8', 'surrogateescape')).hexdigest()[:10]
        out.append((name, fam, i + 1, k + 1, h))
        i = k + 1
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--tsv', default=os.path.join(REPO, 'docs', 'genealogy_functions.tsv'))
    args = ap.parse_args()

    per_rung = {}
    rows = []
    for rung, vers, engine, cli in PORTS:
        for part, rel in (('engine', engine), ('cli', cli)):
            funcs = census(os.path.join(REPO, rel))
            if part == 'engine':
                per_rung[rung] = dict((f[0], f) for f in funcs)
            for name, fam, a, b, h in funcs:
                rows.append((rung, vers, rel, fam, name, a, b, h))

    with open(args.tsv, 'w', encoding='utf-8') as fh:
        fh.write('rung\tversion\tfile\tfamily\tname\tline_start\tline_end\tbody_md5_10\n')
        for r in rows:
            fh.write('\t'.join(str(x) for x in r) + '\n')

    # presence matrix over (family, name)
    keys = collections.defaultdict(dict)
    for rung, d in per_rung.items():
        for name, (n, fam, a, b, h) in d.items():
            keys[(fam, name)][rung] = h

    order = [p[0] for p in PORTS]
    print('%-6s %-5s %-28s %s' % ('family', 'n', 'name', 'presence (body hash per rung)'))
    for (fam, name) in sorted(keys, key=lambda k: (k[0], k[1])):
        pres = keys[(fam, name)]
        col = ' '.join('%s:%s' % (r, pres[r]) if r in pres else '%s:-' % r
                       for r in order)
        nrun = len(pres)
        same = len(set(pres.values())) == 1
        print('%-6s %-5d %-28s [%d rung%s %s] %s'
              % (fam, nrun, name, nrun, 's' if nrun > 1 else '',
                 'SAME' if (nrun > 1 and same) else ('DIFF' if nrun > 1 else '-'),
                 col))
    total = sum(len(d) for d in per_rung.values())
    shared = sum(1 for p in keys.values() if len(p) > 1)
    ident = sum(1 for p in keys.values() if len(p) > 1 and len(set(p.values())) == 1)
    print('\nfunctions total=%d  shared(name in >=2 rungs)=%d  body-identical=%d'
          % (total, shared, ident))
    return 0


if __name__ == '__main__':
    sys.exit(main())
