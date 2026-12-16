#!/usr/bin/env python3
"""Mutation checks of the unit ad-glue system L0: the C++ glue (ad_glue.cpp) or a shim broken once per mutation. Works on a
COPY of the repo (src/, tools/ and the two test dirs the overlay includes are copied, deps/ linked), never on the repo.
Each mutation: patch the copy, rebuild aerodyn_driver and openfast, run l0_adg.sh on the listed cases, restore.
  mutate.py <copy root> <build dir> <work dir> [mutation indices, default all]      (--check: only verify the patterns)
Not mutated because the pin cannot reach it: the AeroAcoustics block of RotWriteOutputs (p%AA%numOuts is 0 whenever
AA_OutputToSeparateFile, a .true. parameter in AeroAcoustics_IO.f90:15).
Verdict lines: MUT <k> <name>: CAUGHT (<failing cases>) | MISSED | BUILD FAILED. Needs OFK_BASELINE (built 5MW_Baseline) for
glue cases."""
import os, shutil, subprocess, sys
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
G = 'src/modules/kokkos/src/ad-glue/ad_glue.cpp'
AD = 'src/modules/aerodyn/src/AeroDyn.f90'
M = [  # name, file, old, new, cases
 ('RotWriteOutputs: channel index + 1', G, "AllOuts(op.Indx())", "AllOuts(op.Indx() + 1)", 'bem'),
 ('RotWriteOutputs: sign multiplier dropped', G, "static_cast<ReKi>(op.SignM()) * AllOuts", "AllOuts", 'bemneg gluelinout'),
 ('RotWriteOutputs: x_hat_disk from Orientation(:,1,1)', G,
  "{HubO(1, 1, 1), HubO(1, 2, 1), HubO(1, 3, 1)}", "{HubO(1, 1, 1), HubO(2, 1, 1), HubO(3, 1, 1)}", 'bemnodal'),
 ('RotWriteOutputs: R_li of blade 1 for every blade', G,
  "&R_li(R_li.lbound(0), R_li.lbound(1), R_li.lbound(2), k));", "&R_li(R_li.lbound(0), R_li.lbound(1), R_li.lbound(2), 1));",
  'bemnodal'),
 ('RotCalcOutput: nacelle force not zeroed', G,
  "std::fill_n(Force.data(), Force.has_data() ? Force.size() : 0, ReKi(0));", "", 'gluenac gluemhknac'),
 ('RotCalcOutput: BEMT_CalcOutput on BEMT_u(2)', G,
  "ofk_adg_cb_BEMT_CalcOutput(t, m.BEMT_u().handle(indx),", "ofk_adg_cb_BEMT_CalcOutput(t, m.BEMT_u().handle(2),", 'bem dbemt'),
 ('RotCalcOutput: SetInputs fills BEMT_u(2)', G,
  "SetInputs(c, t, p.handle(), p_AD, u.handle(), RotInflow, GSInflow, m.handle(), indx, e2);\n  e.set(e2, RoutineName, c.ErrID_None);\n\n  if (p_AD.Wake_Mod() != c.WakeMod_FVW) {\n    // Call the BEMT",
  "SetInputs(c, t, p.handle(), p_AD, u.handle(), RotInflow, GSInflow, m.handle(), 2, e2);\n  e.set(e2, RoutineName, c.ErrID_None);\n\n  if (p_AD.Wake_Mod() != c.WakeMod_FVW) {\n    // Call the BEMT",
  'bem dbemt'),
 ('RotCalcOutput: added mass skipped', G,
  "  if (p.MHK() != c.MHK_None) {\n    ofk_adg_cb_RotCalcAddedMassInertiaLoads", "  if (false) {\n    ofk_adg_cb_RotCalcAddedMassInertiaLoads",
  'mhkfix mhkflt gluemhk'),
 ('RotCalcOutput: GS loads skipped', G, "if (p.GSAero() != c.GSAero_none) {", "if (false) {", 'gs gsshadow gluequad'),
 ('RotCalcOutput: tower loads skipped', G, "if (p.TwrAero() != c.TwrAero_none) {", "if (false) {", 'bem glue5mw'),
 ('SetInputs: sector average skipped', G, "if (p_AD.SectAvg()) {", "if (false) {", 'gluesect'),
 ('AD_CalcOutput: rotor index 1 in every RotWriteOutputs', G, "                      mh, iR, e2);", "                      mh, 1, e2);",
  'multi quad gluequad'),
 ('AD_CalcOutput: rotor 1 inflow for every rotor', G, "m_rotors(iR), RotInflow.handle(iR)});", "m_rotors(iR), RotInflow.handle(1)});",
  'multi quad'),
 ('AD_CalcOutput: FVW_CalcOutput on FVW_u(2)', G, "ofk_adg_cb_FVW_CalcOutput(t, m.FVW_u().handle(1),", "ofk_adg_cb_FVW_CalcOutput(t, m.FVW_u().handle(2),",
  'olaf quad b1n2'),
 ('AD_CalcOutput: cavitation check skipped', G, "  ofk_adg_cb_RotCavtCrit(uh, ph, mh, e2.s(), e2.b());\n  e2.take();", "  e2.stat = 0;", 'mhkfix mhkflt gluemhk'),
 ('RotCalcConstrStateResidual: allocation test inverted', G,
  "if (!AD::RotConstraintStateType(z_residual).BEMT().phi().allocated()) {", "if (AD::RotConstraintStateType(z_residual).BEMT().phi().allocated()) {",
  'RESID'),
 ('RotCalcConstrStateResidual: residual of z written to z', G,
  "AD::RotConstraintStateType(z_residual).BEMT_handle(), p_AD.handle(), e2.s(),", "z.BEMT_handle(), p_AD.handle(), e2.s(),", 'RESID'),
 ('RotCalcConstrStateResidual: SetInputs skipped', G,
  "  SetInputs(c, Time, p.handle(), p_AD, u, RotInflow, GSInflow, m.handle(), indx, e2);", "  e2.clear();", 'RESID'),
 ('RotCalcContStateDeriv: derivative written to x', G, "dxdt.BEMT_handle(), p_AD.handle(), e2.s(), e2.b());", "x.BEMT_handle(), p_AD.handle(), e2.s(), e2.b());",
  'gluelin aeromap dbemt'),
 ('shim RotCalcOutput: absent NeedWriteOutput read as .false.', AD,
  "      ErrStat2 = -1\n      if (present(NeedWriteOutput)) ErrStat2 = merge(1, 0, NeedWriteOutput)\n      call ofk_adg_RotCalcOutput",
  "      ErrStat2 = 0\n      if (present(NeedWriteOutput)) ErrStat2 = merge(1, 0, NeedWriteOutput)\n      call ofk_adg_RotCalcOutput", 'gluelinout'),
 ('shim AD_CalcOutput: NeedWriteOutput inverted', AD,
  "if (present(NeedWriteOutput)) iR = merge(1, 0, NeedWriteOutput)", "if (present(NeedWriteOutput)) iR = merge(0, 1, NeedWriteOutput)", 'RESID'),
]
check = '--check' in sys.argv
for k, (name, f, old, new, cases) in enumerate(M):
    n = open(os.path.join(repo, f)).read().count(old)
    assert n == 1, (k, name, n)
if check:
    print(len(M), 'mutations, every pattern found once'); sys.exit(0)
root, build, work = sys.argv[1:4]
os.makedirs(work, exist_ok=True)
for t in ('src', 'tools', 'tests/types-views', 'tests/ad-glue'):
    shutil.rmtree(os.path.join(root, t), ignore_errors=True)
    shutil.copytree(os.path.join(repo, t), os.path.join(root, t), copy_function=shutil.copy)
if not os.path.exists(os.path.join(root, 'deps')): os.symlink(os.path.join(repo, 'deps'), os.path.join(root, 'deps'))
sel = [int(x) for x in sys.argv[4:]] or range(len(M))
env = dict(os.environ, OFK_TARGETS='aerodyn_driver openfast ofk_ad_glue_resid_test', OFK_JOBS='6')
def build_it():
    return subprocess.run(['bash', os.path.join(root, 'tools/openfast-build.sh'), 'omp', build], env=env, capture_output=True, text=True)
if build_it().returncode: sys.exit('baseline build of the copy FAILED: ' + build + '.build.log')
for k, (name, f, old, new, cases) in enumerate(M):
    if k not in sel: continue
    p = os.path.join(root, f); orig = open(os.path.join(repo, f)).read()
    open(p, 'w').write(orig.replace(old, new))
    b = build_it()
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {k} {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    if cases == 'RESID':   # AD_CalcConstrStateResidual: no r-test reaches it (resid_test.f90)
        r = subprocess.run(['bash', os.path.join(repo, 'tests/ad-glue/resid.sh'), build, os.path.join(work, f'm{k}')], capture_output=True, text=True)
    else:
        r = subprocess.run(['bash', os.path.join(repo, 'tests/ad-glue/l0_adg.sh'), build, os.path.join(work, f'm{k}')] + cases.split(),
                           capture_output=True, text=True, env=dict(os.environ, OFK_NP='4'))
    fails = [l.split()[2].rstrip(':') for l in r.stdout.splitlines() if l.startswith('L0 adg') and ': FAIL' in l]
    shutil.rmtree(os.path.join(work, f'm{k}'), ignore_errors=True)
    print(f"MUT {k} {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED (' + cases + ')'}", flush=True)
if build_it().returncode: sys.exit('restore build FAILED')
r = subprocess.run(['bash', os.path.join(repo, 'tests/ad-glue/l0_adg.sh'), build, os.path.join(work, 'restored'), 'bem', 'olaf', 'aeromap'],
                   capture_output=True, text=True, env=dict(os.environ, OFK_NP='4'))
print('RESTORED:', 'PASS' if r.returncode == 0 else 'FAIL', flush=True)
