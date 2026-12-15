#!/usr/bin/env python3
"""Mutation checks of the unit-5 S1 (ad-wind) L0: each skip predicate / borrow rule broken once. Works on a COPY of the repo
(src/ and tools/ copied, deps/ linked), never on the repo. Each mutation: patch the copy, rebuild aerodyn_driver and openfast,
run l0_adw.sh on the listed cases, restore.
  mutate.py <copy root> <build dir> <work dir> [mutation indices, default all]
Verdict lines: MUT <name>: CAUGHT (<failing cases>) | MISSED | BUILD FAILED. Needs OFK_BASELINE (built 5MW_Baseline) for glue cases."""
import os, shutil, subprocess, sys
root, build, work = sys.argv[1:4]
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
AD = 'src/modules/aerodyn/src/AeroDyn.f90'
M = [  # name, old, new, cases
 ('W1 predicate: skip u(i>=2) also with FVW',
  "if (ofkADW .and. i > 1 .and. p%Wake_Mod /= WakeMod_FVW) exit", "if (ofkADW .and. i > 1) exit", 'olaf quad'),
 ('W2 pass: skip the i=1 wind pass instead of i=2',
  "if (.not. (ofkADW .and. i == 2)) then", "if (.not. (ofkADW .and. i == 1)) then", 'bem turb gs glueaa'),
 ('W3 refresh: MESH_UPDATECOPY (no Position/RefOrientation) instead of MESH_UPDATEREFERENCE',
  "call AD_CopyInput(uSrc, uDst, MESH_UPDATEREFERENCE, ErrStat, ErrMsg)", "call AD_CopyInput(uSrc, uDst, MESH_UPDATECOPY, ErrStat, ErrMsg)",
  'bem gs mhkfix mhkflt combined dbemt gsshadow multi quad shutdown glue5mw'),
 ('W3 spare slot with FVW: size(u) (live) instead of size(u)+1',
  "if (p%Wake_Mod == WakeMod_FVW) K = nU + 1", "if (p%Wake_Mod == WakeMod_FVW) K = nU", 'olaf quad'),
 ('W3 InflowInterp: borrowed storage not refreshed from m%Inflow(1)',
  "call AD_CopyInflowType( m%Inflow(1), InflowInterp, MESH_UPDATECOPY, errStat2, errMsg2)", "errStat2 = ErrID_None", 'bem turb gs'),
 ('W3 spare slot without FVW: slot 1 (live) instead of 2',
  "   K = 2\n   if (p%Wake_Mod", "   K = 1\n   if (p%Wake_Mod", 'bem turb'),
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
                       env=dict(os.environ, OFK_TARGETS='aerodyn_driver openfast', OFK_JOBS='6'), capture_output=True, text=True)
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    r = subprocess.run(['bash', os.path.join(repo, 'tests/ad-wind/l0_adw.sh'), build, os.path.join(work, f'm{k}')] + cases.split(),
                       capture_output=True, text=True, env=dict(os.environ, OFK_NP='8'))
    fails = [l.split()[2].rstrip(':') for l in r.stdout.splitlines() if ': FAIL' in l]
    print(f"MUT {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED'}", flush=True)
