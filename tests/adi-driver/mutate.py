#!/usr/bin/env python3
"""Mutation checks of unit adi-driver S1: adi.cpp (or a shim) broken once per mutation. Works on a COPY of the worktree
(src/, tools/, tests/adi-driver, tests/wake-wind copied; deps/ linked), never on the worktree itself. Each mutation:
patch the copy, rebuild aerodyn_driver and libaerodyn_inflow_c_binding.so, run l0_adi.sh on the listed cases, restore.
  mutate.py <copy root> <build dir> <work dir> [mutation indices, default all]      (--check: only verify the patterns)
Verdict lines: MUT <k> <name>: CAUGHT (<failing cases>) | MISSED (<cases>) | BUILD FAILED.
Expected equivalent (not listed): the myNaN fills of IW_WriteOutput/HHVel (both are overwritten before any reader sees
them in every r-test path), Eye() on the tower-base orientation (TwrPtMesh%RefOrientation is the identity in the driver).
"""
import os, shutil, subprocess, sys
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
A = 'src/modules/kokkos/src/adi-driver/adi.cpp'
F = 'src/modules/aerodyn/src/AeroDyn_Inflow.f90'
M = [  # name, file, old, new, cases
 ('CalcOutput: AD channel k read as k+1 at k=1', A, "W(IW_NumOuts + k) = yr(k);", "W(IW_NumOuts + k) = yr(k == 1 ? 2 : k);", 'bem py5mw'),
 ('CalcOutput: last IfW channel not copied', A, "for (int i = 1; i <= IW_NumOuts; ++i) W(i) = IWW(i);",
  "for (int i = 1; i < IW_NumOuts; ++i) W(i) = IWW(i);", 'turb py5mw pyb1n2 pymhk'),
 ('CalcOutput: InflowWind_CalcOutput skipped', A, "if (IW.CompInflow() == 1) {", "if (IW.CompInflow() == 2) {", 'turb py5mw pyb1n2 pymhk'),
 ('CalcOutput: HHVel of rotor 1 for every rotor', A, "auto hub = RotInflow(iWT).InflowOnHub();", "auto hub = RotInflow(1).InflowOnHub();", 'multi quad'),
 ('CalcOutput: HHVel not stored', A, "    if (p.storeHHVel()) {\n      auto H", "    if (false) {\n      auto H", 'bem multi pyhh'),
 ('CalcOutput: PLExp not copied', A, "  y.PLExp() = IW.PLExp();\n", "\n", 'bem multi combined'),
 ('UpdateStates: u(1) copied for every time', A, "ofk_adi_cb_AD_CopyInput(uh[it], uAD[it],", "ofk_adi_cb_AD_CopyInput(uh[0], uAD[it],", 'bem dbemt olaf py5mw'),
 ('UpdateStates: AD_UpdateStates at utimes(1)', A, "ofk_adi_cb_AD_UpdateStates(t, n, store,", "ofk_adi_cb_AD_UpdateStates(utimes[0], n, store,", 'dbemt olaf b1n2 pyb1n2'),
 ('Init: storeHHVel not set', A, "    P.storeHHVel() = II.storeHHVel();\n", "\n", 'bem multi pyhh'),
 ('Init: MHK not set', A, "    P.MHK() = IAD.MHK();\n", "\n", 'mhkfix mhkflt'),
 ('Init: WtrDpth not set', A, "    P.WtrDpth() = IAD.WtrDpth();\n", "\n", 'mhkfix'),
 ('Init: FlowField of case 0 from InitInp', A, "    case 0:  // steady wind - data stored as a flowfield dataset\n      ofk_adi_cb_link_FlowField(InitInp, InitOut_IW, 0);",
  "    case 0:  // steady wind - data stored as a flowfield dataset\n      ofk_adi_cb_link_FlowField(InitInp, InitOut_IW, 1);", 'bem'),
 ('Init: AD channel headers not concatenated', A, "  if (nRotOut >= 1) {\n    ofk_adi_cb_concat_AD", "  if (nRotOut > 1) {\n    ofk_adi_cb_concat_AD", 'bem py5mw'),
 ('Init: NumOuts without the blade-node channels', A, "P.NumOuts() = r1.NumOuts() + r1.BldNd_TotNumOuts() + ofk_adi_cb_IW_NumOuts(m);",
  "P.NumOuts() = r1.NumOuts() + ofk_adi_cb_IW_NumOuts(m);", 'bem dbemt olaf b1n2 py5mw pyb1n2'),
 ('Init: VTK surfaces not set', A, "  if (P.wrVTK() > 0) {", "  if (P.wrVTK() > 5) {", 'vtk pyhh'),
 ('Init: concat of IfW headers skipped', A, "  ofk_adi_cb_concat_IW(InitOut, InitOut_IW, e2.s(), e2.b());\n  e2.take();",
  "  e2.stat = 0;", 'turb py5mw pyb1n2'),
 ('ReInit: AD_ReInit skipped', A, "  ofk_adi_cb_AD_ReInit(p, x, xd, z, o, m, interval, e2.s(), e2.b());\n  e2.take();", "  e2.stat = 0;", 'combined'),
 ('End: AD_End skipped', A, "  pass([&](char* b) { ofk_adi_cb_AD_End(", "  if (false) pass([&](char* b) { ofk_adi_cb_AD_End(", 'bem olaf py5mw'),
 ('MeshMap: 10 % limit doubled', A, "> twrHeight * c.tenPct)", "> twrHeight * c.tenPct * 2)", 'twr10'),
 ('MeshMap: message lengths swapped', A, "\"m), and the distance from tower base to nacelle (\" + num2lstr(twrHeight)",
  "\"m), and the distance from tower base to nacelle (\" + num2lstr(twrHeightAD)", 'twr10'),
 ('MeshMap: tower-order check inverted', A, "          if (twrHeightAD < 0)\n", "          if (twrHeightAD > 0)\n", 'bem twrneg'),
 ('MeshMap: zBar without WtrDpth (fixed bottom)', A, "zBar = (P(3, i) + p.WtrDpth()) / twrHeight;", "zBar = P(3, i) / twrHeight;", 'mhkfix'),
 ('MeshMap: floating DeltaP sign', A, "? Pbase[k] - Ptop[k] : Ptop[k] - Pbase[k];", "? Ptop[k] - Pbase[k] : Ptop[k] - Pbase[k];", 'mhkflt'),
 ('MeshMap: twrHeightAD of floating not abs', A, "          twrHeightAD = std::abs(twrHeightAD);\n", "\n", 'mhkflt'),
 ('MeshMap: tower RefOrientation not copied', A, "            for (int a = 1; a <= 3; ++a) RO(a, b, i) = TwrRO(a, b, 1);", "            for (int a = 1; a <= 3; ++a) {}",
  'bem gs mhkfix mhkflt twr9'),
 ('MeshMap: twr height from P(3,1)', A, "        twrHeightAD = P(3, nN);  // NOTE", "        twrHeightAD = P(3, 1);  // NOTE", 'bem twr9 twr10'),
 ('Set_Inputs: tower motion not transferred', A, "      if (ur.TowerMotion().Nnodes() > 0) {", "      if (ur.TowerMotion().Nnodes() < 0) {", 'bem twr9 gs'),
 ('Set_Inputs: blade-root map 1 for every blade', A, "if (transfer(0, BRM.handle(iB), uBRM.handle(iB), R.handle(iB))) return;",
  "if (transfer(0, BRM.handle(iB), uBRM.handle(iB), R.handle(1))) return;", 'bem'),
 ('Set_Inputs: rotor 1 for every turbine', A, "    auto ur = rotors(iWT);\n    // Hub 2 Hub AD", "    auto ur = rotors(1);\n    // Hub 2 Hub AD", 'multi quad'),
 ('Set_Inputs: hub transfer skipped', A, "    if (transfer(0, y_ED.HubPtMotion_handle(), ur.HubMotion_handle(), y_ED.ED_P_2_AD_P_H_handle())) return;\n",
  "\n", 'bem'),
 ('shim End: only u(1) destroyed (size(u) -> 1)', F, "      call ofk_adi_End(ofkUh, size(u), ", "      call ofk_adi_End(ofkUh, 1, ", 'bem combined'),
 ('shim UpdateStates: one input time', F, "      call ofk_adi_UpdateStates(t, n, ofkUh, size(u), utimes, size(utimes), ",
  "      call ofk_adi_UpdateStates(t, n, ofkUh, size(u), utimes, 1, ", 'bem dbemt py5mw'),
]
check = '--check' in sys.argv
for k, (name, f, old, new, cases) in enumerate(M):
    n = open(os.path.join(repo, f)).read().count(old)
    assert n == 1, (k, name, n)
if check:
    print(len(M), 'mutations, every pattern found once'); sys.exit(0)
root, build, work = sys.argv[1:4]
os.makedirs(work, exist_ok=True)
for t in ('src', 'tools', 'tests/adi-driver', 'tests/wake-wind'):
    shutil.rmtree(os.path.join(root, t), ignore_errors=True)
    shutil.copytree(os.path.join(repo, t), os.path.join(root, t), copy_function=shutil.copy)
os.makedirs(os.path.join(root, 'deps'), exist_ok=True)
if not os.path.exists(os.path.join(root, 'deps/openfast')): os.symlink(os.path.realpath(os.path.join(repo, 'deps/openfast')), os.path.join(root, 'deps/openfast'))
sel = [int(x) for x in sys.argv[4:]] or range(len(M))
env = dict(os.environ, OFK_TARGETS='aerodyn_driver aerodyn_inflow_c_binding', OFK_JOBS=os.environ.get('OFK_JOBS', '8'))
def build_it():
    return subprocess.run(['bash', os.path.join(root, 'tools/openfast-build.sh'), 'omp', build], env=env, capture_output=True, text=True)
def l0(wd, cases):
    return subprocess.run(['bash', os.path.join(repo, 'tests/adi-driver/l0_adi.sh'), build, wd] + cases.split(),
                          capture_output=True, text=True, env=dict(os.environ, OFK_NP='4'))
if build_it().returncode: sys.exit('baseline build of the copy FAILED: ' + build + '.build.log')
for k, (name, f, old, new, cases) in enumerate(M):
    if k not in sel: continue
    p = os.path.join(root, f); orig = open(os.path.join(repo, f)).read()
    open(p, 'w').write(orig.replace(old, new))
    b = build_it()
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {k} {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    r = l0(os.path.join(work, f'm{k}'), cases)
    fails = [l.split()[2].rstrip(':') for l in r.stdout.splitlines() if l.startswith('L0 adi') and ': FAIL' in l]
    shutil.rmtree(os.path.join(work, f'm{k}'), ignore_errors=True)
    print(f"MUT {k} {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED (' + cases + ')'}", flush=True)
if build_it().returncode: sys.exit('restore build FAILED')
r = l0(os.path.join(work, 'restored'), 'bem combined py5mw')
print('RESTORED:', 'PASS' if r.returncode == 0 else 'FAIL', flush=True)
