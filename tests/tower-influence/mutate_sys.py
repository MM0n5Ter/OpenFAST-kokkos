#!/usr/bin/env python3
"""System-level shim mutations of unit 5 S2 (tower-influence): each shim rule in the AeroDyn.f90 overlay broken once, on a
COPY of the repo (src/ and tools/ copied, deps/ linked), never on the repo. Each mutation: patch the copy, rebuild
aerodyn_driver, run tests/tower-influence/sys_twr.sh on the listed cases (default vs OFK_TWR=fortran vs all pin paths), restore.
  mutate_sys.py <copy root> <build dir> <work dir> [mutation indices, default all]
Verdict lines: MUT <k> <name>: CAUGHT (<failing cases>) | MISSED | BUILD FAILED."""
import os, shutil, subprocess, sys
root, build, work = sys.argv[1:4]
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
AD = 'src/modules/aerodyn/src/AeroDyn.f90'
WB = "            m%TwrClrnc(j,k) = clr(i)\n            if (clr(i) <= 0.0_ReKi) then"
M = [  # name, old, new, cases
 ('write-back order: DisturbedInflow of the strike node written before the strike test',
  WB, "            m%DisturbedInflow(:,j,k) = infl(:,i)\n" + WB, 'strike'),
 ('write-back order: points written back reversed (nPts+1-i)',
  "            m%DisturbedInflow(:,j,k) = infl(:,i)", "            m%DisturbedInflow(:,j,k) = infl(:,nPts+1-i)", 'combined strike'),
 ('strike node: strike test dropped',
  "            if (clr(i) <= 0.0_ReKi) then", "            if (.false.) then", 'strike'),
 ('strike node: TwrClrnc of the strike node not written (written after the strike test)',
  [(WB, "            if (clr(i) <= 0.0_ReKi) then"),
   ("            m%DisturbedInflow(:,j,k) = infl(:,i)", "            m%TwrClrnc(j,k) = clr(i)\n            m%DisturbedInflow(:,j,k) = infl(:,i)")], None, 'strike clr'),
 ('accumulate vs overwrite: TwrInflArray_ofk zeroes Inflow before the kernel call',
  "      rc = OFK_TWR_INFL(p, u%TowerMotion%NNodes, nElem, en, u%TowerMotion%Position, u%TowerMotion%TranslationDisp, &\n                        u%TowerMotion%Orientation(3,:,:), RotInflow%Tower%InflowVel, u%TowerMotion%TranslationVel, &\n                        p%TwrDiam, p%TwrCd, p%TwrTI, p%TwrPotent, p%TwrShadow, consts, nPts, Positions(1:3,:), &",
  "      Inflow(1:3,1:nPts) = 0.0_ReKi\n      rc = OFK_TWR_INFL(p, u%TowerMotion%NNodes, nElem, en, u%TowerMotion%Position, u%TowerMotion%TranslationDisp, &\n                        u%TowerMotion%Orientation(3,:,:), RotInflow%Tower%InflowVel, u%TowerMotion%TranslationVel, &\n                        p%TwrDiam, p%TwrCd, p%TwrTI, p%TwrPotent, p%TwrShadow, consts, nPts, Positions(1:3,:), &",
  'olaf'),
 ('accumulate vs overwrite: TwrInfl_ofk starts from zero instead of the undisturbed inflow',
  "            infl(:,i) = RotInflow%Blade(k)%InflowVel(:,j)", "            infl(:,i) = 0.0_ReKi", 'combined'),
 ('slice in SetInputsForFVW (4b H3 block): each slice one point short',
  "m%FVW%r_wind(:,a:b), m%FVW_u(tIndx)%V_wind(:,a:b)", "m%FVW%r_wind(:,a:b-1), m%FVW_u(tIndx)%V_wind(:,a:b-1)", 'olaf'),
 ('slice in TwrInflArray_ofk: last point of each section dropped',
  "   nPts = size(Positions,2)\n   if (nPts < 1) return\n   if (u%TowerMotion%NNodes < 1) then",
  "   nPts = size(Positions,2) - 1\n   if (nPts < 1) return\n   if (u%TowerMotion%NNodes < 1) then", 'olaf'),
]
os.makedirs(work, exist_ok=True)
for t in ('src', 'tools'):
    shutil.rmtree(os.path.join(root, t), ignore_errors=True); shutil.copytree(os.path.join(repo, t), os.path.join(root, t))
if not os.path.exists(os.path.join(root, 'deps')): os.symlink(os.path.join(repo, 'deps'), os.path.join(root, 'deps'))
sel = [int(x) for x in sys.argv[4:]] or range(len(M))
for k, (name, old, new, cases) in enumerate(M):
    if k not in sel: continue
    p = os.path.join(root, AD); orig = open(os.path.join(repo, AD)).read()
    mut = orig
    for o, n in (old if isinstance(old, list) else [(old, new)]):
        assert mut.count(o) == 1, (k, name, mut.count(o))
        mut = mut.replace(o, n)
    open(p, 'w').write(mut)
    glue = any(c in ('glue5mw', 'gluemhk', 'sect', 'clr') for c in cases.split())
    b = subprocess.run(['bash', os.path.join(root, 'tools/openfast-build.sh'), 'omp', build],
                       env=dict(os.environ, OFK_TARGETS='aerodyn_driver openfast' if glue else 'aerodyn_driver', OFK_JOBS=os.environ.get('OFK_JOBS', '12')), capture_output=True, text=True)
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {k} {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    r = subprocess.run(['bash', os.path.join(repo, 'tests/tower-influence/sys_twr.sh'), build, os.path.join(work, f'm{k}')] + cases.split(),
                       capture_output=True, text=True, env=dict(os.environ, OFK_NP='4'))
    fails = [l.split()[1].rstrip(':') for l in r.stdout.splitlines() if l.startswith('SYS ') and ': FAIL' in l]
    print(f"MUT {k} {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED'}", flush=True)
    open(os.path.join(work, f'm{k}.out'), 'w').write(r.stdout)
