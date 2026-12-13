#!/usr/bin/env python3
"""Mutation checks of the unit-5 S1 second item (OLAF wake slices): each skip widened by one slice or one point, or its
predicate weakened. Works on a COPY of the repo (src/ and tools/ copied, deps/ linked), never on the repo. Each mutation:
patch the copy, rebuild aerodyn_driver (incrementally, one build dir), run l0_adw.sh on the listed cases, restore.
  mutate2.py <copy root> <build dir> <work dir> [mutation indices, default all]
Verdict lines: MUT <name>: CAUGHT (<failing cases>) | MISSED | BUILD FAILED."""
import os, shutil, subprocess, sys
root, build, work = sys.argv[1:4]
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
AD = 'src/modules/aerodyn/src/AeroDyn.f90'
M = [  # name, old, new, cases
 ('(b) LL slice of u(i>=2) one point short',
  "      call slice(1, iLL_end)\n      call slice(gs(nG+1), size(o%WakeLocationPoints,2))",
  "      call slice(1, iLL_end-1)\n      call slice(gs(nG+1), size(o%WakeLocationPoints,2))", 'olaf olafgrid quad'),
 ('(b) panel slice of u(i>=2) starts one point late',
  "      call slice(gs(nG+1), size(o%WakeLocationPoints,2))", "      call slice(gs(nG+1)+1, size(o%WakeLocationPoints,2))", 'olafsrc'),
 ('(b) applied to u(1) too',
  "if (ofkWS .and. i > 1) then", "if (ofkWS) then", 'olaf quad'),
 ('(a) wind on a read grid one point short',
  "if (ofk_adw_grid_read(p, m, iGrid, t)) call slice(gs(iGrid), gs(iGrid+1)-1)",
  "if (ofk_adw_grid_read(p, m, iGrid, t)) call slice(gs(iGrid), gs(iGrid+1)-2)", 'olafgrid olafgedge olafgend'),
 ('(a) last grid never evaluated (one slice)',
  "      do iGrid = 1, nG\n         if (ofk_adw_grid_read(p, m, iGrid, t)) call slice",
  "      do iGrid = 1, nG-1\n         if (ofk_adw_grid_read(p, m, iGrid, t)) call slice", 'olafgrid olafgedge olafgend'),
 ('(a) V_wind copy on a read grid one point short',
  "m%FVW_u(1)%V_wind(:, gs(iGrid):gs(iGrid+1)-1) = m%Inflow(1)%InflowWakeVel(:, gs(iGrid):gs(iGrid+1)-1)",
  "m%FVW_u(1)%V_wind(:, gs(iGrid):gs(iGrid+1)-2) = m%Inflow(1)%InflowWakeVel(:, gs(iGrid):gs(iGrid+1)-2)", 'olafgrid olafgedge olafgend'),
 ('(a) no tower influence on the read grids',
  "   if (.not. p%FVW%TwrShadowOnWake) return\n   do iR", "   return\n   do iR", 'olafgrid olafgedge olafgend'),
 ('(a) read window: the t term dropped (only (iStep+1) DTaero)',
  "ofk_adw_grid_read = ofk_ww_gridLive(p%FVW, m%FVW, iGrid, t) .or. &", "ofk_adw_grid_read = .false. .or. &",
  'olafgrid olafgedge olafgend'),
 ('(a) read window: the (iStep+1) DTaero term dropped (only t)',
  "                       ofk_ww_gridLive(p%FVW, m%FVW, iGrid, real(m%FVW%iStep+1, DbKi)*p%FVW%DTaero)",
  "                       .false.", 'olafgrid olafgedge olafgend'),
]
os.makedirs(work, exist_ok=True)
for t in ('src', 'tools'):
    shutil.rmtree(os.path.join(root, t), ignore_errors=True); shutil.copytree(os.path.join(repo, t), os.path.join(root, t))
if not os.path.exists(os.path.join(root, 'deps')): os.symlink(os.path.join(repo, 'deps'), os.path.join(root, 'deps'))
os.makedirs(os.path.join(root, 'tests'), exist_ok=True)
sel = [int(x) for x in sys.argv[4:]] or range(len(M))
for k, (name, old, new, cases) in enumerate(M):
    if k not in sel: continue
    p = os.path.join(root, AD); orig = open(os.path.join(repo, AD)).read()
    assert orig.count(old) == 1, name
    open(p, 'w').write(orig.replace(old, new))
    b = subprocess.run(['bash', os.path.join(root, 'tools/openfast-build.sh'), 'omp', build],
                       env=dict(os.environ, OFK_TARGETS='aerodyn_driver', OFK_JOBS='12'), capture_output=True, text=True)
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    r = subprocess.run(['bash', os.path.join(repo, 'tests/ad-wind/l0_adw.sh'), build, os.path.join(work, f'm{k}')] + cases.split(),
                       capture_output=True, text=True, env=dict(os.environ, OFK_NP='8'))
    fails = [l.split()[2].rstrip(':') for l in r.stdout.splitlines() if ': FAIL' in l]
    print(f"MUT {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED'}", flush=True)
