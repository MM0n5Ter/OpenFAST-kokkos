#!/usr/bin/env python3
"""Mutation checks of unit gs-influence's L0 (criteria: L0 sensitivity). Works on a COPY of src/ and of
tests/gs-influence (never the repo: another build may read src/). Each mutation: patch the copy, rebuild l0_gs in
every build tree given, run it, restore.
  mutate.py <copy root (has src/ and tests/gs-influence/)> <build dir> [<build dir 2> ...] [-- indices]
  (build dirs configured with -S <copy>/tests/gs-influence -DOFK_ROOT=<copy> -DOPENFAST_SOURCE=<repo>/deps/openfast)"""
import os, re, subprocess, sys
args = sys.argv[1:]
only = args[args.index('--') + 1:] if '--' in args else []
args = args[:args.index('--')] if '--' in args else args
root, builds = args[0], args[1:]
K = os.path.join(root, 'src/modules/kokkos/src/gs-influence')
BODY, ENTRY = os.path.join(K, 'gs_influence_body.hpp'), os.path.join(K, 'gs_influence.cpp')
SHIM = os.path.join(root, 'tests/gs-influence/gs_shim_l0.f90')
STRIKE_OLD = ('            m%GSClrnc(j,k) = clr(i)\n            if (i == iStrike) then   ! getLocalGSProps (:6877-6882), then GSInfl\'s fatal error (:6682)\n'
              '               call WrScr( NewLine//NewLine//"** WARNING: Generalized support structure strike. **  This warning will not be repeated though the condition may persist."//NewLine//NewLine )\n'
              '               call SetErrStat(ErrID_Fatal, "Generalized support structure strike.", ErrStat, ErrMsg, RoutineName )\n'
              '               return\n            end if\n            m%DisturbedInflow(:,j,k) = infl(:,i)\n')
M = [  # name, file, old, new
 ('guard: element search first -> last minimum (:6995)', BODY, 'if (dist < min_dist) {', 'if (dist <= min_dist) {'),
 ('guard: node search first -> last minimum (:7108)', BODY, 'if (dist < min_d) {', 'if (dist <= min_d) {'),
 ('order: r_GSBlade of the nearest element, not the last on-element one (:6992)', BODY,
  '      for (int c = 0; c < 3; ++c) r[c] = (b[c] - ep2 * p1[c]) - ep * p2[c];\n      const R dist = dot3(r, r);',
  '      R rr[3];\n      for (int c = 0; c < 3; ++c) rr[c] = (b[c] - ep2 * p1[c]) - ep * p2[c];\n      const R dist = dot3(rr, rr);\n      if (dist < min_dist) for (int c = 0; c < 3; ++c) r[c] = rr[c];'),
 ('guard: node snap in ReKi instead of SiKi (:6973)', BODY,
  'const float es = static_cast<float>(ep);  // REAL(elem_position, SiKi)\n      if (equal_real_nos(es, 1.0f)) {\n        on = true;\n        ep = R(1);\n      } else if (equal_real_nos(es, 0.0f)) {',
  'const R es = ep;\n      if (equal_real_nos(es, R(1))) {\n        on = true;\n        ep = R(1);\n      } else if (equal_real_nos(es, R(0))) {'),
 ('guard: node snap at 1 dropped (:6974)', BODY, 'if (equal_real_nos(es, 1.0f)) {', 'if (false) {'),
 ('guard: EqualRealNos tolerance x2', BODY, 'return Kokkos::fabs(a - b) <= fraction * tol_of(a);', 'return Kokkos::fabs(a - b) <= R(2) * fraction * tol_of(a);'),
 ('guard: EqualRealNos(den, 0) -> den == 0 (:7012, :7151)', BODY, 'if (!equal_real_nos(den, R(0))) {', 'if (!(den == R(0))) {'),
 ('order: Bak offset not removed (:6787)', BODY, '      xbar = xbar - g.c01;\n', '\n'),
 ('guard: far field > 20 D -> >= (:6890)', BODY, 'if (clr > R(20) * D) {', 'if (clr >= R(20) * D) {'),
 ('guard: near field <= 0.01 D -> < (:6893)', BODY, '} else if (clr <= c001_of(R(0)) * D) {', '} else if (clr < c001_of(R(0)) * D) {'),
 ('guard: Powles |y| < denom -> <= (:6802)', BODY, 'if (Kokkos::fabs(ybar) < denom) {', 'if (Kokkos::fabs(ybar) <= denom) {'),
 ('guard: Eames x > 0 dropped (:6807)', BODY,
  '  } else if (g.shadow == 2) {  // GSShadow_Eames\n    if (xbar > R(0) && Kokkos::fabs(zbar) < R(1)) {',
  '  } else if (g.shadow == 2) {  // GSShadow_Eames\n    if (Kokkos::fabs(zbar) < R(1)) {'),
 ('guard: max(u, -0.5) keeps NaN (:6816)', BODY, 'uS = (uS > R(-0.5)) ? uS : R(-0.5);', 'uS = (uS < R(-0.5)) ? R(-0.5) : uS;'),
 ('order: |v|^6 weight as x*x*x instead of pow(x, 3.0) (:6698)', BODY, 'Kokkos::pow(dot3(gp, gp), R(3))',
  '(dot3(gp, gp) * dot3(gp, gp) * dot3(gp, gp))'),
 ('guard: min(GSClrnc, c) operand order (NaN) (:6685)', BODY, 'gc = (gc < c) ? gc : c;', 'gc = (c < gc) ? c : gc;'),
 ('strike: clearance of the striking member included in GSClrnc (:6683 returns before :6685)', BODY,
  '      clrOut = gc;\n      return 1;', '      clrOut = (gc < c) ? gc : c;\n      return 1;'),
 ('strike: clearance <= 0 -> < 0 (:6878)', BODY, 'if (c <= R(0)) {', 'if (c < R(0)) {'),
 ('order: v_result added only when nonzero (:6732)', BODY,
  '  for (int k = 0; k < 3; ++k) inflow[k] = inflow[k] + vr[k];',
  '  if (vr[0] != R(0) || vr[1] != R(0) || vr[2] != R(0))\n    for (int k = 0; k < 3; ++k) inflow[k] = inflow[k] + vr[k];'),
 ('blend: exponent p = 4 instead of 6 (GSBlendExp)', BODY, 'Kokkos::pow(dot3(gp, gp), R(3))', 'Kokkos::pow(dot3(gp, gp), R(2))'),
 ('order: RSS sqrt(s)*(v/|v|) instead of (sqrt(s)*v)/|v| (:6724)', BODY, 'vr[k] + (rs * ss[k]) / nrm', 'vr[k] + rs * (ss[k] / nrm)'),
 ('NearestPoint: diameter R instead of 2R (:7129)', BODY, 'D = R(2) * g.Rm[o + jm - 1];', 'D = g.Rm[o + jm - 1];'),
 ('NearestPoint: axis from the ReKi node table, not the double sum (:7144)', BODY,
  '      z[c] = static_cast<R>((static_cast<double>(g.Pos[3 * nB + c]) + g.Disp[3 * nB + c]) -\n                            (static_cast<double>(g.Pos[3 * nA + c]) + g.Disp[3 * nA + c]));',
  '      z[c] = g.P[3 * nB + c] - g.P[3 * nA + c];'),
 ('NearestPoint: r = BNP - (Pos + Disp) (:7127)', BODY,
  '      r[c] = static_cast<R>(static_cast<double>(b[c] - g.Pos[3 * n1 + c]) - g.Disp[3 * n1 + c]);',
  '      r[c] = b[c] - g.P[3 * n1 + c];'),
 ('NearestPoint: axis element (jm-1, jm) for every node but the first (:7137)', BODY, 'if (jm == nE + 1) {', 'if (jm > 1) {'),
 ('Line2: Cd of node 1 at both ends (:7003)', BODY, 'Cd = ep2 * g.Cd[o + e] + ep * g.Cd[o + e + 1];', 'Cd = ep2 * g.Cd[o + e] + ep * g.Cd[o + e];'),
 ('Line2: TI weights swapped (:7004)', BODY, 'TI = ep2 * g.TI[o + e] + ep * g.TI[o + e + 1];', 'TI = ep * g.TI[o + e] + ep2 * g.TI[o + e + 1];'),
 ('load: zero-length element not skipped (:5958)', BODY, 'if (dl == R(0)) continue;', 'if (false) continue;'),
 ('load: scalar product re-associated (:5964)', BODY, '((((g.Cd[o + j] * density) * g.Rm[o + j]) * R(0.5)) * dl) * Vm',
  '(g.Cd[o + j] * density) * (((g.Rm[o + j] * R(0.5)) * dl) * Vm)'),
 ('load: q2 with node j coefficients (:5969)', BODY, 'g.Cd[o + j + 1] * density', 'g.Cd[o + j] * density'),
 ('load: members accumulated in reverse order (shared nodes)', BODY,
  '  for (int m = 0; m < g.nMem; ++m) {\n    const int o = g.off[m];\n    const int nE = g.off[m + 1] - o - 1;\n    for (int j = 0; j < nE; ++j) {',
  '  for (int m = g.nMem - 1; m >= 0; --m) {\n    const int o = g.off[m];\n    const int nE = g.off[m + 1] - o - 1;\n    for (int j = 0; j < nE; ++j) {'),
 ('matmul: v_shad rotated with v_pot\'s first component (:6692)', BODY, 't = t + th1[k] * vs[0];', 't = t + th1[k] * vp[0];'),
 ('order: Powles cos argument PiBy2*(y/denom) (:6803)', BODY, 'Kokkos::cos((g.piBy2 * ybar) / denom)', 'Kokkos::cos(g.piBy2 * (ybar / denom))'),
 ('order: NearestPoint (2/D)*(dot/cos) (:7171)', BODY, '((R(2) / D) * dot3(r, th1)) / cosTaper', '(R(2) / D) * (dot3(r, th1) / cosTaper)'),
 ('dispatch: last strike reported instead of the first', ENTRY, '      *first = i + 1;\n      break;', '      *first = i + 1;'),
 ('handle: content check ignores R (A7)', ENTRY, 'same = !std::memcmp(h.Rm.data(), Rm, br) && ', 'same = '),
 ('handle: device tables not re-sent after a refresh (A7, device path)', ENTRY, '    h.devStale = true;\n    h.st.nRefresh++;', '    h.st.nRefresh++;'),
 ('shim: DisturbedInflow of the strike node written before the strike test', SHIM, STRIKE_OLD,
  STRIKE_OLD.replace('            m%DisturbedInflow(:,j,k) = infl(:,i)\n', '').replace('            if (i == iStrike)', '            m%DisturbedInflow(:,j,k) = infl(:,i)\n            if (i == iStrike)')),
 ('shim: GSClrnc of the strike node not written', SHIM, STRIKE_OLD,
  STRIKE_OLD.replace('            m%GSClrnc(j,k) = clr(i)\n', '').replace('            m%DisturbedInflow(:,j,k) = infl(:,i)\n', '            m%GSClrnc(j,k) = clr(i)\n            m%DisturbedInflow(:,j,k) = infl(:,i)\n')),
 ('shim: no CheckGSInfl', SHIM, '   call CheckGSInfl( p_GS, u, ErrStat2, ErrMsg2 )\n      call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName )\n      if (ErrStat >= AbortErrLev) return\n', ''),
 ('shim: CheckGSInfl before the none/none return', SHIM,
  '   if (p%GSPotent == GSPotent_none .and. p%GSShadow == GSShadow_none) return\n   call CheckGSInfl( p_GS, u, ErrStat2, ErrMsg2 )\n      call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName )\n      if (ErrStat >= AbortErrLev) return\n',
  '   call CheckGSInfl( p_GS, u, ErrStat2, ErrMsg2 )\n      call SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName )\n      if (ErrStat >= AbortErrLev) return\n   if (p%GSPotent == GSPotent_none .and. p%GSShadow == GSShadow_none) return\n'),
 ('shim: GSLoad moment not zeroed (:5947)', SHIM, '   y%GSLoad%moment = 0.0_ReKi\n', ''),
 ('shim: loads zeroed also when GSAero is none (:5944)', SHIM, '   IF (p%GSAero==GSAero_none) RETURN\n   y%GSLoad%Force  = 0.0_ReKi\n',
  '   y%GSLoad%Force  = 0.0_ReKi\n   IF (p%GSAero==GSAero_none) RETURN\n'),
 # 42-45: the serial no-Kokkos path (shim phase, the tower's GPU-host fix)
 ('serial no-Kokkos path: Vr aliases P in the scratch', ENTRY,
  '    R *P = s.data(), *Vr = P + g3;\n    std::vector<int>& fls', '    R *P = s.data(), *Vr = P;\n    std::vector<int>& fls'),
 ('serial no-Kokkos path: last strike reported instead of the first', ENTRY,
  '        *first = i + 1;\n        break;', '        *first = i + 1;'),
 ('serial no-Kokkos path: member radius read from Cd', ENTRY,
  '    g.Rm = Rm;\n    g.Cd = Cd;\n    g.TI = TI;\n    g.P = P;\n    g.Pos = pos;\n    g.Disp = disp;\n    g.Vr = Vr;\n    g.potent',
  '    g.Rm = Cd;\n    g.Cd = Cd;\n    g.TI = TI;\n    g.P = P;\n    g.Pos = pos;\n    g.Disp = disp;\n    g.Vr = Vr;\n    g.potent'),
 ('loads (no-handle path): Cd read from TI', ENTRY, '  g.Cd = Cd;\n  g.TI = TI;\n  g.P = P;', '  g.Cd = TI;\n  g.TI = TI;\n  g.P = P;'),
]
env0 = dict(os.environ, OMP_NUM_THREADS='4', OMP_PROC_BIND='false', OFK_L0_CASES='150')
def run(build):
    b = subprocess.run(['cmake', '--build', build, '-j', '4', '--target', 'l0_gs'], capture_output=True, text=True)
    if b.returncode:
        return 'BUILD FAILED: ' + b.stdout[-400:]
    r = subprocess.run([os.path.join(build, 'l0_gs')], capture_output=True, text=True, env=env0)
    out = r.stdout + r.stderr
    s = re.search(r'l0_gs: (PASS|FAIL)', out)
    c = re.search(r'l0_gs: cases (\d+), failed (\d+), differing values (\d+)', out)
    names = sorted({re.sub(r'(_\d+|_p\ds\d|_s\d|_e\d|_order\d|_rev)$', '', m) for m in re.findall(r'^case (\S+):', out, re.M)})
    h = 'handles FAIL ' if 'pass = F' in out else ''
    return (f"{s.group(1) if s else 'CRASH rc=' + str(r.returncode)}" + (f" failed {c.group(2)}/{c.group(1)}, values {c.group(3)}" if c else '')
            + f" {h}| caught by: {', '.join(names[:8])}{' ...' if len(names) > 8 else ''}")
for i, (name, f, old, new) in enumerate(M):
    if only and str(i) not in only: continue
    src = open(f).read()
    assert src.count(old) == 1, (name, src.count(old))
    open(f, 'w').write(src.replace(old, new))
    try:
        for bd in builds:
            v = run(bd)
            tag = 'BUILDFAIL' if v.startswith('BUILD FAILED') else ('MISSED ' if v.startswith('PASS') else 'CAUGHT ')
            print(f'MUTATION {i:2d} {tag} [{os.path.basename(bd)}] {name}\n    {v}', flush=True)
    finally:
        open(f, 'w').write(src)
for bd in builds:   # leave the trees built from the unmutated copy
    subprocess.run(['cmake', '--build', bd, '-j', '4', '--target', 'l0_gs'], capture_output=True)
