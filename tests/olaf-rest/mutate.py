#!/usr/bin/env python3
"""Mutation checks of sub-unit S1 (fvw-step-glue) of unit olaf-rest: the C++ glue (fvw_glue.cpp) or a shim broken once
per mutation, on a COPY of the repo (src/, tools/, tests/types-views, tests/ad-glue copied, deps/ linked), never on the
repo. Each mutation: patch the copy, rebuild aerodyn_driver (and openfast), run l0_fvwg.sh on the listed cases, restore.
  mutate.py <copy root> <build dir> <work dir> [mutation indices, default all]      (--check: only verify the patterns)
Verdict lines: MUT <k> <name>: CAUGHT (<failing cases>) | MISSED | BUILD FAILED.
Not mutated (no observable effect in the pin's input domain, checked by review): the -999999 fill of z_out%Gamma_LL
(Wings_ComputeCirculation overwrites every element), Sigma = 0 before srcPnl_solve (overwritten), the dead
'Invalid time integration method' branch (FVW_IO.f90:191 rejects other IntMethod values), the FakeGroundEffect status
reset (needs an earlier non-fatal error in the same call)."""
import os, shutil, subprocess, sys
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
G = 'src/modules/kokkos/src/olaf-rest/fvw_glue.cpp'
F = 'src/modules/aerodyn/src/FVW.f90'
M = [  # name, file, old, new, cases
 ('re-evaluation every step', G, "if (std::abs(t - m.OldWakeTime()) < 0.25 * DTaero)", "if (std::abs(t - m.OldWakeTime()) < 1.25 * DTaero)", 'bar'),
 ('re-evaluation: no rollback', G, "    rollback();  // Cancel", "    // Cancel", 'gluequad'),
 ('wake step test shifted', G, ">= DTfvw - 0.25 * DTaero", ">= DTfvw + 0.25 * DTaero", 'bar dtfvw'),
 ('wake not extended', G, "    prepare();\n", "\n", 'bar b1n2'),
 ('ShedScale from t, not t+DTaero', G, "((t + DTaero) - m.OldWakeTime()) / DTfvw", "(t - m.OldWakeTime()) / DTfvw", 'bar dtfvw'),
 ('overcycling: interpolation at t', G, "ofk_fvwg_cb_ContStates_Interp(t + DTaero,", "ofk_fvwg_cb_ContStates_Interp(t,", 'dtfvw'),
 ('overcycling: x1 not saved', G, "      ofk_fvwg_cb_CopyContState(x, m.x1_handle());", "", 'dtfvw'),
 ('overcycling: x1 not propagated', G, "ofk_fvwg_cb_PropagateWake(ph, mh, z, m.x1_handle(), e2.s(), e2.b());", "e2.stat = 0;", 'dtfvw'),
 ('RK4 branch skipped', G, "} else if (p.IntMethod() == c.idRK4) {", "} else if (false) {", 'rk4 kiterk4'),
 ('panelling at t+DTaero skipped', G, "ofk_fvwg_cb_ExtrapInterp(u1, nUt, utimes, loc.ui, t + DTaero, e2.s(), e2.b());",
  "ofk_fvwg_cb_ExtrapInterp(u1, nUt, utimes, loc.ui, t, e2.s(), e2.b());", 'bar kite'),
 ('UA inputs at t+DTaero written to slot 1', G, "CalculateInputsForUA(c, 2, FV::FVW_InputType(loc.ui)", "CalculateInputsForUA(c, 1, FV::FVW_InputType(loc.ui)", 'kite'),
 ('UA times', G, "{t, t + DTaero}", "{t, t + 2 * DTaero}", 'kite'),
 ('UA v_ac: sin and cos swapped', G, "v_ac(1) = std::sin(alpha) * U;", "v_ac(1) = std::cos(alpha) * U;", 'kite'),
 ('UA: Vind_LL kept when nNW <= 1', G, "if (m.nNW() <= 1) {", "if (m.nNW() <= 0) {", 'kite'),
 ('UA update: last node skipped', G, "    for (int i = 1; i <= nSpan + 1; ++i) {\n      ofk_fvwg_cb_UA_UpdateStates",
  "    for (int i = 1; i <= nSpan; ++i) {\n      ofk_fvwg_cb_UA_UpdateStates", 'kite'),
 ('DStallOnWake test inverted', G, "if (p.DStallOnWake() &&", "if (!p.DStallOnWake() &&", 'kite dstall'),
 ('dynamic gamma not averaged', G, "(Gamma_dyn + Gamma_dyn_prev) * half;", "Gamma_dyn;", 'dstall'),
 ('source panels: start-up updates', G, "|| iStep < 3)", "|| iStep < 1)", 'srcpnl'),
 ('CalcOutputForAD: Vind row 1 for all rows', G, "= L(L.lbound(0) + r, L.lbound(1) + k);", "= L(L.lbound(0), L.lbound(1) + k);", 'bar'),
 ('CalcOutputForAD: Vind not zeroed without induction', G, "    for (int iW = 1; iW <= nWings; ++iW) zero_rows3(y.W()(iW).Vind());\n", "\n", 'noind'),
 ('CalcOutput: VTK step at first call', G, "m.FirstCall() ? 0 : m.iStep() + 1", "m.iStep() + 1", 'b1n2'),
 ('CalcOutput: notice step', G, "t / p.DTfvw() + 1.0E-6", "t / p.DTfvw() + 1.5", 'b1n2 fwlive'),
 ('CalcOutput: source panel outputs skipped', G, "if (p.SrcPnl().n() > 0) ofk_fvwg_cb_srcPnl_calcOutput", "if (false) ofk_fvwg_cb_srcPnl_calcOutput", 'srcpnl'),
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
env = dict(os.environ, OFK_TARGETS=os.environ.get('OFK_TARGETS', 'aerodyn_driver openfast'), OFK_JOBS=os.environ.get('OFK_JOBS', '6'))
def build_it():
    return subprocess.run(['bash', os.path.join(root, 'tools/openfast-build.sh'), 'omp', build], env=env, capture_output=True, text=True)
if build_it().returncode: sys.exit('baseline build of the copy FAILED: ' + build + '.build.log')
L0 = os.path.join(repo, 'tests/olaf-rest/l0_fvwg.sh')
for k, (name, f, old, new, cases) in enumerate(M):
    if k not in sel: continue
    p = os.path.join(root, f); orig = open(os.path.join(repo, f)).read()
    open(p, 'w').write(orig.replace(old, new))
    b = build_it()
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {k} {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    r = subprocess.run(['bash', L0, build, os.path.join(work, f'm{k}')] + cases.split(), capture_output=True, text=True,
                       env=dict(os.environ, OFK_NP=os.environ.get('OFK_NP', '4')))
    fails = [l.split()[2].rstrip(':') for l in r.stdout.splitlines() if l.startswith('L0 fvwg') and ': FAIL' in l]
    shutil.rmtree(os.path.join(work, f'm{k}'), ignore_errors=True)
    print(f"MUT {k} {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED (' + cases + ')'}", flush=True)
if build_it().returncode: sys.exit('restore build FAILED')
r = subprocess.run(['bash', L0, build, os.path.join(work, 'restored'), 'bar', 'kite'], capture_output=True, text=True,
                   env=dict(os.environ, OFK_NP='4'))
print('RESTORED:', 'PASS' if r.returncode == 0 else 'FAIL', flush=True)
