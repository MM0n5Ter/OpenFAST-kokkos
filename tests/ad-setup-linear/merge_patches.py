#!/usr/bin/env python3
"""Merge the Job 1/Job 4 setup patches into the overlay copies, routine by routine (unit ad-setup-linear).

  merge_patches.py <pin.f90> <patch> <overlay.f90> [--write] [--only r1,r2,...]

--only (phase 2): consider only the named routines and apply them even though the patch base
differs from the pin; their bodies are then brought up to the pin by hand (AeroDynSetup.cpp and
the overlay's #ifdef OPENFAST_KOKKOS branch).

The patches (src/modules/Aero_Dyn_Setup_Linear/patches/) were generated against an OpenFAST that
predates the pin (no general-support-structure "GS" inputs, 7-column tower table), so a routine is
applied only if (1) the patch's base text of the routine equals the pin's (comments/blank lines and
whitespace ignored), and (2) the overlay still holds the pin's routine verbatim (else main has ported
it: overlap rule, main's port is kept). An applied routine becomes
    #ifdef OPENFAST_KOKKOS / <patched routine> / #else / <pin routine> / #endif
and its module-level helpers j2_<Module>_<Routine>_* go into one #ifdef OPENFAST_KOKKOS block before
END MODULE. Prints one line per routine; writes the overlay file only with --write.
"""
import re, sys

BEG = re.compile(r'^\s*(?:(?:recursive|pure|elemental|integer|real|logical|character)(?:\s*\([^)]*\))?\S*\s+)*'
                 r'(?:subroutine|function)\s+(\w+)', re.I)
END = re.compile(r'^\s*end\s*(?:subroutine|function)\b', re.I)

def split(lines):
    out, order, stack = {}, [], []
    for i, l in enumerate(lines):
        s = '' if l.lstrip().startswith('!') else l
        m = BEG.match(s)
        if m and not re.match(r'^\s*end', s, re.I):
            stack.append((m[1].lower(), i))
        elif END.match(s) and stack:
            n, b = stack.pop()
            if not stack:
                out[n] = (b, i); order.append(n)
    return out, order

def norm(lines):
    return [re.sub(r'\s+', ' ', t.strip()).lower() for t in lines
            if t.strip() and not t.strip().startswith('!')]

def hunks(path):
    L = open(path).read().split('\n')
    H = [i for i, l in enumerate(L) if l.startswith('@@')]
    res = []
    for k, i in enumerate(H):
        e = H[k + 1] if k + 1 < len(H) else len(L)
        res.append(([l[1:] for l in L[i + 1:e] if l[:1] in ' -'],
                    [l[1:] for l in L[i + 1:e] if l[:1] in ' +']))
    return res

def main():
    pinF, P, ovF = sys.argv[1:4]
    write = '--write' in sys.argv
    only = None
    if '--only' in sys.argv:
        only = [r.lower() for r in sys.argv[sys.argv.index('--only') + 1].split(',')]
    pin = open(pinF).read().split('\n'); ov = open(ovF).read().split('\n')
    modname = 'AeroDyn_IO' if ovF.endswith('AeroDyn_IO.f90') else 'AeroDyn'
    pr, _ = split(pin)
    text = '\n'.join(ov)
    applied, helpers_new = [], []
    newroutines, base = {}, {}
    for old, new in hunks(P):
        br, _ = split(old); nr, no = split(new)
        for n in no:
            newroutines[n] = new[nr[n][0]:nr[n][1] + 1]
        for n in br:
            base[n] = norm(old[br[n][0]:br[n][1] + 1])
    owners = [n for n in newroutines if not n.startswith('j2_')]
    for n in owners:
        if only is not None and n not in only: continue
        b, e = pr[n]; pinblk = pin[b:e + 1]
        if only is None and base.get(n) != norm(pinblk):
            print(f'{modname}:{n}: NOT APPLIED (patch base differs from pin {pinF.split("/")[-1]}:{b+1}-{e+1})'); continue
        blk = '\n'.join(pinblk)
        if text.count(blk) != 1:
            print(f'{modname}:{n}: DROPPED (overlap: main ported it; overlay differs from pin)'); continue
        rep = '\n'.join(['#ifdef OPENFAST_KOKKOS',
                         f'! ad-setup-linear: body in C++ (src/modules/Aero_Dyn_Setup_Linear/AeroDynSetup.cpp)']
                        + newroutines[n] + ['#else', blk, '#endif'])
        text = text.replace(blk, rep)
        applied.append(n)
        print(f'{modname}:{n}: APPLIED (pin {b+1}-{e+1})' + (' [phase 2: hand-updated to the pin]' if only else ''))
    pref = 'j2_' + modname.lower() + '_'
    for h in newroutines:
        if not h.startswith('j2_aerodyn'): continue
        owner = next((o for o in sorted(owners, key=len, reverse=True)
                      if h.startswith(pref + o + '_')), None)
        if owner in applied:
            helpers_new += newroutines[h]
            print(f'{modname}:{h}: helper of {owner}: APPLIED')
        else:
            print(f'{modname}:{h}: helper of {owner}: not applied')
    if helpers_new:
        endm = f'END MODULE {modname}'
        assert text.count(endm) == 1
        block = '\n'.join(['#ifdef OPENFAST_KOKKOS',
                           '! ad-setup-linear: module-level helpers of the C++ setup routines (AeroDynSetup.cpp)']
                          + helpers_new + ['#endif', ''])
        i = text.rfind(endm)
        # keep the separator line that precedes END MODULE
        j = text.rfind('\n', 0, i - 1) + 1 if text[:i].rstrip('\n').endswith('-') else i
        text = text[:j] + block + text[j:]
    if write:
        open(ovF, 'w').write(text)

if __name__ == '__main__':
    main()
