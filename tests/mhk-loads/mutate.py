#!/usr/bin/env python3
"""Mutation checks of unit mhk-loads' L0 (criteria: L0 sensitivity). Works on a COPY of src/ and tests/mhk-loads
(never the repo). Each mutation: patch the copy, rebuild l0_mhk in every build tree given, run it (fixed cases +
OFK_L0_CASES random cases, default 100), restore.
  mutate.py <copy root (has src/ and tests/mhk-loads/)> <build dir> [<build dir 2> ...] [-- indices]
  (build dirs configured with -S <copy>/tests/mhk-loads -DOFK_ROOT=<copy> -DOPENFAST_SOURCE=<repo>/deps/openfast)"""
import os, re, subprocess, sys
args = sys.argv[1:]
only = args[args.index('--') + 1:] if '--' in args else []
args = args[:args.index('--')] if '--' in args else args
root, builds = args[0], args[1:]
K = os.path.join(root, 'src/modules/kokkos/src/mhk-loads')
BODY, ENTRY = os.path.join(K, 'mhk_loads_body.hpp'), os.path.join(K, 'mhk_loads.cpp')
COMMON = os.path.join(K, 'mhk_loads_common.hpp')
SHIM = os.path.join(root, 'tests/mhk-loads/mhk_shim_l0.f90')
PROBE = os.path.join(root, 'src/modules/kokkos/src/common/ofk_matmul_t_fma.inc')
HUBMSG = "'The hub cannot go beneath the seabed or pierce the free surface', ErrStat, ErrMsg, 'RotCalcBuoyantLoads' )\n      if ( ErrStat >= AbortErrLev ) return"
M = [  # name, file, old, new
 ('kinds: MSL2SWL not subtracted from z (:2774)', BODY, '- static_cast<double>(msl));', '- 0.0);'),
 ('kinds #7: Position + TranslationDisp summed in ReKi', BODY,
  'out[2] = static_cast<R>((static_cast<double>(pos[3 * j + 2]) + disp[3 * j + 2])',
  'out[2] = static_cast<R>((static_cast<double>(pos[3 * j + 2] + static_cast<R>(disp[3 * j + 2])))'),
 ('order: vec_mat (matmul(v,O)) from the first product, not +0', BODY,
  'double s = 0.0;\n    s = s + static_cast<double>(v[0]) * O[0 + 3 * i];', 'double s = static_cast<double>(v[0]) * O[0 + 3 * i];'),
 ('kinds #7: vec_mat in ReKi', BODY, 's = s + static_cast<double>(v[1]) * O[1 + 3 * i];',
  's = s + static_cast<double>(v[1] * static_cast<R>(O[1 + 3 * i]));'),
 ('libgfortran: transposed matmul never fused', BODY, '    if (fma == 1) {', '    if (false) {'),
 ('libgfortran: transposed matmul always fused (equivalent on Intel: probe 1)', BODY, '    if (fma == 1) {', '    if (true) {'),
 ('order: mat_vec (matmul(O,a)) k order reversed', BODY,
  's = s + O[i + 0] * static_cast<double>(a[0]);', 's = s + O[i + 6] * static_cast<double>(a[2]);\n    s = s + O[i + 0] * static_cast<double>(a[0]);\n    s = s - O[i + 6] * static_cast<double>(a[2]);'),
 ('order: forceAx 0.5*(..)*DL regrouped (:2790)', BODY, '(R(0.5) * (z * T + Rr * ci)) * DL', 'R(0.5) * ((z * T + Rr * ci) * DL)'),
 ('order: T**4 as T**3*T', BODY, 'T4 = T2 * T2', 'T4 = T3 * T'),
 ('order: moment sum terms 1 and 2 swapped (:2793)', BODY, '(DL3 * T4) / R(4) + (DL3 * T2) / R(4)', '(DL3 * T2) / R(4) + (DL3 * T4) / R(4)'),
 ('order: M0 - fRad*(Ax*DL) (:2798)', BODY, 'M0 - (fRad * Ax) * DL', 'M0 - fRad * (Ax * DL)'),
 ('split: (1 - Ax) replaced by Ax (:2810)', BODY, 'const R oneMinus = R(1) - Ax;', 'const R oneMinus = Ax;'),
 ('end cap: root moment(2) sign (:2819)', BODY, 'M[0] = m0; M[1] = -m1; M[2] = R(0);', 'M[0] = m0; M[1] = m1; M[2] = R(0);'),
 ('end cap: root of element 1 not saved, added instead (:2821)', BODY, '  if (j == 0) {\n    for (int i = 0; i < 3; ++i) {\n      e.rootF[i] = F[i];',
  '  if (j == 0 && false) {\n    for (int i = 0; i < 3; ++i) {\n      e.rootF[i] = F[i];'),
 ('moment transfer: node j uses the j+1 offset (:2842)', BODY, 'e.mB[0] = (e.mB[0] + gA[1] * e.fB[2])', 'e.mB[0] = (e.mB[0] + gB[1] * e.fB[2])'),
 ('tower: fixed-bottom clamp dropped (:2900)', BODY, 'if (j == 0 && b.mhk == 1 && tp[2] < -b.c.wd)', 'if (false)'),
 ('tower: clamp also for floating (:2900)', BODY, 'if (j == 0 && b.mhk == 1 && tp[2] < -b.c.wd)', 'if (j == 0 && tp[2] < -b.c.wd)'),
 ('tower: top end cap from element 1 (:2934)', BODY, 'if (j == b.n - 2 && top) {', 'if (j == 0 && top) {'),
 ('sums: serial blade node overwritten, not accumulated from +0 (:2850)', BODY,
  'ptF[3 * j + i] = ptF[3 * j + i] + e.fB[i];', 'ptF[3 * j + i] = e.fB[i];'),
 ('device: node j misses element j-1 (blade)', BODY, '  if (j >= 1) {\n    blade_elem(b, j - 1, e);', '  if (j >= 2) {\n    blade_elem(b, j - 1, e);'),
 ('am: alphaBBTemp(3) from +0 (:3142)', BODY, 'const R al3 = static_cast<R>((O[2 + 0]', 'const R al3 = static_cast<R>((0.0 + O[2 + 0]'),
 ('am: BlFItmp(2) with BlIN (:3135)', BODY, 'loc[0] = a.cIN[j] * t[0]; loc[1] = a.cIT[j] * t[1];', 'loc[0] = a.cIN[j] * t[0]; loc[1] = a.cIN[j] * t[1];'),
 ('am: y + (FI + FA) (:3161)', BODY, 'yF[3 * j + i] = (yF[3 * j + i] + gI[i]) + gA[i];\n    yM[3 * j + i]', 'yF[3 * j + i] = yF[3 * j + i] + (gI[i] + gA[i]);\n    yM[3 * j + i]'),
 ('am tower: TwrFItmp with TwrAT (:3174)', BODY, 'loc[0] = a.cIT[j] * t[0]; loc[1] = a.cIT[j] * t[1];', 'loc[0] = a.cAT[j] * t[0]; loc[1] = a.cAT[j] * t[1];'),
 ('am: alphaBBTemp(3) from row 2 (:3142)', BODY, 'const R al3 = static_cast<R>((O[2 + 0]', 'const R al3 = static_cast<R>((O[1 + 0]'),
 ('hub: moment(2) sign (:3001)', BODY, '  F[0] = R(0); F[1] = R(0); F[2] = (c.rho * c.g) * vol;\n  M[0] = cb[1] * F[2]; M[1] = -(cb[0] * F[2]); M[2] = R(0);\n  for (int k',
  '  F[0] = R(0); F[1] = R(0); F[2] = (c.rho * c.g) * vol;\n  M[0] = cb[1] * F[2]; M[1] = (cb[0] * F[2]); M[2] = R(0);\n  for (int k'),
 ('hub: (M + rootM) + mov re-associated (:3017)', BODY, 'M[i] = (M[i] + rM[i]) + mm[i];', 'M[i] = M[i] + (rM[i] + mm[i]);'),
 ('nacelle: tower top force not added (:3065)', BODY, 'fm[i] = F[i] + tF[i];', 'fm[i] = F[i];'),
 ('nacelle: moving vector reversed (:3059)', BODY, 'mv[i] = tP[i] - np[i];', 'mv[i] = np[i] - tP[i];'),
 ('check: blade seabed <= -> < (:2765)', COMMON, '(z >= top || z <= bot)', '(z >= top || z < bot)'),
 ('check: tower seabed < -> <= (:2887)', COMMON, '(z >= top || z < bot)', '(z >= top || z <= bot)'),
 ('check: tower node 1 skipped for floating too (:2883)', COMMON, 'if (rule == 2 && j == 0 && mhk == 1) continue;', 'if (rule == 2 && j == 0 && mhk >= 1) continue;'),
 ('hub: VolHub == 0 still checked and computed (:2979)', ENTRY, '  if (vol == R(0)) {  // :2979-2981', '  if (false) {  // :2979-2981'),
 ('store: ADD and SET swapped', ENTRY, '  if (op == OFK_MHK_ADD) {\n    for', '  if (op == OFK_MHK_SET) {\n    for'),
 ('tower: top not zeroed by the kernel (the shim zeroes it)', ENTRY, '  for (int i = 0; i < 9; ++i) top[i] = R(0);', ''),
 ('device: y not staged up (am blade)', ENTRY, '  R* dyF = const_cast<R*>(st.up(static_cast<const R*>(yF), n3));\n  R* dyM', '  R* dyF = st.out<R>(n3);\n  R* dyM'),
 ('shim: no return on an error left by the previous Transfer (:2767)', SHIM, 'if ( p%NumBlNds > 0 .and. ErrStat >= AbortErrLev ) then', 'if ( .false. ) then'),
 ('shim: pre-existing error path without node 1 check', SHIM, 'u%BladeMotion(k)%TranslationDisp, c) /= 0 ) &', 'u%BladeMotion(k)%TranslationDisp, c) /= 0 .and. .false. ) &'),
 ('shim #9: tower ADD/SET by TwrAero inverted (:2964)', SHIM, 'merge(OFK_MHK_ADD, OFK_MHK_SET, p%TwrAero /= TwrAero_None)', 'merge(OFK_MHK_SET, OFK_MHK_ADD, p%TwrAero /= TwrAero_None)'),
 ('shim #9: hub SET -> ADD (:3026)', SHIM, 'OFK_MHK_STORE( OFK_MHK_SET, 1_c_int, fm(1:3)', 'OFK_MHK_STORE( OFK_MHK_ADD, 1_c_int, fm(1:3)'),
 ('shim #9: nacelle ADD -> SET (:3075)', SHIM, 'OFK_MHK_STORE( OFK_MHK_ADD, 1_c_int, fm(1:3)', 'OFK_MHK_STORE( OFK_MHK_SET, 1_c_int, fm(1:3)'),
 ('shim #9: blade buoyancy ADD -> SET (:2871)', SHIM, 'OFK_MHK_STORE( OFK_MHK_ADD, int(p%NumBlNds, c_int)', 'OFK_MHK_STORE( OFK_MHK_SET, int(p%NumBlNds, c_int)'),
 ('shim: hub returns only on its own failure (:2986)', SHIM, HUBMSG, HUBMSG.replace('if ( ErrStat >= AbortErrLev ) return', 'if ( rc > 0 ) return')),
 ('shim: NacFi from the buoyancy, not from y (:3079)', SHIM, 'm%NacFi = y%NacelleLoad%Force(:,1)', 'm%NacFi = fm(1:3)'),
 ('shim: matmul probe forced 0', SHIM, 'tfma = ofk_matmul_t_fma()', 'tfma = 0_c_int'),
 ('shim #9: added mass op SET (kernel rejects: fatal)', SHIM, 'OFK_MHK_AM_BLADE( OFK_MHK_ADD', 'OFK_MHK_AM_BLADE( OFK_MHK_SET'),
 ('shim: every blade root into column 1', SHIM, 'm%BladeBuoyLoadPoint(k)%Moment, root(:,k) )', 'm%BladeBuoyLoadPoint(k)%Moment, root(:,1) )'),
 ('shim: matmul probe forced 2 (AMD form)', SHIM, 'tfma = ofk_matmul_t_fma()', 'tfma = 2_c_int'),
 ('shim: matmul probe forced 1 (equivalent on Intel: probe 1)', SHIM, 'tfma = ofk_matmul_t_fma()', 'tfma = 1_c_int'),
 ('AMD mode 2 computed as plain (equivalent: every S6 vector has a literal 0 term)', BODY, '    } else if (fma == 2) {', '    } else if (false) {'),
 ('probe: mode 2 never reported (AMD: plain; equivalent for S6)', PROBE, 'ofk_matmul_t_fma = merge(2_c_int, 0_c_int,', 'ofk_matmul_t_fma = merge(0_c_int, 0_c_int,'),
 ('kernel: libFma 2 rejected (-2)', ENTRY, 'n < 0 || libFma < 0 || libFma > 2) return -2;  // the pin always ADDS into y%BladeLoad', 'n < 0 || libFma < 0 || libFma > 1) return -2;  // the pin always ADDS into y%BladeLoad'),
]
env0 = dict(os.environ, OMP_PROC_BIND='false', OFK_L0_CASES=os.environ.get('OFK_L0_CASES', '100'))
def run(build):
    b = subprocess.run(['cmake', '--build', build, '-j', '4', '--target', 'l0_mhk'], capture_output=True, text=True)
    if b.returncode:
        return 'BUILD FAILED: ' + b.stdout[-400:]
    r = subprocess.run([os.path.join(build, 'l0_mhk')], capture_output=True, text=True, env=env0)
    out = r.stdout + r.stderr
    s = re.search(r'l0_mhk: (PASS|FAIL)', out)
    c = re.search(r'l0_mhk: cases (\d+), failed (\d+), differing values (\d+)', out)
    names = sorted({re.sub(r'_\d+$', '', m) for m in re.findall(r'^case (\S+):', out, re.M)})
    return (f"{s.group(1) if s else 'CRASH rc=' + str(r.returncode)}" + (f" failed {c.group(2)}/{c.group(1)}, values {c.group(3)}" if c else '')
            + f" | caught by: {', '.join(names[:8])}{' ...' if len(names) > 8 else ''}")
for i, (name, f, old, new) in enumerate(M):
    if only and str(i) not in only: continue
    src = open(f).read()
    assert src.count(old) == 1, (i, name, src.count(old))
    open(f, 'w').write(src.replace(old, new))
    try:
        for bd in builds:
            v = run(bd)
            tag = 'BUILDFAIL' if v.startswith('BUILD FAILED') else ('MISSED ' if v.startswith('PASS') else 'CAUGHT ')
            print(f'MUTATION {i:2d} {tag} [{os.path.basename(bd)}] {name}\n    {v}', flush=True)
    finally:
        open(f, 'w').write(src)
for bd in builds:
    subprocess.run(['cmake', '--build', bd, '-j', '4', '--target', 'l0_mhk'], capture_output=True)
