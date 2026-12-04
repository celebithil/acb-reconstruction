#!/usr/bin/env python3
"""ACB context-walker split - MEASURE which side of the split is which.

This is the probe behind port/v113b_acb/LABEL_ROLES.md.  It answers one
question with data instead of with a label:

    is the choice between the two context walkers made by the MODE
    (encode/decode) or by the SIGN of the last-symbol cell?

Method: copy the port's sources into a scratch directory, splice counters into
the copy (dispatcher entry, both walker entries, and the dedup comparisons),
build it with the canonical command (gcc -m32 -O2 via the port's own Makefile),
then run one ENCODE and one DECODE of the same corpus and print the table.

Nothing in the repository is modified: every edit happens in the scratch copy.

Usage:
    python3 measure_walker_sides.py [--rung vN] [corpus-file] [work-dir]

Default rung: v113b.  Default corpus: the published source
`materials/src/AC_ASM.ASM` (any text file works; pass one to match a given run).  Exit: 0 = measured, 1 = setup failure, 2 = a splice anchor did not
match exactly once (re-anchor the probe - do NOT
fall back to an unanchored run).

WHAT IS MEASURED ON EACH RUNG
---------------------------------------------------------------
v113b_acb runs the 1.13b engine, so the pair is the `g113_*` one.  v117a_acb..v200c_acb
also SHIP the older engines, but the CLI's `b`/`r` on that rung's own version
dispatches to the rung's own family (g117 on v117a, g123 on v123c, g129 on v129b, g200
on v200c); probing `g113_*` there returns all zeros, which is a true measurement
of a dormant path and a useless answer to the question.  The profile table
below therefore names, per rung, the ACTIVE pair, its dispatcher, the two
cells and the dedup sites.

Per rung:
  mode cell   - the flat-image cell set to 1/0 by that family's encode/decode
                entry (g113 102064, g117 102828, g123 55212, g129/g200 A_MODE
                54468);
  last cell   - the cell the dispatcher writes the last coded byte into and
                then tests the sign of (g113 118356, g117 123312, g123 84148,
                g129/g200 A_NODEHD 91272);
  walker A/B  - the dedup arm and the plain arm.  On v113b..v123c they are two
                functions; on v129b/v200c they are one-line wrappers around the
                shared `g*_walk` (the arm is selected by its boolean args), so
                the counter goes into the wrapper.
  dedup       - v113b..v123c compare the candidate row against the last cell in the
                plain-walker loop and in the emitter; v129b/v200c do it in one helper,
                `g*_walk_filter`, which is spliced as a whole.

WHY THE ANCHORS ARE CODE, NOT LOG TAGS
--------------------------------------
The log-tag anchors `ACB_TRACE("WALK-DEDUP ...")` and `g113_F8769` exist in
v113b_acb only, so a tag anchor above v113b fails with exit 2.  The
anchors below are code lines every rung keeps.

MEASUREMENT CONTRACT
---------------------
`dedup comparisons` / `hits(skipped)` count CANDIDATE-ROW comparisons against
the last-symbol cell: the replay-loop site in the walker (the native
`0x8a22 cmp; je` on v113b) plus the emitter site (native `0x9b32`).  On v113b
the probe reproduces the comparison and hit counts of LABEL_ROLES.md when run on
the same corpus.

The v113b..v123c walker anchor is TWO lines, because the byte is loaded on the line
before the `if`.  The dedup counter must be spliced AFTER that load.  Splicing
it before the first line compares the OFFSET against the cell instead of the
byte and reports 8 hits instead of 8 630 on v113b - a silent, plausible-looking
wrong answer.  See dedup_before().
"""

import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
DEFAULT_CORPUS = os.path.join(REPO, 'materials', 'src', 'AC_ASM.ASM')
PIN = '1997-04-25 02:00:00'

GLOBALS = """unsigned long p_cnt[9];
unsigned long p_dedupcmp, p_deduphit;
long p_lastA_min = 0x7fffffff, p_lastA_max = -1, p_lastB_min = 0x7fffffff, p_lastB_max = -1;
unsigned long p_lastA_ge0, p_lastB_lt0;
__attribute__((destructor)) static void p_report(void) {
    fprintf(stderr,
        "PROBE dispatcher entries=%lu | ENC&cell>=0=%lu ENC&cell<0=%lu | DEC&cell>=0=%lu DEC&cell<0=%lu\\n"
        "PROBE walker A entered: ENC mode=%lu DEC mode=%lu  cell min=%ld max=%ld ge0=%lu\\n"
        "PROBE walker B entered: ENC mode=%lu DEC mode=%lu  cell min=%ld max=%ld lt0=%lu\\n"
        "PROBE dedup comparisons=%lu hits(skipped)=%lu\\n",
        p_cnt[0], p_cnt[1], p_cnt[2], p_cnt[3], p_cnt[4],
        p_cnt[5], p_cnt[6], p_lastA_min, p_lastA_max, p_lastA_ge0,
        p_cnt[7], p_cnt[8], p_lastB_min, p_lastB_max, p_lastB_lt0,
        p_dedupcmp, p_deduphit);
}
"""


def counter_walker(slot, mode, last):
    cell = 'p_lastA' if slot == 'A' else 'p_lastB'
    cond = 'v >= 0' if slot == 'A' else 'v < 0'
    tail = 'ge0' if slot == 'A' else 'lt0'
    nenc = 5 if slot == 'A' else 7
    ndec = 6 if slot == 'A' else 8
    return (
        '{   p_cnt[g113_read_dword(%d) ? %d : %d]++;\n'
        '        long v = (long)(s32)g113_read_dword(%d);\n'
        '        if (v < %s_min) %s_min = v;\n'
        '        if (v > %s_max) %s_max = v;\n'
        '        if (%s) %s_%s++; }' % (
            mode, nenc, ndec, last, cell, cell, cell, cell, cond, cell, tail))


def counter_dispatch(mode, last):
    return (
        '{   int enc = g113_read_dword(%d) != 0;\n'
        '        p_cnt[0]++;\n'
        '        if ((s32)g113_read_dword(%d) >= 0) p_cnt[enc ? 1 : 3]++;\n'
        '        else p_cnt[enc ? 2 : 4]++; }' % (mode, last))


def body_walker(name, param, slot, mode, last, indent='    '):
    """v113b..v123c: a real function whose body starts on the next line."""
    anchor = 'static void %s(u32 %s)\n{\n' % (name, param)
    new = anchor + indent + counter_walker(slot, mode, last) + '\n'
    return anchor, new


def wrapper_walker(name, call, slot, mode, last):
    """v129b/v200c: `static void NAME(u32 root) { X_walk(...); }` on one line."""
    anchor = 'static void %s(u32 root) { %s; }' % (name, call)
    new = ('static void %s(u32 root)\n{\n    %s\n    %s;\n}'
           % (name, counter_walker(slot, mode, last), call))
    return anchor, new


def dedup_before(anchor, comparator):
    """v113b..v123c: count the comparison, then leave the original `if` untouched.

    `anchor` starts at the top of the last source line before the `if`, so the
    indent of the `if` itself is the longest leading-whitespace prefix: the
    inserted counter block must be indented to the `if`, not to the anchor's
    first line.  Callers pass the whole two-line anchor, so derive it from the
    LAST line.
    """
    head, last = anchor.rsplit('\n', 1)
    indent = last[:len(last) - len(last.lstrip())]
    # Insert the counter AFTER the anchor's context lines and BEFORE the `if`:
    # on v113b..v123c the anchor carries the line that loads the compared byte
    # (`tmp = read_byte(tmp + off)`), and counting before that line would
    # compare the OFFSET against the cell instead of the byte.  Measured:
 # 8 hits instead of 8630 on v113b.
    new = (head + '\n'
           + indent + '{ extern unsigned long p_dedupcmp, p_deduphit; p_dedupcmp++;\n'
           + indent + '  if (%s) p_deduphit++; }\n' % comparator
           + last)
    return anchor, new


def dedup_filter(anchor, lhs, rhs):
    """v129b/v200c: `return lhs == rhs;` in g*_walk_filter."""
    new = ('    { extern unsigned long p_dedupcmp, p_deduphit; p_dedupcmp++;\n'
           '      if (%s == %s) { p_deduphit++; return 1; } return 0; }' % (lhs, rhs))
    return anchor, new


# Per-rung profile.  `splices` are built by build_splices(); only the data
# below differs between rungs.
PROFILES = {
    'v113b': {
        'dir': 'v113b_acb', 'ref': '113b', 'family': 'g113',
        'mode': 102064, 'last': 118356,
        'dispatch_anchor': '    g113_write_dword(118356, last_byte);',
        'walker_a': ('body', 'g113_collect_context_rows', 'node_off', 'A'),
        'walker_b': ('body', 'g113_collect_context_rows_enc', 'root', 'B'),
        'dedup': [
            ('before',
             '        tmp = g113_read_byte(tmp + 118912);\n'
             '        if (tmp != g113_read_dword(118356)) {',
             'tmp', 'g113_read_dword(118356)'),
            ('early',
             '    if (b == g113_read_dword(118356)) return slot;',
             'b', 'g113_read_dword(118356)'),
        ],
    },
    'v117a': {
        'dir': 'v117a_acb', 'ref': '117a', 'family': 'g117',
        'mode': 102828, 'last': 123312,
        'dispatch_anchor': '        g113_write_dword(123312, last);',
        'walker_a': ('body', 'g117_collect_context_rows', 'node_off', 'A'),
        'walker_b': ('body', 'g117_collect_context_rows_enc', 'root', 'B'),
        'dedup': [
            ('before',
             '        tmp = (u32)(0 - aux) >> 3;\n'
             '        if (g113_read_byte(tmp + 123856) != g113_read_dword(123312)) {',
             'g113_read_byte(tmp + 123856)', 'g113_read_dword(123312)'),
            ('early',
             '    if (g113_read_byte(window_base + ((u32)(0 - value) >> 3)) == g113_read_dword(123312))\n'
             '        return slot;',
             'g113_read_byte(window_base + ((u32)(0 - value) >> 3))',
             'g113_read_dword(123312)'),
        ],
    },
    'v123c': {
        'dir': 'v123c_acb', 'ref': '123c', 'family': 'g123',
        'mode': 55212, 'last': 84148,
        'dispatch_anchor': '        g113_write_dword(84148, result);',
        'walker_a': ('body', 'g123_collect_context_rows', 'node_off', 'A'),
        'walker_b': ('body', 'g123_collect_context_rows_enc', 'root', 'B'),
        'dedup': [
            ('before',
             '        tmp = (u32)(0 - (s32)aux) >> 3;\n'
             '        if (g113_read_byte(tmp + 84704) != g113_read_dword(84148)) {',
             'g113_read_byte(tmp + 84704)', 'g113_read_dword(84148)'),
            ('early',
             '    if (g113_read_byte(((0u - value) >> 3) + window_base) == g113_read_dword(84148))\n'
             '        return slot;',
             'g113_read_byte(((0u - value) >> 3) + window_base)',
             'g113_read_dword(84148)'),
        ],
    },
    'v129b': {
        'dir': 'v129b_acb', 'ref': '129b', 'family': 'g129',
        'mode': 54468, 'last': 91272,
        'dispatch_anchor': '        g113_write_dword(A_NODEHD, sym0);',
        'walker_a': ('wrapper', 'g129_collect_context_rows',
                     'g129_walk(root, 1, 0, 1)', 'A'),
        'walker_b': ('wrapper', 'g129_collect_context_rows_enc',
                     'g129_walk(root, 0, 1, 0)', 'B'),
        'dedup': [
            ('filter',
             '    return g113_read_byte(((0u - value) >> 3) + A_WALKPOS) == g113_read_dword(A_NODEHD);',
             'g113_read_byte(((0u - value) >> 3) + A_WALKPOS)',
             'g113_read_dword(A_NODEHD)'),
        ],
    },
    'v200c': {
        'dir': 'v200c_acb', 'ref': '200c', 'family': 'g200',
        'mode': 54468, 'last': 91272,
        'dispatch_anchor': '        g113_write_dword(A_NODEHD, sym0);',
        'walker_a': ('wrapper', 'g200_collect_context_rows',
                     'g200_walk(root, 1, 0, 1)', 'A'),
        'walker_b': ('wrapper', 'g200_collect_context_rows_enc',
                     'g200_walk(root, 0, 1, 0)', 'B'),
        'dedup': [
            ('filter',
             '    return g113_read_byte(((0u - value) >> 3) + A_WALKPOS) == g113_read_dword(A_NODEHD);',
             'g113_read_byte(((0u - value) >> 3) + A_WALKPOS)',
             'g113_read_dword(A_NODEHD)'),
        ],
    },
}


def build_splices(p):
    mode, last = p['mode'], p['last']
    splices = [
        ('#include "acb_seed.h"', '#include "acb_seed.h"\n\n' + GLOBALS),
        (p['dispatch_anchor'],
         p['dispatch_anchor'] + '\n' + counter_dispatch(mode, last)),
    ]

    for key in ('walker_a', 'walker_b'):
        spec = p[key]
        if spec[0] == 'body':
            splices.append(body_walker(spec[1], spec[2], spec[3], mode, last))
        else:
            splices.append(wrapper_walker(spec[1], spec[2], spec[3], mode, last))

    for kind, anchor, lhs, rhs in p['dedup']:
        comparator = '%s == %s' % (lhs, rhs)
        if kind == 'filter':
            splices.append(dedup_filter(anchor, lhs, rhs))
        elif kind == 'early':
            # count the comparison just before the original early-return `if`
            indent = anchor[:len(anchor) - len(anchor.lstrip())]
            new = (indent + '{ extern unsigned long p_dedupcmp, p_deduphit; p_dedupcmp++;\n'
                   + indent + '  if (%s) p_deduphit++; }\n' % comparator
                   + anchor)
            splices.append((anchor, new))
        else:
            splices.append(dedup_before(anchor, comparator))
    return splices


def splice(src, splices):
    out = src
    for old, new in splices:
        n = out.count(old)
        if n != 1:
            raise SystemExit("anchor matched %d times: %r" % (n, old[:90]))
        out = out.replace(old, new, 1)
    return out


def run(cmd, cwd=None):
    return subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, universal_newlines=True)


def parse_args(argv):
    rung = 'v113b'
    rest = []
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == '--rung':
            i += 1
            if i >= len(argv):
                return None, None, None
            rung = argv[i]
        elif a.startswith('--rung='):
            rung = a.split('=', 1)[1]
        elif a in ('-h', '--help'):
            return None, None, None
        else:
            rest.append(a)
        i += 1
    if rung not in PROFILES:
        return None, None, None
    return rung, (rest[0] if rest else None), (rest[1] if rest else None)


def main():
    rung, corpus_arg, work_arg = parse_args(sys.argv[1:])
    if rung is None:
        print("usage: %s [--rung %s] [corpus-file] [work-dir]"
              % (sys.argv[0], '|'.join(sorted(PROFILES))))
        return 1
    profile = PROFILES[rung]
    portdir = os.path.join(REPO, 'port', profile['dir'])

    corpus = corpus_arg or DEFAULT_CORPUS
    work = work_arg or tempfile.mkdtemp(prefix='acb_sides_%s_' % rung)
    if not os.path.isfile(corpus):
        print("corpus file not found: %s" % corpus)
        return 1
    os.makedirs(work, exist_ok=True)

    # The port's own sources: acb.c, ac_port.c, the Makefile and EVERY seed
    # island (v113b has one, v123c-v200c have three).  Copied, never edited in place.
    names = ['acb.c', 'ac_port.c', 'Makefile']
    for f in sorted(os.listdir(portdir)):
        if f.startswith('acb_seed') and f.endswith('.h'):
            names.append(f)
    for f in names:
        src = os.path.join(portdir, f)
        if not os.path.isfile(src):
            print("port file missing: %s" % src)
            return 1
        shutil.copy(src, work)

    src = open(os.path.join(portdir, 'ac_port.c'), encoding='utf-8').read()
    try:
        spliced = splice(src, build_splices(profile))
    except SystemExit as exc:
        print("SPLICE FAILED (%s): %s" % (rung, exc))
        return 2
    open(os.path.join(work, 'ac_port.c'), 'w', encoding='utf-8').write(spliced)

    r = run(['make', 'acb'], cwd=work)
    if r.returncode != 0:
        print("build failed:\n%s" % r.stdout)
        return 1
    acb = os.path.join(work, 'acb')

    ind = os.path.join(work, 'in')
    os.makedirs(ind, exist_ok=True)
    tin = os.path.join(ind, 'TEXT_EN.TXT')
    shutil.copy(corpus, tin)
    os.utime(tin, (0, 0))
    subprocess.run(['touch', '-d', PIN, tin], check=True)

    ref = os.path.join(work, 'T.ACB')

    print("rung   : %s  (%s, family %s)" % (rung, profile['dir'], profile['family']))
    print("corpus : %s" % corpus)
    print("scratch: %s" % work)
    print("cells  : mode=%d last=%d" % (profile['mode'], profile['last']))
    print("decode reference: %s" % (ref or 'NONE'))

    arch = os.path.join(work, 'T.ACB')
    r = run([acb, 'b', arch, tin])
    print("--- ENCODE ---")
    for line in r.stdout.splitlines():
        if line.startswith('PROBE'):
            print(line)

    if ref:
        rt = os.path.join(work, 'rt')
        os.makedirs(rt, exist_ok=True)
        r = run([acb, 'r', ref, rt])
        print("--- DECODE ---")
        for line in r.stdout.splitlines():
            if line.startswith('PROBE'):
                print(line)

    print("--- READING ---")
    print("A nonzero count in the DEC-mode columns of BOTH walkers means the split")
    print("is NOT the encode/decode direction; 'cell min/max' shows what the")
    print("dispatcher cell holds at each walker's entry.")
    return 0


if __name__ == '__main__':
    sys.exit(main())
