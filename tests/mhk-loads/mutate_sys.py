#!/usr/bin/env python3
"""System-level shim mutations of unit 5 S6 (mhk-loads) and S5 (rotor-outputs), adapted from
tests/bemt-inputs/mutate_sys.py: each shim rule in the AeroDyn.f90 overlay broken once, on a COPY of the repo (src/ and
tools/ copied, deps/ linked), never on the repo. Each mutation: patch the copy, rebuild aerodyn_driver (+ openfast),
run tests/mhk-loads/sys_mhk_ro.sh (OFK_SYS_FULLPREC=1: text output ES25.16E3) on the listed cases (default vs OFK_MHK=fortran vs OFK_RO=fortran vs all pin paths:
the default differs from all three when the mutant is observable), restore.
  mutate_sys.py <copy root> <build dir> <work dir> [mutation indices, default all]
Verdict lines: MUT <k> <name>: CAUGHT (<failing cases>) | MISSED | BUILD FAILED."""
import os, shutil, subprocess, sys
root, build, work = sys.argv[1:4]
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
AD = 'src/modules/aerodyn/src/AeroDyn.f90'
BLERR = ("'Blades cannot go beneath the seabed or pierce the free surface', ErrStat, ErrMsg, 'RotCalcBuoyantLoads' )\n"
         "         return\n      else if ( rc /= 0 ) then\n         call ofk_fail( 'ofk_mhk_buoy_blade', rc )")
FVW0 = "m%rotors(iR)%orientationAnnulus(:,:,:,k), &\n                    z3, z3, z3, z3, z3,"
M = [  # name, old, new, cases
 ('S6 ADD vs SET: blade buoyancy SET into y%BladeLoad',
  'OFK_MHK_STORE( OFK_MHK_ADD, int(p%NumBlNds, c_int), m%BladeBuoyLoad(k)%Force',
  'OFK_MHK_STORE( OFK_MHK_SET, int(p%NumBlNds, c_int), m%BladeBuoyLoad(k)%Force', 'admhk admhkflt'),
 ('S6 ADD vs SET: tower rule inverted (TwrAero on: SET)',
  'merge(OFK_MHK_ADD, OFK_MHK_SET, p%TwrAero /= TwrAero_None)', 'merge(OFK_MHK_SET, OFK_MHK_ADD, p%TwrAero /= TwrAero_None)', 'admhk mhkfix'),
 ('S6 ADD vs SET: hub ADD into y%HubLoad',
  'OFK_MHK_STORE( OFK_MHK_SET, 1_c_int, fm(1:3), fm(4:6), y%HubLoad%Force', 'OFK_MHK_STORE( OFK_MHK_ADD, 1_c_int, fm(1:3), fm(4:6), y%HubLoad%Force', 'admhk mhkfix'),
 ('S6 ADD vs SET: nacelle SET into y%NacelleLoad (audit #9 order: zeroed, buoyancy, then drag)',
  'OFK_MHK_STORE( OFK_MHK_ADD, 1_c_int, fm(1:3), fm(4:6), y%NacelleLoad%Force', 'OFK_MHK_STORE( OFK_MHK_SET, 1_c_int, fm(1:3), fm(4:6), y%NacelleLoad%Force', 'mhkfix'),
 ('S6 blade index: every blade buoyancy from blade 1 positions',
  'rc = OFK_MHK_BLADE( int(p%NumBlNds, c_int), u%BladeMotion(k)%Position', 'rc = OFK_MHK_BLADE( int(p%NumBlNds, c_int), u%BladeMotion(1)%Position', 'admhk'),
 ('S6 error sequencing: no return after a blade fails the seabed check',
  BLERR, BLERR.replace("RotCalcBuoyantLoads' )\n         return\n", "RotCalcBuoyantLoads' )\n"), 'mhkseabed'),
 ('S6 probe forced 0 in the added mass (Intel: probe 1)', 'tfma = ofk_matmul_t_fma()', 'tfma = 0_c_int', 'admhk mhkfix mhkflt'),
 ('S5 BEM_Mod branch swapped in SetOutputsFromBEMT', 'if (p%BEMT%BEM_Mod==BEMMod_2D) bem2D = 1', 'if (p%BEMT%BEM_Mod/=BEMMod_2D) bem2D = 1', 'admhk mhkpolar mhkfix'),
 ('S5 blade index: SetOutputsFromBEMT reads cl of blade 1 for every blade', 'm%BEMT_y%cl(:,k)', 'm%BEMT_y%cl(:,1)', 'mhkpolar'),
 ('S5 cavitation: the failing node counted as checked (its warning printed before the fatal error)',
  '            if (rc > 0) nok = rc - 1', '            if (rc > 0) nok = rc', 'mhkcav0'),
 ('S5 cavitation: old warnings printed again every step', 'if (iwn(i) /= 0 .and. iw0(i) == 0) then', 'if (iwn(i) /= 0) then', 'mhkcavwarn'),
 ('S5 tower drag: Cd and diameter swapped', 'u%TowerMotion%Orientation, p%TwrCd, p%TwrDiam,', 'u%TowerMotion%Orientation, p%TwrDiam, p%TwrCd,', 'admhk nacdrag mhkfix'),
 ('S5 probe forced 0 in the nacelle drag (Intel: probe 1)', 'OFK_RO_NACDRAG(OFK_RO_ADD, ofk_matmul_t_fma(),', 'OFK_RO_NACDRAG(OFK_RO_ADD, 0_c_int,', 'nacdrag'),
 ('S5 FVW blade index: every wing assembled with blade 1 orientation (MHK none)', FVW0, FVW0.replace('(:,:,:,k)', '(:,:,:,1)'), 'kite quad'),
]
os.makedirs(work, exist_ok=True)
for t in ('src', 'tools'):
    shutil.rmtree(os.path.join(root, t), ignore_errors=True)
    shutil.copytree(os.path.join(repo, t), os.path.join(root, t), copy_function=shutil.copy)
if not os.path.exists(os.path.join(root, 'deps')): os.symlink(os.path.join(repo, 'deps'), os.path.join(root, 'deps'))
sel = [int(x) for x in sys.argv[4:]] or range(len(M))
for k, (name, old, new, cases) in enumerate(M):
    if k not in sel: continue
    p = os.path.join(root, AD); orig = open(os.path.join(repo, AD)).read()
    assert orig.count(old) == 1, (k, name, orig.count(old))
    open(p, 'w').write(orig.replace(old, new))
    b = subprocess.run(['bash', os.path.join(root, 'tools/openfast-build.sh'), 'omp', build],
                       env=dict(os.environ, OFK_TARGETS='aerodyn_driver openfast', OFK_JOBS=os.environ.get('OFK_JOBS', '12')),
                       capture_output=True, text=True)
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {k} {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    r = subprocess.run(['bash', os.path.join(repo, 'tests/mhk-loads/sys_mhk_ro.sh'), build, os.path.join(work, f'm{k}')] + cases.split(),
                       capture_output=True, text=True, env=dict(os.environ, OFK_NP='8', OFK_SYS_FULLPREC='1', OFK_BASELINE=os.environ['OFK_BASELINE']))
    fails = [l.split()[1].rstrip(':') for l in r.stdout.splitlines() if l.startswith('SYS ') and ': FAIL' in l]
    print(f"MUT {k} {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED'}", flush=True)
    open(os.path.join(work, f'm{k}.out'), 'w').write(r.stdout)
