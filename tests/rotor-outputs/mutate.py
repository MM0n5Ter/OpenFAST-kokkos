#!/usr/bin/env python3
"""Mutation checks of unit rotor-outputs' L0 (criteria: L0 sensitivity). Works on a COPY of src/ and
tests/rotor-outputs (never the repo). Each mutation: patch the copy, rebuild l0_ro in every build tree given, run it
(fixed cases + OFK_L0_CASES random cases, default 100), restore.
  mutate.py <copy root (has src/ and tests/rotor-outputs/)> <build dir> [<build dir 2> ...] [-- indices]
  (build dirs configured with -S <copy>/tests/rotor-outputs -DOFK_ROOT=<copy> -DOPENFAST_SOURCE=<repo>/deps/openfast
   -DOPENFAST_PIN_BUILD=<pin build>)
Make the copy with shutil.copy (fresh mtimes), not copy2 (bemt-inputs lesson: a stale mutant object survives)."""
import os, re, subprocess, sys
args = sys.argv[1:]
only = args[args.index('--') + 1:] if '--' in args else []
args = args[:args.index('--')] if '--' in args else args
root, builds = args[0], args[1:]
K = os.path.join(root, 'src/modules/kokkos/src/rotor-outputs')
BODY, ENTRY = os.path.join(K, 'rotor_outputs_body.hpp'), os.path.join(K, 'rotor_outputs.cpp')
SHIM = os.path.join(root, 'tests/rotor-outputs/ro_shim_l0.f90')
PROBE = os.path.join(root, 'src/modules/kokkos/src/common/ofk_matmul_t_fma.inc')
DOTX = 's = s + V[0] * xT[0];\n    s = s + V[1] * xT[1];\n    s = s + V[2] * xT[2];\n    VL[0] = s;'
M = [  # name, file, old, new
 ('matmul(v,O) from the first product, not +0', BODY,
  'double s = 0.0;\n    s = s + static_cast<double>(v[0]) * O[0 + 3 * i];', 'double s = static_cast<double>(v[0]) * O[0 + 3 * i];'),
 ('kinds #7: matmul(v,O) product in ReKi', BODY, 's = s + static_cast<double>(v[1]) * O[1 + 3 * i];',
  's = s + static_cast<double>(v[1] * static_cast<R>(O[1 + 3 * i]));'),
 ('matmul(v,O) k order 2,1,0', BODY,
  's = s + static_cast<double>(v[0]) * O[0 + 3 * i];\n    s = s + static_cast<double>(v[1]) * O[1 + 3 * i];\n    s = s + static_cast<double>(v[2]) * O[2 + 3 * i];',
  's = s + static_cast<double>(v[2]) * O[2 + 3 * i];\n    s = s + static_cast<double>(v[1]) * O[1 + 3 * i];\n    s = s + static_cast<double>(v[0]) * O[0 + 3 * i];'),
 ('BEMT: Cya as Cd*cos - Cl*sin (argued equivalent: a + (-b) == a - b)', BODY,
  '-(Cl * Kokkos::sin(aoa)) + Cd * Kokkos::cos(aoa)', 'Cd * Kokkos::cos(aoa) - Cl * Kokkos::sin(aoa)'),
 ('BEMT: q = ((0.5*rho)*V)*V', BODY, 'const R q = (R(0.5) * a.rho) * (V * V);\n  const R c = a.chord[j];',
  'const R q = ((R(0.5) * a.rho) * V) * V;\n  const R c = a.chord[j];'),
 ('BEMT: Cm*q*c**2 as ((Cm*q)*c)*c', BODY, 'mA[2] = (Cm * q) * (c * c);', 'mA[2] = ((Cm * q) * c) * c;'),
 ('BEMT: force(2) sign', BODY, 'f[1] = -((a.cy[j] * q) * c);', 'f[1] = ((a.cy[j] * q) * c);'),
 ('BEMT: BEM_Mod branch inverted', BODY, '  if (a.bem2D) {', '  if (!a.bem2D) {'),
 ('BEMT: forceAirfoil(3) = -0', BODY, 'fA[2] = R(0);', 'fA[2] = -R(0);'),
 ('BEMT: m%M from moment(3), not momentAirfoil(3)', BODY, 'a.M[j] = mA[2];', 'a.M[j] = (a.cmz[j] * q) * (c * c);'),
 ('FVW: Cy = Cl*sp + Cd*cp', BODY, 'const R Cy = Cl * sp - Cd * cp;', 'const R Cy = Cl * sp + Cd * cp;'),
 ('FVW #7: MHK sum regrouped (bF + FI) first', BODY,
  'static_cast<R>(((dF[i] + static_cast<double>(a.bF[k])) + static_cast<double>(a.FI[k])) +',
  'static_cast<R>((dF[i] + (static_cast<double>(a.bF[k]) + static_cast<double>(a.FI[k]))) +'),
 ('FVW #7: MHK matmul rounded to ReKi before the sum', BODY, 'static_cast<R>(((dF[i] + static_cast<double>(a.bF[k]))',
  'static_cast<R>(((static_cast<double>(static_cast<R>(dF[i])) + static_cast<double>(a.bF[k]))'),
 ('FVW: MHK branch inverted', BODY, '  if (!a.mhk) {', '  if (a.mhk) {'),
 ('FVW: m%Mx = moment(3)', BODY, 'a.Mx[j] = R(0);', 'a.Mx[j] = m[2];'),
 ('FVW: BN_Cx not written', BODY, 'a.Cx[j] = Cx;', ''),
 ('TWR #7: DOT_PRODUCT with the R8 orientation (SP: xTower not rounded)', BODY, DOTX,
  'VL[0] = static_cast<R>((static_cast<double>(V[0]) * O[0] + static_cast<double>(V[1]) * O[3]) + static_cast<double>(V[2]) * O[6]);'),
 ('TWR: DOT_PRODUCT from the first product, not +0', BODY, 'R s = R(0);  // DOT_PRODUCT from +0\n    s = s + V[0] * xT[0];',
  'R s = V[0] * xT[0];'),
 ('TWR: q regrouped (rho*D)', BODY, '(((R(0.5) * a.cd[j]) * a.rho) * a.diam[j]) * W', '((R(0.5) * a.cd[j]) * (a.rho * a.diam[j])) * W'),
 ('TWR: moment(2) not zeroed', BODY, '  a.yM[3 * j + 1] = R(0);\n', ''),
 ('TWR: xTower from the column, not the row', BODY, 'xT[i] = static_cast<R>(O[0 + 3 * i]);', 'xT[i] = static_cast<R>(O[0 + i]);'),
 ('NAC: MODULO zero result keeps its sign (no copysign(0, p))', BODY, 'if (r == R(0)) r = std::copysign(R(0), twoPi);\n  else if',
  'if (r == R(0)) r = r;\n  else if'),
 ('NAC: MPi2Pi without the > Pi shift', BODY, '  if (r > pi) r = r - twoPi;\n', ''),
 ('NAC: SIGN of force(2) from cos', BODY, 'f[1] = std::copysign(f[1], std::sin(total));', 'f[1] = std::copysign(f[1], std::cos(total));'),
 ('NAC: tilt sign', BODY, 'static_cast<R>(-std::atan2(O[6], O[0]))', 'static_cast<R>(std::atan2(O[6], O[0]))'),
 ('NAC: forceMag regrouped', BODY, '((R(0.5) * rho) * ((h[0] * h[0]) + (h[1] * h[1]))) * areaCd',
  '(R(0.5) * rho) * (((h[0] * h[0]) + (h[1] * h[1])) * areaCd)'),
 ('NAC #7: y + matmul in ReKi', BODY, 'yF[i] = static_cast<R>(static_cast<double>(yF[i]) + dF[i]);', 'yF[i] = yF[i] + static_cast<R>(dF[i]);'),
 ('NAC: libgfortran transposed matmul never fused', BODY, '    if (libFma == 1) {', '    if (false) {'),
 ('NAC: libgfortran transposed matmul always fused (equivalent on Intel: probe 1)', BODY, '    if (libFma == 1) {', '    if (true) {'),
 ('NAC: cross product component 2 sign', BODY, 'm[1] = ac[2] * f[0] - ac[0] * f[2];', 'm[1] = ac[0] * f[2] - ac[2] * f[0];'),
 ('NAC: yaw from O(2,1)', BODY, 'std::atan2(O[3], O[0])', 'std::atan2(O[1], O[0])'),
 ('NAC: NacFi from the drag, not from y', BODY, 'Fi[i] = yF[i];', 'Fi[i] = dragF[i];'),
 ('CAV: EqualRealNos < instead of <=', BODY, 'return std::fabs(a - b) <= fraction * tol_of(a);', 'return std::fabs(a - b) < fraction * tol_of(a);'),
 ('CAV #7: Position + TranslationDisp in ReKi', BODY, 'const double z = std::fabs(static_cast<double>(pos[3 * i + 2]) + disp[3 * i + 2]);',
  'const double z = std::fabs(static_cast<double>(pos[3 * i + 2] + static_cast<R>(disp[3 * i + 2])));'),
 ('CAV #7: denominator in double', BODY, 'const R den = (R(0.5) * rho) * (V * V);', 'const double den = (0.5 * static_cast<double>(rho)) * (static_cast<double>(V) * V);'),
 ('CAV: warning on crit <= sig', BODY, 'if ((crit < s) && !warn[i])', 'if ((crit <= s) && !warn[i])'),
 ('CAV: failing node skipped, no error', BODY, 'if (equal_real(V, R(0))) return i + 1;', 'if (equal_real(V, R(0))) continue;'),
 ('CAV: SigmaCavit = Cpmin', BODY, 'const R s = -cpmin[i];', 'const R s = cpmin[i];'),
 ('CAV: abs() dropped', BODY, 'std::fabs(static_cast<double>(pos[3 * i + 2]) + disp[3 * i + 2])', '(static_cast<double>(pos[3 * i + 2]) + disp[3 * i + 2])'),
 ('device: bemt stages oA for O', ENTRY, 'a.O = a.bem2D ? nullptr : st.up(O, 3 * n3);', 'a.O = a.bem2D ? nullptr : st.up(oA, 3 * n3);'),
 ('device: fvw stages bM for bF', ENTRY, 'a.bF = st.up(bF, n3);', 'a.bF = st.up(bM, n3);'),
 ('shim CAV: WrScr also for warnings set before', SHIM, 'if (iwn(i) /= 0 .and. iw0(i) == 0) then', 'if (iwn(i) /= 0) then'),
 ('shim CAV: no warnings before a failure', SHIM, 'if (rc > 0) nok = rc - 1', 'if (rc > 0) nok = 0'),
 ('shim CAV: FVW Cpmin from BN_Vrel', SHIM, 'rc = OFK_RO_CAVIT(n, m%FVW%W(iW)%BN_Vrel, m%FVW%W(iW)%BN_Cpmin,',
  'rc = OFK_RO_CAVIT(n, m%FVW%W(iW)%BN_Vrel, m%FVW%W(iW)%BN_Vrel,'),
 ('shim CAV: c(3:4) swapped', SHIM, 'p%rotors(iR)%MSL2SWL, p%rotors(iR)%airDens', 'p%rotors(iR)%airDens, p%rotors(iR)%MSL2SWL'),
 ('shim BEMT: BEM_Mod test inverted', SHIM, 'if (p%BEMT%BEM_Mod==BEMMod_2D) bem2D = 1', 'if (p%BEMT%BEM_Mod/=BEMMod_2D) bem2D = 1'),
 ('shim FVW: BN_Cl = Cl_Static', SHIM, 'm%FVW%W(iW)%BN_Cl(j)              = Cl_dyn', 'm%FVW%W(iW)%BN_Cl(j)              = Cl_Static'),
 ('shim FVW: MHK 2 treated as none', SHIM, 'if ( p%rotors(iR)%MHK /= MHK_None ) mhk = 1', 'if ( p%rotors(iR)%MHK == 1 ) mhk = 1'),
 ('shim NAC: Pi and TwoPi swapped (DP)', SHIM, 'c = [p%AirDens, Pi_R8, TwoPi_R8]', 'c = [p%AirDens, TwoPi_R8, Pi_R8]'),
 ('shim NAC: R8 Pi rounded to R4 (SP)', SHIM, 'c = [p%AirDens, Pi_R4, TwoPi_R4]', 'c = [p%AirDens, real(Pi_R8, ReKi), real(TwoPi_R8, ReKi)]'),
 ('shim NAC: matmul probe forced 0', SHIM, 'OFK_RO_NACDRAG(OFK_RO_ADD, ofk_matmul_t_fma(),', 'OFK_RO_NACDRAG(OFK_RO_ADD, 0_c_int,'),
 ('shim TWR: VIV also computed', SHIM, 'IF (p%TwrAero == TwrAero_noVIV .and. p%NumTwrNds > 0) THEN', 'IF (p%TwrAero /= TwrAero_none .and. p%NumTwrNds > 0) THEN'),
 ('shim FVW: AFI ErrStat through SetErrStat (pin overwrites ErrStat)', SHIM,
  'p%AFI(p%FVW%W(iW)%AFindx(j,1)), AFI_interp, ErrStat, ErrMsg )',
  "p%AFI(p%FVW%W(iW)%AFindx(j,1)), AFI_interp, ErrStat2, ErrMsg2 )\n            call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, 'SetOutputsFromFVW')"),
 ('NAC: AMD mode 2 as plain (equivalent on Intel; AMD: job)', BODY, '    } else if (libFma == 2) {', '    } else if (false) {'),
 ('NAC: AMD mode 2 lanes without the +0 start (signed zeros; AMD only)', BODY,
  's = (0.0 + O[0 + 3 * i] * static_cast<double>(v[0])) + (0.0 + O[1 + 3 * i] * static_cast<double>(v[1]));',
  's = O[0 + 3 * i] * static_cast<double>(v[0]) + O[1 + 3 * i] * static_cast<double>(v[1]);'),
 ('shim NAC: probe 2 never reported (AMD: plain)', PROBE, 'ofk_matmul_t_fma = merge(2_c_int, 0_c_int,', 'ofk_matmul_t_fma = merge(0_c_int, 0_c_int,'),
 ('shim NAC: op SET (kernel rejects: fatal)', SHIM, 'OFK_RO_NACDRAG(OFK_RO_ADD,', 'OFK_RO_NACDRAG(OFK_RO_SET,'),
 ('shim NAC: no allocation of NacDragF/M, NacFi/Mi before the kernel (crash on unallocated)', SHIM,
  '   call alloc3(m%NacDragF); call alloc3(m%NacDragM); call alloc3(m%NacFi); call alloc3(m%NacMi)\n', ''),
 ('shim NAC: allocation kept when the size is not 3 (no reallocation)', SHIM, '         if (size(a) /= 3) deallocate(a)\n', ''),
]
env0 = dict(os.environ, OMP_PROC_BIND='false', OFK_L0_CASES=os.environ.get('OFK_L0_CASES', '100'))
def run(build):
    b = subprocess.run(['cmake', '--build', build, '-j', '4', '--target', 'l0_ro'], capture_output=True, text=True)
    if b.returncode:
        return 'BUILD FAILED: ' + b.stdout[-400:]
    r = subprocess.run([os.path.join(build, 'l0_ro')], capture_output=True, text=True, env=env0)
    out = r.stdout + r.stderr
    s = re.search(r'l0_ro: (PASS|FAIL)', out)
    c = re.search(r'l0_ro: cases (\d+), failed (\d+), differing values (\d+)', out)
    names = sorted({re.sub(r'_\d+$', '', m) for m in re.findall(r'^case (\S+) routine', out, re.M)})
    return (f"{s.group(1) if s else 'CRASH rc=' + str(r.returncode)}" + (f" failed {c.group(2)}/{c.group(1)}, values {c.group(3)}" if c else '')
            + f" | caught by: {', '.join(names[:8])}{' ...' if len(names) > 8 else ''}")
for bd in builds:   # baseline (unmutated) first: must PASS
    print(f'BASELINE [{os.path.basename(bd)}] {run(bd)}', flush=True)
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
    subprocess.run(['cmake', '--build', bd, '-j', '4', '--target', 'l0_ro'], capture_output=True)
