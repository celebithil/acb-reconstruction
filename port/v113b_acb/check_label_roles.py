#!/usr/bin/env python3
"""ACB 1.13b port v113b - LABEL/ROLE consistency check (port/v113b_acb).

WHY THIS EXISTS
---------------
The two context walkers of this engine (native 0x882f and 0x8acb) are NOT the
encode and the decode path.  On other rungs they are labelled "ENC walker" /
"DEC walker"; here they are two SPECIALISATIONS of one routine, selected by the SIGN of the
last-symbol cell (native [0x1ce54]; in the port the same cell is `g113_m32(118356)`,
written decimal by this port) - a pure data predicate, identical in
both directions.  The measured proof is in LABEL_ROLES.md (both walkers run in
both directions; the cell is a real byte at walker A's entry in 100% of entries
and exactly -1 at walker B's entry in 100% of entries).

A direction word in a name is therefore unverifiable by running anything: the
bytes the codec emits do not depend on it.  This script is the part that IS
verifiable - it parses the source, derives each walker's class from its BODY
(does the body compare a window byte against the last cell?), and then asserts
that the identifiers, the trace tags and the call graph all agree with the
derived class.  Comments and string literals are stripped before the structural
analysis, so a label can never justify itself.

REVERSING the labels (swap the WALK-DEDUP/WALK-PLAIN trace tags, the two
emitter names, or the two walker names) makes this script go RED while every
byte-exact gate stays GREEN - that is the point.  Run `--selftest` to assert
exactly that on three such inversions.

THE DIRECTION MARKER ON THE PLAIN SIDE (why rule 1 is not simply "no direction word")
----------------------------------------------------------------------------
The plain (non-dedup) side carries the direction-bearing names
`g113_collect_context_rows_enc` / `g113_collect_leaf_rows_enc`; the engine
prefix g113_ is uniform, and the direction word is a ladder marker, not a claim
the code verifies.  These are
ACKNOWLEDGED markers - a ticket, not a claim.  The checker therefore encodes
that state EXPLICITLY
(DEFERRED_DIRECTION) instead of silently ignoring direction words: a direction
suffix is accepted only on those exact plain-side names, and anywhere else
(`_dec`, or `_enc` on the dedup side) it is a FAIL.

THE R12/R13 LADDER LABELS
-----------------------------------
The two funnel emitters use the ladder-wide canonical spellings
`g113_emit_funnel_slot_dec` (R12, with dedup) and
`g113_emit_funnel_slot_enc` (R13, without dedup).  These suffixes are LADDER
LABELS, not directions (LABEL_ROLES.md): the class is asserted by the explicit
EMITTER_CLASS map below, not by the suffix alone.  Swapping the two names makes
the class map disagree with the walk body and goes RED.

Usage:  python3 check_label_roles.py [path/to/ac_port.c]
        python3 check_label_roles.py --selftest [path/to/ac_port.c]
Exit:   0 = consistent, 1 = at least one assertion failed, 2 = cannot parse.
"""

import re
import sys

DEFAULT = "ac_port.c"
LAST_CELL = "118356"        # native 0x1ce54; the port writes it decimal

# The acknowledged direction markers on the plain side of the split (see the
# docstring); the engine prefix g113_ is uniform, so they spell
# `g113_collect_*_enc`.  A rename removes these entries.
DEFERRED_DIRECTION = {
    "g113_collect_context_rows_enc",
    "g113_collect_leaf_rows_enc",
}

EMITTER_RE = re.compile(r'^g113_emit_funnel_slot_(dec|enc)$')
EMITTER_CLASS = {"dec": "dedup", "enc": "plain"}   # ladder labels, not directions
WALKER_CALL_RE = re.compile(r'\b(g113_collect_context_rows\w*)\s*\(')
DIR_SUFFIX_RE = re.compile(r'_(enc|dec)$')


def strip_comments_and_strings(src):
    """Remove comments and string/char literals, keeping byte offsets stable."""
    out = list(src)
    i, n = 0, len(src)
    while i < n:
        c = src[i]
        if c == '/' and i + 1 < n and src[i + 1] == '*':
            j = src.find('*/', i + 2)
            j = n if j < 0 else j + 2
            for k in range(i, j):
                out[k] = ' '
            i = j
        elif c == '/' and i + 1 < n and src[i + 1] == '/':
            j = src.find('\n', i)
            j = n if j < 0 else j
            for k in range(i, j):
                out[k] = ' '
            i = j
        elif c in '"\'':
            q, j = c, i + 1
            while j < n and src[j] != q:
                j += 2 if src[j] == '\\' else 1
            j = min(j + 1, n)
            for k in range(i + 1, j - 1):
                out[k] = ' '
            out[i] = q
            i = j
        else:
            i += 1
    return ''.join(out)


def function_spans(code):
    """{name: (start, end)} for every `static ... name(...) { ... }` definition.

    The name is NOT restricted to one prefix (the walker family is
    `g113_collect_*` now, not `g113_F*`).  A `;` before the opening brace marks
    a declaration or
    a static object initialised by a call, never a definition, and is skipped.
    """
    spans = {}
    for m in re.finditer(r'\bstatic\b[^;{}()]*?\b([A-Za-z_]\w*)\s*\(', code):
        name = m.group(1)
        brace = code.find('{', m.end())
        if brace < 0:
            continue
        semi = code.find(';', m.end())
        if 0 <= semi < brace:
            continue
        depth, i = 0, brace
        while i < len(code):
            if code[i] == '{':
                depth += 1
            elif code[i] == '}':
                depth -= 1
                if depth == 0:
                    break
            i += 1
        spans[name] = (m.start(), i)
    return spans


def callees(code, span):
    s, e = span
    return re.findall(r'\b([A-Za-z_]\w*)\s*\(', code[s:e])


def find_dispatcher(code, spans):
    for name, (s, e) in spans.items():
        if 'if ((s32)last_byte >= 0)' in code[s:e]:
            return name, code[s:e]
    return None, None


def split_arms(body):
    """Return (ge0_region, lt0_region) of the OUTER
    `if ((s32)last_byte >= 0) { ... } else { ... }`.  The arms are found by brace
    matching, not by the first literal `else` (a nested if/else in the ge0 block
    would otherwise be mistaken for the arm boundary)."""
    key = body.find('if ((s32)last_byte >= 0)')
    if key < 0:
        return None, None
    ob = body.find('{', key)
    if ob < 0:
        return None, None
    depth, i = 0, ob
    while i < len(body):
        if body[i] == '{':
            depth += 1
        elif body[i] == '}':
            depth -= 1
            if depth == 0:
                break
        i += 1
    ge0 = body[ob:i + 1]
    rest = body[i + 1:]
    m = re.search(r'\belse\b', rest)
    if not m:
        return ge0, ''
    eb = rest.find('{', m.end())
    if eb < 0:
        return ge0, rest[m.end():]
    depth, j = 0, eb
    while j < len(rest):
        if rest[j] == '{':
            depth += 1
        elif rest[j] == '}':
            depth -= 1
            if depth == 0:
                break
        j += 1
    return ge0, rest[eb:j + 1]


def trace_tags(src, spans):
    """{name: tag word} from the walker's own `"TAG-<word> enter"` literal,
    whether printed through `fprintf(stderr, ...)` or the `ACB_TRACE(...)`
    macro."""
    out = {}
    for name, (s, e) in spans.items():
        m = re.search(r'"[A-Z]+-(\w+)\s+enter', src[s:e])
        if m:
            out[name] = m.group(1)
    return out


def analyze(src):
    """Return (dispatcher, fails, notes); dispatcher is None if unparseable."""
    code = strip_comments_and_strings(src)
    spans = function_spans(code)
    fails = []
    notes = []

    disp, body = find_dispatcher(code, spans)
    if disp is None:
        return None, ["no dispatcher with `if ((s32)lbyte >= 0)` found"], notes

    ge0, lt0 = split_arms(body)
    if ge0 is None:
        return disp, ["cannot locate the `if ((s32)lbyte >= 0)` dispatch"], notes

    def walkers_in(region):
        return sorted({c for c in WALKER_CALL_RE.findall(region or '') if c in spans})

    arm_ge0, arm_lt0 = walkers_in(ge0), walkers_in(lt0)
    if len(arm_ge0) != 1 or len(arm_lt0) != 1:
        return disp, ["cannot resolve the two dispatch arms: %r / %r"
                      % (arm_ge0, arm_lt0)], notes
    walk_a, walk_b = arm_ge0[0], arm_lt0[0]

    def body_of(n):
        s, e = spans[n]
        return code[s:e]

    cls_a = 'dedup' if LAST_CELL in body_of(walk_a) else 'plain'
    cls_b = 'dedup' if LAST_CELL in body_of(walk_b) else 'plain'
    if cls_a == cls_b:
        return disp, ["%s and %s have the same body class (%s); the A/B split is "
                      "not observable in the source" % (walk_a, walk_b, cls_a)], notes
    notes.append("dispatcher %s: last cell >= 0 -> %s (body class: %s)"
                 % (disp, walk_a, cls_a))
    notes.append("dispatcher %s: last cell <  0 -> %s (body class: %s)"
                 % (disp, walk_b, cls_b))

    def direction_fail(name, cls, role):
        m = DIR_SUFFIX_RE.search(name)
        if not m:
            return None
        if name in DEFERRED_DIRECTION and cls == 'plain':
            return None                     # the acknowledged deferred marker
        return ("%s: %s-side name carries the direction suffix %r; the split is "
                "selected by the SIGN of the last cell (%s), not by direction"
                % (name, role, m.group(1), LAST_CELL))

    # 1. identifier rule - the body-derived class must agree with the name.
    for n, cls in ((walk_a, cls_a), (walk_b, cls_b)):
        f = direction_fail(n, cls, cls)
        if f:
            fails.append(f)

    # 2. trace tags must agree with the derived class.
    tags = trace_tags(src, spans)
    for n, cls in ((walk_a, cls_a), (walk_b, cls_b)):
        tag = tags.get(n)
        if tag is None:
            fails.append("%s: no `\"TAG-<word> enter\"` trace found" % n)
        elif tag.lower() != cls:
            fails.append("%s: trace tag says %r but the body class is %r"
                         % (n, tag, cls))

    # 3. call graph - each walker calls exactly one funnel, whose emitter's name
    #    marker must equal the walker's body-derived class.
    emitters = {n: m.group(1) for n in spans if (m := EMITTER_RE.match(n))}
    funnels = {n for n in spans
               if any(c in emitters for c in callees(code, spans[n]))}
    for n, cls in ((walk_a, cls_a), (walk_b, cls_b)):
        fs = [c for c in dict.fromkeys(callees(code, spans[n])) if c in funnels]
        if len(fs) != 1:
            fails.append("cannot resolve one funnel for %s: %r" % (n, fs))
            continue
        funnel = fs[0]
        f = direction_fail(funnel, cls, cls)
        if f:
            fails.append(f)
        es = [c for c in dict.fromkeys(callees(code, spans[funnel])) if c in emitters]
        if len(es) != 1:
            fails.append("cannot resolve one emitter for funnel %s: %r" % (funnel, es))
            continue
        emit = es[0]
        if EMITTER_CLASS[emitters[emit]] != cls:
            fails.append("%s (%s class) -> funnel %s -> %s, whose name marker is %r"
                         % (n, cls, funnel, emit, emitters[emit]))
        else:
            notes.append("walker %s (%s class) -> funnel %s -> %s (ok)"
                         % (n, cls, funnel, emit))
    return disp, fails, notes


def report(disp, fails, notes, path):
    for x in notes:
        print(x)
    if fails:
        print("")
        for f in fails:
            print("FAIL: %s" % f)
        print("LABEL/ROLE CHECK: FAIL (%d)" % len(fails))
        return 1
    print("")
    print("LABEL/ROLE CHECK: PASS (identifiers, stderr tags and call graph all "
          "agree with the body-derived classes)")
    return 0


def selftest(src):
    """Assert the checker measures something: the unmutated source must PASS,
    and each of three label inversions must go RED."""
    rc = 0
    disp, fails, _ = analyze(src)
    good = disp is not None and not fails
    print("[selftest] positive (unmutated): %s%s"
          % ("PASS" if good else "RED", "" if good else " -> %r" % fails))
    if not good:
        rc = 1

    def swap_names(s):
        return (s.replace('g113_collect_context_rows_enc', '@@ENC@@')
                 .replace('g113_collect_context_rows', 'g113_collect_context_rows_enc')
                 .replace('@@ENC@@', 'g113_collect_context_rows'))

    def swap_tags(s):
        return (s.replace('WALK-DEDUP', '@@T@@').replace('WALK-PLAIN', 'WALK-DEDUP')
                 .replace('@@T@@', 'WALK-PLAIN'))

    def swap_emitters(s):
        return (s.replace('g113_emit_funnel_slot_dec', '@@E@@')
                 .replace('g113_emit_funnel_slot_enc', 'g113_emit_funnel_slot_dec')
                 .replace('@@E@@', 'g113_emit_funnel_slot_enc'))

    cases = [
        ("swap the two walker names (dedup/plain inversion)", swap_names),
        ("swap the WALK-DEDUP/WALK-PLAIN trace tags", swap_tags),
        ("swap the two emitter names", swap_emitters),
    ]
    for label, mut in cases:
        _mdisp, mfails, _ = analyze(mut(src))
        red = bool(mfails)
        print("[selftest] %-52s -> %s"
              % (label, "RED (detected)" if red else "GREEN (MISSED)"))
        if not red:
            rc = 1
    print("[selftest] %s" % ("OK" if rc == 0 else "DEFECTIVE"))
    return rc


def main(argv):
    run_selftest = False
    args = []
    for a in argv:
        if a == '--selftest':
            run_selftest = True
        else:
            args.append(a)
    path = args[0] if args else DEFAULT
    try:
        src = open(path, 'r', encoding='utf-8', errors='replace').read()
    except OSError as exc:
        print("cannot read %s: %s" % (path, exc))
        return 2
    return selftest(src) if run_selftest else report(*analyze(src), path=path)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
