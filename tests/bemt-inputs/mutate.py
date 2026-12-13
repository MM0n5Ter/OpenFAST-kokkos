#!/usr/bin/env python3
"""Unit bemt-inputs: L0 sensitivity by mutation. Never touches the repo's src/ or tests/: copies
src/ and tests/bemt-inputs/ into <root> (a scratch copy), applies one mutation at a time there, rebuilds
the test tree <build> from the copy and runs l0_bi (fixed cases + 150 random, fast-fma gated bitwise).
A mutation is CAUGHT if l0_bi fails (or crashes); a build failure is reported as such, not as caught.
  mutate.py <repo> <root> <build> <Kokkos_ROOT> [sp|dp] [first-index] [only: i,j,..]"""
import os, shutil, subprocess, sys
repo, root, build, kroot = sys.argv[1:5]
sp = len(sys.argv) > 5 and sys.argv[5] == 'sp'
first = int(sys.argv[6]) if len(sys.argv) > 6 else 0
only = [int(x) for x in sys.argv[7].split(',')] if len(sys.argv) > 7 else None
B = 'src/modules/kokkos/src/bemt-inputs/bemt_inputs_body.hpp'
D = 'src/modules/kokkos/src/bemt-inputs/bemt_inputs.cpp'
S = 'tests/bemt-inputs/bi_shim_l0.f90'
M = [  # (file, old, new, note)
 (B, 'return std::fabs(a - b) <= fraction * tol_of(a);', 'return std::fabs(a - b) <= R(2) * fraction * tol_of(a);', 'EqualRealNos tol x2'),
 (B, 'return std::fabs(a - b) <= fraction * tol_of(a);', 'return std::fabs(a - b) < fraction * tol_of(a);', 'EqualRealNos <= -> <'),
 (B, 'double s = 0.0;\n      s = s + A[i] * B[3 * j];', 'double s = A[i] * B[3 * j];', 'matmul from first product (sign of 0)'),
 (B, 'double s = 0.0;\n      s = s + A[i] * B[j];', 'double s = A[i] * B[j];', 'matmul_nt from first product'),
 (B, 'double s = 0.0;  // from +0', 'double s = -0.0;  // from +0', 'fma gemm from -0'),
 (B, 'cy = std::copysign(std::fabs(cy), M[0] / cz);', 'cy = std::copysign(std::fabs(cy), -M[1] / sz);', 'EulerExtract cz branch'),
 (B, 'cy = std::copysign(std::fabs(cy), -M[1] / sz);', 'cy = std::fabs(cy);', 'EulerExtract sign dropped (sz branch)'),
 (B, 'th[0] = std::atan2(M[7], M[4]);', 'th[0] = std::atan2(-M[5], M[4]);', 'EulerExtract gimbal branch'),
 (B, 'M[3] = cx * sz + sx * sy * cz;', 'M[3] = cx * sz + sx * (sy * cz);', 'EulerConstruct re-associated'),
 (B, 'euler_extract(o, th);\n  th[2] = 0.0;', 'euler_extract(o, th);', 'NSPT keeps pitch'),
 (B, 'if (cant) cant[j] = static_cast<R>(th[1]);', 'if (cant) cant[j] = static_cast<R>(th[0]);', 'NSPT cant <- theta(1)'),
 (B, 'matmul33(o, hub, onp);', 'matmul33(hub, o, onp);', 'NSPT product order'),
 (B, 'H[c] = static_cast<double>(hubPos[c]) + hubDisp[c];', 'H[c] = static_cast<double>(static_cast<R>(hubPos[c] + hubDisp[c]));', 'Rel2Hub hub rounded to ReKi'),
 (B, 'y[0] = z[1] * xhat[2] - z[2] * xhat[1];', 'y[0] = z[2] * xhat[1] - z[1] * xhat[2];', 'Rel2Hub cross order (component 1)'),
 (B, 'for (int c = 0; c < 3; ++c) z[c] = p[c] / n;', 'for (int c = 0; c < 3; ++c) z[c] = p[c] * (1.0 / n);', 'Rel2Hub reciprocal'),
 (B, 'a[c] = static_cast<R>(static_cast<double>(pos[3 * j + c]) + disp[3 * j + c]);', 'a[c] = pos[3 * j + c] + static_cast<R>(disp[3 * j + c]);', 'sector r_A rounded per term'),
 (B, 'P[3 * i + c] = ((nc * er[c] + ns * et[c]) + para[c]) + rH[c];', 'P[3 * i + c] = (nc * er[c] + ns * et[c]) + (para[c] + rH[c]);', 'sector point re-associated'),
 (B, 'if (eqr(n, R(0))) {', 'if (n == R(0)) {', 'sector degenerate test exact'),
 (B, 'for (int q = 0; q < nPer; ++q) s = s + V[3 * q + c] * w;\n      avg[3 * i + c] = s;', 'for (int q = 0; q < nPer; ++q) s = s + V[3 * q + c];\n      avg[3 * i + c] = s * w;', 'sector weight after the sum'),
 (B, 'matmul33_nt(bo + 9 * j, oa + 9 * j, o);', 'matmul33(bo + 9 * j, oa + 9 * j, o);', 'LL without transpose'),
 (B, 'toe[j] = static_cast<R>(th[0]);\n    cant[j] = static_cast<R>(th[1]);\n    tw[j] = -th[2];', 'toe[j] = static_cast<R>(th[1]);\n    cant[j] = static_cast<R>(th[0]);\n    tw[j] = -th[2];', 'TTC toe/cant swapped'),
 (B, 'gemm_nt(gm, root + 9 * k, hub, o);', 'gemm_nt(gm, hub, root + 9 * k, o);', 'pitch product order'),
 (D, 'const int gm = strict ? static_cast<int>(gemm_blas) : fast_gemm();', 'const int gm = strict ? static_cast<int>(gemm_plain) : fast_gemm();', 'strict without BLAS'),
 (D, 'if (b.sp.size() < np || b.ra.size() < nn) {', 'if (b.sp.empty()) {', 'buffers never grow'),
 (S, 'm%AllOuts( BPitch(  k) ) = -theta(3)*R2D', 'm%AllOuts( BPitch(  k) ) = real(-theta(3), ReKi)*R2D', 'shim pitch rounded before R2D'),
 (S, '   if (ok) ok = any(p_AD%FlowField%FieldType == [Uniform_FieldType, Grid3D_FieldType, Grid4D_FieldType])', '   if (ok) ok = .true.', 'shim batches External field'),
 (S, '   if (errStat2 /= ErrID_None) return   ! any status', '   if (errStat2 >= AbortErrLev) return   ! any status', 'shim ignores wind warnings'),
 (S, 'dpsi = (p_AD%SA_PsiFwd-p_AD%SA_PsiBwd)/(p_AD%SA_nPerSec-1)', 'dpsi = (p_AD%SA_PsiFwd-p_AD%SA_PsiBwd)/(p_AD%SA_nPerSec)', 'shim dpsi'),
 (S, '   if (p%TwrPotent /= TwrPotent_none .or. p%TwrShadow /= TwrShadow_none) then\n      call TwrInflArray( p, u, RotInflow, m, rA, avg',
     '   if (p%TwrPotent /= TwrPotent_none) then\n      call TwrInflArray( p, u, RotInflow, m, rA, avg', 'shim tower only with TwrPotent'),
 (S, 'present(twist) .and. present(toe) .and. present(cant)', 'present(twist)', 'shim NSPT optional test'),
 (D, '*sp = b.sp.data(); *sv = b.sv.data(); *ra = b.ra.data(); *av = b.av.data();', '*sp = b.sp.data(); *sv = b.sv.data(); *ra = b.ra.data(); *av = b.ra.data();', 'scratch: avg aliases rA'),
 (D, 'if (b.sp.size() < np || b.ra.size() < nn) {', 'if (b.sp.size() < np) {', 'scratch: node buffers grow only with the point buffers'),
 (D, 'long long ofk_bi_stats(const void*, int rk) { return rk == 4 ? scratch<float>().nAlloc : scratch<double>().nAlloc; }', 'long long ofk_bi_stats(const void*, int rk) { return 1; }', 'P6 counter constant'),
 (S, '.and. .not. (p%MHK /= MHK_None .and. p_AD%CompSeaSt)', '', 'shim batches the WaveField (MHK + SeaState) branch'),
 (S, 'x_hat_disk, orientationAnnulus, elemPosRelToHub_save, &\n                          elemPosRotorProj_save) == 0) return', 'x_hat_disk, orientationAnnulus, elemPosRotorProj_save, &\n                          elemPosRelToHub_save) == 0) return', 'shim Rel2Hub position outputs swapped (system mutation 7)'),
 (S, 'm%AllOuts( BPitch(  k) ) = -theta(3)*R2D', 'm%AllOuts( BPitch(  k) ) = -theta(1)*R2D', 'shim pitch from theta(1) (system mutation 9)'),
 # ---- K3 (DiskAvgValues) and K4 (SetInputsForBEMT): from 36
 (B, 'for (int k = 0; k < nB; ++k)\n    for (int j = 0; j < nN; ++j)\n      for (int c = 0; c < 3; ++c) {\n        advd[c]', 'for (int j = 0; j < nN; ++j)\n    for (int k = 0; k < nB; ++k)\n      for (int c = 0; c < 3; ++c) {\n        advd[c]', 'K3 disk sums j outer (audit #4)'),
 (B, 'for (int c = 0; c < 3; ++c) advd[c] = advd[c] / n;', 'for (int c = 0; c < 3; ++c) advd[c] = advd[c] * (R(1) / n);', 'K3 reciprocal of n'),
 (B, 'for (int c = 0; c < 3; ++c) ve[c] = ve[c] / n;', '', 'K3 elastic velocity not averaged'),
 (B, 'for (int c = 0; c < 3; ++c) xh[c] = hub[3 * c];', 'for (int c = 0; c < 3; ++c) xh[c] = hub[c];', 'K3 x_hat_disk = column 1'),
 (B, 'tmp[c] = static_cast<R>(static_cast<double>(*vdx) * xh[c] - static_cast<double>(vda[c]));', 'tmp[c] = *vdx * static_cast<R>(xh[c]) - vda[c];', 'K3 tmp in ReKi (kinds)'),
 (B, 'const R sy = static_cast<R>(-1.0 * dotd(zr, yh));', 'const R sy = static_cast<R>(dotd(zr, yh));', 'K3 azimuth sign'),
 (B, 'if (eqr(sy, R(0)) && eqr(s, R(0))) az[k] = 0.0;', 'if (eqr(sy, R(0)) || eqr(s, R(0))) az[k] = 0.0;', 'K3 azimuth zero test or'),
 (B, '  if (!yh) return;\n  R tmp[3];', '  return;\n  R tmp[3];', 'K3 optional outputs never written'),
 (B, '*vdx = static_cast<R>(dotd(vda, xh));', '*vdx = static_cast<R>(dot3(vda, xh));', 'K3 V_dot_x summed in ReKi (kinds)'),
 (B, '*a.yaw = std::copysign(yaw, sk[2]);', '*a.yaw = (sk[2] < R(0)) ? -yaw : yaw;', 'K4 SIGN(yaw, -0)'),
 (B, '*a.tilt = std::copysign(tilt, sk[1]);', '*a.tilt = std::copysign(tilt, sk[2]);', 'K4 tilt sign component'),
 (B, 'R yaw = eqr(den, R(0)) ? R(0) : std::acos(clamp1(dot3(tD, tW) / den));', 'R yaw = eqr(den, R(0)) ? R(0) : std::acos(dot3(tD, tW) / den);', 'K4 yaw without clamp'),
 (B, 'const R sgn = (std::fabs(S[1]) > std::fabs(S[2]))', 'const R sgn = (std::fabs(S[1]) >= std::fabs(S[2]))', 'K4 chi0 sign test >='),
 (B, 'if (a.bemMod != 1) chi0', 'if (a.bemMod != 2) chi0', 'K4 BEMMod_2D value'),
 (B, 'for (int c = 0; c < 3; ++c) t[r + 3 * c] = o[c + 3 * r];', 'for (int c = 0; c < 3; ++c) t[r + 3 * c] = o[r + 3 * c];', 'K4 polar psi_s without transpose'),
 (B, 'a.psi_s[k] = static_cast<R>(-th[0]);', 'a.psi_s[k] = static_cast<R>(th[0]);', 'K4 polar psi_s sign'),
 (B, 'if (mag <= static_cast<double>(R(0.01))) {', 'if (mag <= 0.01) {', 'K4 threshold literal kind'),
 (B, 'if (mag <= static_cast<double>(R(0.01))) {', 'if (mag < static_cast<double>(R(0.01))) {', 'K4 threshold <= -> <'),
 (B, '*a.psiSkewOffset = static_cast<R>(-th[0] + static_cast<double>(a.piBy2));', '*a.psiSkewOffset = static_cast<R>(-th[0]) + a.piBy2;', 'K4 psiSkewOffset sum in ReKi (kinds)'),
 (B, 't[3] = t[7] * t[2] - t[8] * t[1];', 't[3] = t[8] * t[1] - t[7] * t[2];', 'K4 y_vec component 1 sign'),
 (B, 'else a.drdz[j + nN * k] = static_cast<R>(std::sqrt(dot3(dr, dr)) / static_cast<double>(dn));', 'else a.drdz[j + nN * k] = static_cast<R>(std::sqrt(dot3(dr, dr)) / std::sqrt(dot3(dz, dz)));', 'K4 drdz denominator not rounded to ReKi'),
 (B, 'a.drdz[nN * k] = a.drdz[1 + nN * k];', 'a.drdz[nN * k] = R(0);', 'K4 drdz(1,k)'),
 (B, 'if (eqr(dn, R(0))) a.drdz[j + nN * k] = R(0);', 'if (dn == R(0)) a.drdz[j + nN * k] = R(1);', 'K4 drdz degenerate value'),
 (B, 'const double r1[3] = {A[0], A[3], A[6]}', 'const double r1[3] = {A[0], A[1], A[2]}', 'K4 Vx from a column'),
 (B, 'const double r3[3] = {A[2], A[5], A[8]};\n      a.omega_z', 'const double r3[3] = {A[1], A[4], A[7]};\n      a.omega_z', 'K4 omega_z about y'),
 (B, 'const int nBm = nB < 3 ? nB : 3;', 'const int nBm = nB;', 'K4 TSR without MaxBl'),
 (B, 'if (eqr(*a.vDotX, R(0))) {\n    *a.TSR', 'if (*a.vDotX == R(0)) {\n    *a.TSR', 'K4 TSR test exact'),
 (B, 'else *a.unDisk = static_cast<R>(dotd(a.avgDiskVel, xh));', 'else *a.unDisk = static_cast<R>(dotd(vda, xh));', 'K4 Un_disk polar from V_diskAvg'),
 (B, 'for (int i = 0; i < nN * nB; ++i) { a.toeAngle[i] = R(0); a.cantAngle[i] = R(0); }', 'for (int i = 0; i < nN * nB; ++i) { a.toeAngle[i] = a.toe[i]; a.cantAngle[i] = R(0); }', 'K4 toeAngle = Toe for APM 1/3'),
 (B, 'rel2hub<R>(nN, a.bl[k].pos, a.bl[k].disp, a.hubPos, a.hubDisp, xh, nullptr, rel, proj);', 'rel2hub<R>(nN, a.bl[k].pos, a.bl[k].disp, a.hubPos, a.hubDisp, xh, nullptr, proj, rel);', 'K4 rLocal from elemPosRelToHub'),
 (B, 'const R ratio = *a.vDotX / den;', 'const R ratio = static_cast<R>(dotd(vda, xh)) / den;', 'K4 chi0 ratio recomputed (equivalent?)'),
 (S, 'b%cantAngle, b%Vx, b%Vy, b%Vz, b%xVelCorr, b%omega_z, b%TSR)\n      else', 'b%cantAngle, b%Vx, b%Vy, b%Vz, b%xVelCorr, b%omega_z, b%TSR)\n         rc = rc\n      else', 'shim: no-op (sanity: must be MISSED)'),
 (S, 'u%HubMotion%RotationVel(:,1), m%DisturbedInflow, m%SectAvgInflow,', 'u%HubMotion%RotationVel(:,1), m%DisturbedInflow, m%DisturbedInflow,', 'shim K4 ignores SectAvgInflow'),
 (S, '   call StorePitchAndAzimuth(p, u, m, ErrStat2, ErrMsg2)\n   if (ErrStat2 /= ErrID_None) return', '   ErrStat2 = ErrID_None', 'shim K4 without StorePitchAndAzimuth'),
 (S, '   m%BEMT_u(indx)%UserProp = u%UserProp\n   SetInputsForBEMT_kernel = .true.', '   SetInputsForBEMT_kernel = .true.', 'shim K4 without the UserProp copy'),
 (S, '   if (size(m%BEMT_u(indx)%psi_s) /= nB) return', '', 'shim K4 psi_s size not checked (A-alloc)'),
 (S, 'if (OFK_BI_BLADE(int(k-1, c_int), int(nB, c_int), RotInflow%Blade(k)%InflowVel, u%BladeMotion(k)%TranslationVel, &', 'if (OFK_BI_BLADE(int(k-1, c_int), int(nB, c_int), RotInflow%Blade(k)%InflowVel, u%BladeMotion(1)%TranslationVel, &', 'shim K4 registers blade 1 TranslationVel for every blade'),
 (S, 'if (OFK_BI_BLADE(int(k-1, c_int), int(nB, c_int), RotInflow%Blade(k)%InflowVel, u%BladeMotion(k)%TranslationVel, &', 'if (OFK_BI_BLADE(int(max(k-2,0), c_int), int(nB, c_int), RotInflow%Blade(k)%InflowVel, u%BladeMotion(k)%TranslationVel, &', 'shim K4 blade registered at the wrong index (guarded: falls back)'),
 (S, 'if (OFK_BI_BLADE(int(k-1, c_int), int(p%NumBlades, c_int), RotInflow%Blade(k)%InflowVel, &', 'if (OFK_BI_BLADE(int(k-1, c_int), int(p%NumBlades, c_int), RotInflow%Blade(1)%InflowVel, &', 'shim K3 registers blade 1 inflow for every blade (system mutation 14)'),
]
def run(cmd, log, env=None):
    with open(log, 'a') as f:
        return subprocess.call(cmd, shell=True, stdout=f, stderr=subprocess.STDOUT, env=env)
log = build + '.mut.log'
open(log, 'w').close()
res = []
if os.path.exists(root): shutil.rmtree(root)
# copy without the repo's mtimes (shutil.copy, not copy2): with copy2 a stale mutant object in <build>, newer than
# the repo file, survived into the next run's 'unmutated' baseline
shutil.copytree(os.path.join(repo, 'src'), os.path.join(root, 'src'), copy_function=shutil.copy)
shutil.copytree(os.path.join(repo, 'tests/bemt-inputs'), os.path.join(root, 'tests/bemt-inputs'), copy_function=shutil.copy)
cfg = (f'cmake -S {root}/tests/bemt-inputs -B {build} -DKokkos_ROOT={kroot} -DBLA_VENDOR=OpenBLAS '
       f'-DOPENFAST_SOURCE={repo}/deps/openfast -DOFK_ROOT={root} '
       f'-DOPENFAST_PIN_BUILD={os.path.dirname(os.path.abspath(repo))}/opt/build/openfast-pin' + ('-sp -DOFK_BI_SP=ON' if sp else ''))
assert run(cfg, log) == 0 and run(f'cmake --build {build} -j 4', log) == 0, 'unmutated copy does not build'
env = dict(os.environ, OFK_L0_SEED='2', OFK_L0_CASES='150', OFK_L0_FMA_BITWISE='1', OMP_PROC_BIND='false')
assert run(f'{build}/l0_bi', log, env) == 0, 'unmutated copy fails L0'
for i, (f, old, new, note) in enumerate(M):
    if i < first or (only is not None and i not in only): continue
    p = os.path.join(root, f); orig = open(p).read()
    assert orig.count(old) >= 1, (i, note)
    open(p, 'w').write(orig.replace(old, new, 1))
    try:
        if run(f'cmake --build {build} -j 4', log):
            res.append((i, 'BUILD-FAILED', note)); print(i, 'BUILD-FAILED', note, flush=True); continue
        rc = run(f'timeout 600 {build}/l0_bi', log, env)
        v = 'caught' if rc != 0 else 'MISSED'
        res.append((i, v, note)); print(i, v, note, flush=True)
    finally:
        open(p, 'w').write(orig)
print('summary: %d mutations, %d caught, %d missed, %d build failures' % (
    len(res), sum(r[1] == 'caught' for r in res), sum(r[1] == 'MISSED' for r in res), sum(r[1] == 'BUILD-FAILED' for r in res)))
