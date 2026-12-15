#!/usr/bin/env python3
"""aerodyn-step analysis: wall-time share of AeroDyn.f90's per-step routines from a wsamp profile.
usage: ad_report.py <prefix> <hz> [--csv label] [--top N]
<prefix>.stacks / <prefix>.maps come from scripts/wsamp/wsamp.c (main thread, wall clock).
Per routine R of module [aerodyn] (AeroDyn.f90):
  incl  % of samples with R anywhere on the stack
  own   % of samples whose deepest [aerodyn] frame is R (R's body, inlined helpers, and every callee
        outside AeroDyn.f90: BEMT, IfW, ModMesh, NWTC, BLAS, libc ...)
  self  % of samples whose innermost frame is R (R's body plus what gfortran inlined into it)
  callees: the frame directly below R in the 'own' samples, by owner (top 4)
Then the module totals of the AD step: what share of wall is inside AD_UpdateStates/AD_CalcOutput,
split by the owner of the innermost frame.
Notes/aerodyn-step-placement.md section 2 explains the method; inlined routines are invisible."""
import sys, os, re, collections
sys.argv = [sys.argv[0]] + sys.argv[1:]
pre, hz = sys.argv[1], float(sys.argv[2]); args = sys.argv[3:]
top = int(args[args.index('--top') + 1]) if '--top' in args else 40
# reuse the resolver of scripts/wsamp/wsamp_report.py without running its report
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'wsamp', 'wsamp_report.py')).read()
cut = src.index("N = len(stacks)")
g = {'__name__': 'wsamp_lib'}
saved = sys.argv; sys.argv = [saved[0], pre, str(hz)]
exec(compile(src[:cut], 'wsamp_report.py', 'exec'), g)
sys.argv = saved
stacks = g['stacks']; N = len(stacks); dt = 1.0 / hz

def owner(f):
    m = re.search(r'\[(\w+)\]$', f)
    if m:
        mod = m.group(1).lower()
        if mod in ('aerodyn',): return 'AD'
        if mod.startswith('aerodyn_types') or mod.endswith('_types'): return 'types(copy/destroy/extrap)'
        if mod.startswith('bemt') or mod.startswith('dbemt'): return 'BEMT/DBEMT'
        if mod.startswith('unsteadyaero') or mod == 'ua': return 'UA'
        if mod.startswith('airfoilinfo'): return 'AFI'
        if mod.startswith('ifw') or mod.startswith('inflowwind') or mod.startswith('seast') or mod.startswith('wavefield'): return 'IfW/WaveField'
        if mod.startswith('fvw'): return 'FVW'
        if mod.startswith('modmesh') or mod.startswith('nwtc') or mod.startswith('syssubs') or mod.startswith('nwtc_num'): return 'ModMesh/NWTC'
        if mod.startswith('aeroacoustics'): return 'AA'
        return mod
    if '@libopenblas' in f or 'gemm' in f.lower(): return 'BLAS'
    if '@libgfortran' in f or f.startswith('_gfortran'): return 'libgfortran'
    if '@libc' in f or f in ('memcpy', 'memmove', 'malloc', 'free', 'memset') or f.startswith('__memcpy') or f.startswith('_int_'): return 'libc(alloc/copy)'
    if '@libm' in f or f in ('sin', 'cos', 'atan2', 'sincos', 'acos', 'exp', 'pow', 'sqrt'): return 'libm'
    if 'omp' in f.lower() or '@libgomp' in f: return 'OpenMP'
    return 'other'

def base(f):
    return re.sub(r'\s*\[\w+\]$', '', f).lower()

incl = collections.Counter(); own = collections.Counter(); selfc = collections.Counter()
callee = collections.defaultdict(collections.Counter)
step = collections.Counter(); nstep = 0
ENTRY = ('ad_updatestates', 'ad_calcoutput')
for s in stacks:
    seen = set()
    for f in s:
        if owner(f) == 'AD':
            b = base(f)
            if b not in seen: incl[b] += 1; seen.add(b)
    k = next((i for i, f in enumerate(s) if owner(f) == 'AD' and not base(f).startswith('failed')), -1)
    if k >= 0:
        b = base(s[k]); own[b] += 1
        if k == 0: selfc[b] += 1; callee[b]['<self>'] += 1
        else:
            c = s[k - 1]; o = owner(c)
            callee[b][(base(c) if o in ('BEMT/DBEMT', 'FVW', 'IfW/WaveField', 'types(copy/destroy/extrap)') else o)] += 1
    if any(base(f) in ENTRY for f in s if owner(f) == 'AD'):
        nstep += 1; step[owner(s[0]) if s else '?'] += 1
pct = lambda c: 100.0 * c / N if N else 0.0
print(f'samples {N} = {N*dt:.2f} s wall (main thread); inside AD_UpdateStates|AD_CalcOutput: {pct(nstep):.1f}%')
print('\n== inside the AD step, by owner of the innermost frame (% of wall)')
print('   ' + '  '.join(f'{o}:{pct(c):.1f}' for o, c in step.most_common()))
print(f'\n== AeroDyn.f90 routines (% of wall)   incl    own   self   callees in own (top 4)')
names = sorted(set(incl) | set(own), key=lambda b: -incl[b])[:top]
for b in names:
    cs = ', '.join(f'{c}:{pct(v):.2f}' for c, v in callee[b].most_common(4))
    print(f'{b[:44]:44s} {pct(incl[b]):6.2f} {pct(own[b]):6.2f} {pct(selfc[b]):6.2f}   {cs}')
if '--csv' in args:
    lab = args[args.index('--csv') + 1]
    for b in names: print(f'csv,{lab},{b},{pct(incl[b]):.3f},{pct(own[b]):.3f},{pct(selfc[b]):.3f}')
