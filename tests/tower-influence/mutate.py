#!/usr/bin/env python3
"""Mutation checks of unit tower-influence's L0 (criteria: L0 sensitivity). Works on a COPY of src/ and of
tests/tower-influence (never the repo: another build may read src/). Each mutation: patch the copy, rebuild
l0_twr, run it, restore.
  mutate.py <copy root (has src/ and tests/tower-influence/)> <build dir configured with
            -S <copy>/tests/tower-influence -DOFK_ROOT=<copy> -DOPENFAST_SOURCE=<repo>/deps/openfast>"""
import os, re, subprocess, sys
root, build = sys.argv[1], sys.argv[2]
K = os.path.join(root, 'src/modules/kokkos/src/tower-influence')
BODY, ENTRY = os.path.join(K, 'tower_influence_body.hpp'), os.path.join(K, 'tower_influence.cpp')
SHIM = os.path.join(root, 'tests/tower-influence/twr_shim_l0.f90')
M = [  # name, file, old, new
 ('guard: first minimum -> last minimum (element search, :6384)', BODY, 'if (dist < min_dist) {', 'if (dist <= min_dist) {'),
 ('guard: first minimum -> last minimum (node search, :6485)', BODY, 'if (dist < min_d) {', 'if (dist <= min_d) {'),
 ('order: r_TowerBlade of the nearest element instead of the last on-element one (:6381)', BODY,
  '      for (int c = 0; c < 3; ++c) r[c] = (b[c] - ep2 * p1[c]) - ep * p2[c];\n      const R dist = dot3(r, r);',
  '      R rr[3];\n      for (int c = 0; c < 3; ++c) rr[c] = (b[c] - ep2 * p1[c]) - ep * p2[c];\n      const R dist = dot3(rr, rr);\n      if (dist < min_dist) for (int c = 0; c < 3; ++c) r[c] = rr[c];'),
 ('guard: node snap in ReKi instead of SiKi (:6362)', BODY,
  'const float es = static_cast<float>(ep);  // REAL(elem_position, SiKi)\n      if (equal_real_nos(es, 1.0f)) {\n        on = true;\n        ep = R(1);\n      } else if (equal_real_nos(es, 0.0f)) {',
  'const R es = ep;\n      if (equal_real_nos(es, R(1))) {\n        on = true;\n        ep = R(1);\n      } else if (equal_real_nos(es, R(0))) {'),
 ('guard: node snap at 1 dropped (:6363)', BODY, 'if (equal_real_nos(es, 1.0f)) {', 'if (false) {'),
 ('guard: EqualRealNos tolerance x2', BODY, 'return Kokkos::fabs(a - b) <= fraction * tol_of(a);', 'return Kokkos::fabs(a - b) <= R(2) * fraction * tol_of(a);'),
 ('guard: EqualRealNos(den, 0) -> den == 0 (:6401, :6515)', BODY, 'if (!equal_real_nos(den, R(0))) {', 'if (!(den == R(0))) {'),
 ('order: Bak offset not removed (:6184)', BODY, '      xbar = xbar - t.c01;\n', '\n'),
 ('guard: far field > 20 D -> >= 20 D (:6277)', BODY, 'if (clr > R(20) * D) {', 'if (clr >= R(20) * D) {'),
 ('guard: near field <= 0.01 D -> < 0.01 D (:6280)', BODY, '} else if (clr <= c001_of(R(0)) * D) {', '} else if (clr < c001_of(R(0)) * D) {'),
 ('guard: Powles |y| < denom -> <= (:6193)', BODY, 'if (Kokkos::fabs(ybar) < denom) {', 'if (Kokkos::fabs(ybar) <= denom) {'),
 ('guard: shadow needs x > 0 dropped (Eames, :6198)', BODY,
  '  } else if (t.shadow == 2) {  // TwrShadow_Eames\n    if (xbar > R(0) && Kokkos::fabs(zbar) < R(1)) {',
  '  } else if (t.shadow == 2) {  // TwrShadow_Eames\n    if (Kokkos::fabs(zbar) < R(1)) {'),
 ('guard: max(u, -0.5) with NaN -> NaN (:6207)', BODY, 'uS = (uS > R(-0.5)) ? uS : R(-0.5);', 'uS = (uS < R(-0.5)) ? R(-0.5) : uS;'),
 ('guard: option 2b at the top node only (:6526)', BODY, 'if (nm == 1 || nm == t.nT) {', 'if (nm == t.nT) {'),
 ('guard: no node found -> last node instead of node 1 (:6496)', BODY, 'if (nm == 0) nm = 1;', 'if (nm == 0) nm = t.nT;'),
 ('guard: degenerate frame keeps the old axes (:6417, :6549)', BODY, '  for (int c = 0; c < 3; ++c) th1[c] = th2[c] = th3[c] = R(0);\n  W = R(0);', '  W = R(0);'),
 ('order: matmul columns summed 2,1,3', BODY, '      s = s + th1[c] * v[0];\n      s = s + th2[c] * v[1];', '      s = s + th2[c] * v[1];\n      s = s + th1[c] * v[0];'),
 ('order: dot_product starts from the first product, not 0', BODY, '  R s = R(0);\n  s = s + a[0] * b[0];', '  R s = a[0] * b[0];'),
 ('order: Powles cos argument PiBy2*(y/denom)', BODY, 'Kokkos::cos((t.piBy2 * ybar) / denom)', 'Kokkos::cos(t.piBy2 * (ybar / denom))'),
 ('order: node position rounded per term: real(Pos)+real(Disp) (:6345)', BODY,
  'P[k] = static_cast<R>(static_cast<double>(pos[k]) + disp[k]);', 'P[k] = pos[k] + static_cast<R>(disp[k]);'),
 ('order: NearestPoint r = BNP - (Pos + Disp) (:6503)', BODY,
  'r[c] = static_cast<R>(static_cast<double>(b[c] - t.Pos[3 * n1 + c]) - t.Disp[3 * n1 + c]);', 'r[c] = b[c] - t.P[3 * n1 + c];'),
 ('order: skew dot product in ReKi (:3395)', BODY, '    double s = 0.0;\n    s = s + static_cast<double>(a[3 * i]) * x[0];', '    R s = 0;\n    s = s + a[3 * i] * static_cast<R>(x[0]);'),
 ('index: element node 2 read as node 1', BODY, 'const int n1 = t.en[2 * e] - 1, n2 = t.en[2 * e + 1] - 1;', 'const int n1 = t.en[2 * e] - 1, n2 = t.en[2 * e] - 1 + 1;'),
 ('index: Cd interpolated with swapped weights (:6392)', BODY, 'Cd = ep2 * t.Cd[n1] + ep * t.Cd[n2];', 'Cd = ep * t.Cd[n1] + ep2 * t.Cd[n2];'),
 ('index: tower axis from Orientation row 1 (packed row 3, :6510)', SHIM, 'u%TowerMotion%Orientation(3,:,:), RotInflow%Tower%InflowVel, u%TowerMotion%TranslationVel, &\n                        p%TwrDiam, p%TwrCd, p%TwrTI, p%TwrPotent, p%TwrShadow, consts, nPts, pts, infl, clr)',
  'u%TowerMotion%Orientation(1,:,:), RotInflow%Tower%InflowVel, u%TowerMotion%TranslationVel, &\n                        p%TwrDiam, p%TwrCd, p%TwrTI, p%TwrPotent, p%TwrShadow, consts, nPts, pts, infl, clr)'),
 ('accumulate -> overwrite in TwrInflArray (:6134)', BODY, '    inflow[3 * i] = inflow[3 * i] + d[0];', '    inflow[3 * i] = d[0];'),
 ('shim: tower strike on clr < 0 instead of <= 0 (:6264)', SHIM, 'if (clr(i) <= 0.0_ReKi) then', 'if (clr(i) < 0.0_ReKi) then'),
 ('shim: DisturbedInflow written before the strike test (:6067-6072)', SHIM,
  '            m%TwrClrnc(j,k) = clr(i)\n', '            m%TwrClrnc(j,k) = clr(i)\n            m%DisturbedInflow(:,j,k) = infl(:,i)\n'),
 ('shim: CheckTwrInfl not called in TwrInflArray', SHIM,
  "   call CheckTwrInfl( u, ErrStat2, ErrMsg2 ); call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName ); if (ErrStat >= AbortErrLev) return\n   nPts = size(Positions,2)",
  "   nPts = size(Positions,2)"),
 ('handle: content check ignores TwrDiam (A7)', ENTRY, 'same = !std::memcmp(h.D.data(), D, bt) && ', 'same = '),
 ('handle: device tables not re-sent after a refresh (A7, device path)', ENTRY, '  h.devStale = true;\n  h.st.nRefresh++;', '  h.st.nRefresh++;'),
 ('shim: TwrClrnc never written', SHIM, '            m%TwrClrnc(j,k) = clr(i)\n', ''),
 ('shim: TwrClrnc of the strike node not written (written after the strike test)', SHIM,
  '            m%TwrClrnc(j,k) = clr(i)\n            if (clr(i) <= 0.0_ReKi) then   ! getLocalTowerProps (:6263-6269), then TwrInfl\'s fatal error (:6067)\n               call WrScr( NewLine//NewLine//"** WARNING: Tower strike. **  This warning will not be repeated though the condition may persist."//NewLine//NewLine )\n               call SetErrStat(ErrID_Fatal, "Tower strike.", ErrStat, ErrMsg, RoutineName )\n               return\n            end if\n            m%DisturbedInflow(:,j,k) = infl(:,i)\n',
  '            if (clr(i) <= 0.0_ReKi) then   ! getLocalTowerProps (:6263-6269), then TwrInfl\'s fatal error (:6067)\n               call WrScr( NewLine//NewLine//"** WARNING: Tower strike. **  This warning will not be repeated though the condition may persist."//NewLine//NewLine )\n               call SetErrStat(ErrID_Fatal, "Tower strike.", ErrStat, ErrMsg, RoutineName )\n               return\n            end if\n            m%DisturbedInflow(:,j,k) = infl(:,i)\n            m%TwrClrnc(j,k) = clr(i)\n'), ('serial no-Kokkos path: O3 table aliases Vr in the scratch (gpuhost)', ENTRY, '*O3 = Vr + t3;', '*O3 = Vr;'),
 ('serial no-Kokkos path: diameter read from TwrCd (gpuhost)', ENTRY, '    t.D = D;\n', '    t.D = Cd;\n'),
]
env0 = dict(os.environ, OMP_NUM_THREADS='4', OMP_PROC_BIND='false', OFK_L0_CASES='150')
def run():
    b = subprocess.run(['cmake', '--build', build, '-j', '4', '--target', 'l0_twr'], capture_output=True, text=True)
    if b.returncode:
        return 'BUILD FAILED: ' + b.stdout[-600:]
    r = subprocess.run([os.path.join(build, 'l0_twr')], capture_output=True, text=True, env=env0)
    out = r.stdout + r.stderr
    s = re.search(r'l0_twr: (PASS|FAIL)', out)
    c = re.search(r'l0_twr: cases (\d+), failed (\d+), differing values (\d+)', out)
    names = sorted({re.sub(r'(_\d+|_p\ds\d|_s\d|_n\d|_order\d)$', '', m) for m in re.findall(r'^case (\S+):', out, re.M)})
    a = len(re.findall(r'FAIL (A6|A7|P6)', out))
    return (f"{s.group(1) if s else 'CRASH rc=' + str(r.returncode)}" + (f" failed cases {c.group(2)}/{c.group(1)}, values {c.group(3)}" if c else '')
            + f" A6/A7/P6 failures {a} | caught by: {', '.join(names[:8])}{' ...' if len(names) > 8 else ''}")
only = sys.argv[3:]  # optional mutation indices
for i, (name, f, old, new) in enumerate(M):
    if only and str(i) not in only: continue
    src = open(f).read()
    assert src.count(old) == 1, (name, src.count(old))
    open(f, 'w').write(src.replace(old, new))
    try:
        v = run()
        tag = 'BUILDFAIL' if v.startswith('BUILD FAILED') else ('MISSED ' if v.startswith('PASS') else 'CAUGHT ')
        print(f'MUTATION {i:2d} {tag} {name}\n    {v}', flush=True)
    finally:
        open(f, 'w').write(src)
print('UNMUTATED:', run())
