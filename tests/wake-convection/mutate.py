#!/usr/bin/env python3
"""Mutation check of unit wake-convection's L0 (one mutation per guard, range, order and sentinel of K1-K7 and of
the shims). Works on a COPY of src/ and tests/wake-convection (never the repo). Each mutation: patch the copy,
rebuild l0_wc in every build tree given, run it (fixed cases + OFK_L0_CASES random cases, default 150), restore.
  mutate.py <copy root (has src/ and tests/wake-convection/)> <build dir> [<build dir 2> ...] [-- indices]
  (build dirs configured with -S <copy>/tests/wake-convection -DOFK_ROOT=<copy>)
One line per mutation and build: CAUGHT / MISSED / BUILDFAIL; last line: caught/total."""
import os, re, subprocess, sys
args = sys.argv[1:]
only = args[args.index('--') + 1:] if '--' in args else []
args = args[:args.index('--')] if '--' in args else args
root, builds = args[0], args[1:]
K = os.path.join(root, 'src/modules/kokkos/src/wake-convection')
BODY, API = os.path.join(K, 'wake_convection_body.hpp'), os.path.join(K, 'wake_convection.cpp')
FVW, SUBS = os.path.join(root, 'src/modules/aerodyn/src/FVW.f90'), os.path.join(root, 'src/modules/aerodyn/src/FVW_Subs.f90')
M = [  # name, file, old, new, expected ('caught' or 'equivalent')
 ('K1 range: NW free mean window starts one row later (C7)', BODY, 'for (int j = nNWEffEnd; j <= nNWEff + 1; ++j)', 'for (int j = nNWEffEnd + 1; j <= nNWEff + 1; ++j)'),
 ('K1 constant: nNWFreeAvg 20 -> 21 (C7)', BODY, 'constexpr int nNWFreeAvg = 20;', 'constexpr int nNWFreeAvg = 21;'),
 ('K1 order: NW free mean, span loop descending (C7)', BODY,
  'for (int j = nNWEffEnd; j <= nNWEff + 1; ++j)\n          for (int k = 1; k <= static_cast<int>(w.VindNW.v.extent(1)); ++k) {',
  'for (int j = nNWEffEnd; j <= nNWEff + 1; ++j)\n          for (int k = static_cast<int>(w.VindNW.v.extent(1)); k >= 1; --k) {'),
 ('K1 order: NW mean divided as a product with 1/nP', BODY, 'VmeanNW[c] = VmeanNW[c] / static_cast<ReKi>(nP);', 'VmeanNW[c] = VmeanNW[c] * (ReKi(1) / static_cast<ReKi>(nP));'),
 ('K1 order: UiScale regrouped (C5)', BODY, '(a * static_cast<ReKi>(j) + b * kS - cc * kE) / den', '(a * static_cast<ReKi>(j) + (b * kS - cc * kE)) / den'),
 ('K1 range: frozen NW rows start one later', BODY, 'p.nNWFree + 2, p.nNWMax + 1,\n              [=](int k, int j)', 'p.nNWFree + 3, p.nNWMax + 1,\n              [=](int k, int j)'),
 ('K1 guard: NW free mean also when nNWEff = 0', BODY, 'if (nNWEff > 0) {  // :858-866', 'if (nNWEff >= 0) {  // :858-866'),
 ('K1 guard: NW mean when nNW = 1', BODY, 'if (nNW > 1) {  // :882-890', 'if (nNW > 0) {  // :882-890'),
 ('K1 guard: no-free-FW arm swapped (C8)', BODY, 'if (p.nNWMax == p.nNWFree) {', 'if (p.nNWMax != p.nNWFree) {'),
 ('K1 range: non-free FW fill starts one later (C9)', BODY, 'p.nFWFree + 1, p.nFWMax + 1,', 'p.nFWFree + 2, p.nFWMax + 1,'),
 ('K1 range: dxdt NW one inactive row more (C10)', BODY, 'box("ofk_wc_dxdt_nw", 1, 3, 1, p.nSpan[iW - 1] + 1, 1, nNW + 1,\n          [=](int c, int s, int a) { dN(c, s, a) = w.VwndNW(c, s, a) + w.VindNW(c, s, a); });',
  'box("ofk_wc_dxdt_nw", 1, 3, 1, p.nSpan[iW - 1] + 1, 1, nNW + 2,\n          [=](int c, int s, int a) { dN(c, s, a) = w.VwndNW(c, s, a) + w.VindNW(c, s, a); });'),
 ('K1 range: first non-convecting rows 1:iNWStart (C12)', BODY, '1, p.iNWStart - 1,\n        [=](int c, int s, int a) { dN(c, s, a) = ReKi(0); });', '1, p.iNWStart,\n        [=](int c, int s, int a) { dN(c, s, a) = ReKi(0); });'),
 ('K1 range: Eps age rates start at iNWStart+1 (C11; equivalent: row iNWStart is zeroed right after, FVW.f90:1006)', BODY, '1, 3, dN.lb(1), dN.ub(1), iNW, dN.ub(2),', '1, 3, dN.lb(1), dN.ub(1), iNW + 1, dN.ub(2),', 'equivalent'),
 ('K1 range: Eps rows zeroed 1:iNWStart-1 (C11)', BODY, 'std::min(p.iNWStart, dN.ub(2))', 'std::min(p.iNWStart - 1, dN.ub(2))'),
 ('K1 guard: stretching zeroed like constant', BODY, 'if (method == 1) {', 'if (method == 1 || method == 2) {'),
 ('K2 range: Eps_NW one panel row more (C14)', BODY, 'g(1, nS, nNW);          // Eps_NW', 'g(1, nS, nNW + 1);      // Eps_NW'),
 ('K2/K3 guard: FW updated when nFW = 0 (C14)', BODY, 'if (nFW > 0) {\n    g(2,', 'if (nFW >= 0) {\n    g(2,'),
 ('K2 contraction: fma(dt, dxdt, x) (C14)', BODY, 'X(c, s, a) = X(c, s, a) + dt * D(c, s, a); });\n    });\n}', 'X(c, s, a) = std::fma(dt, D(c, s, a), X(c, s, a)); });\n    });\n}'),
 ('K3 stage: stage 2 uses x + k (C15)', BODY, 'if (stage == 3)', 'if (stage >= 2)'),
 ('K3 order: (k1 + k4) + 2k2 + 2k3 (C15)', BODY, '(A(c, s, a) + two * B(c, s, a) + two * C(c, s, a) + E(c, s, a)) / six', '(A(c, s, a) + E(c, s, a) + two * B(c, s, a) + two * C(c, s, a)) / six'),
 ('K3 order: dxdt * (1/dt)', BODY, 'D(c, s, a) = D(c, s, a) / dt;', 'D(c, s, a) = D(c, s, a) * (ReKi(1) / dt);'),
 ('K4 order: s1 + fact*(s2 - s1) (C2)', BODY, 'xv(i, j, k) = om * av(i, j, k) + fact * bv(i, j, k);', 'xv(i, j, k) = av(i, j, k) + fact * (bv(i, j, k) - av(i, j, k));'),
 ('K5 sentinel: r_FW row 1 not nullified (C18)', BODY, '      r(c, s, 1) = sent;\n', '\n'),
 ('K5 quirk: Gamma_FW sentinel "fixed" to row 1 (C19)', BODY, 'for (int j = 1; j <= FWnSpan - 1; ++j) g(1, j) = sent;', 'for (int j = 1; j <= FWnSpan; ++j) g(j, 1) = sent;'),
 ('K5 range: r_NW shift stops one row early (C17)', BODY, 'for (int a = nNWMax + 1; a >= iS + 1; --a) r(c, s, a) = r(c, s, a - 1);\n    });\n    box("ofk_wc_prop_rnw0"', 'for (int a = nNWMax + 1; a >= iS + 2; --a) r(c, s, a) = r(c, s, a - 1);\n    });\n    box("ofk_wc_prop_rnw0"'),
 ('K5 guard: Gamma/Eps NW only if nNWMax > 2 (C17)', BODY, 'if (nNWMax > 1) {  // Gamma_NW', 'if (nNWMax > 2) {  // Gamma_NW'),
 ('K5 sentinel: dxdt NW rows 1:iNWStart = sentinel, not 0 (C20)', BODY, '[=](int c, int s, int a) { r(c, s, a) = ReKi(0); });\n  }\n}', '[=](int c, int s, int a) { r(c, s, a) = sent; });\n  }\n}'),
 ('K5 range: dxdt FW shift starts at nFWMax (C20)', BODY, 'columns("ofk_wc_prop_dfw", 1, 3, 1, FWnSpan + 1, [=](int c, int s) {\n      for (int a = nFWMax + 1;', 'columns("ofk_wc_prop_dfw", 1, 3, 1, FWnSpan + 1, [=](int c, int s) {\n      for (int a = nFWMax;'),
 ('K6 guard: <= instead of < (C21)', BODY, 'if (r(3, s, a) < g) {\n                                r(3, s, a) = above;', 'if (r(3, s, a) <= g) {\n                                r(3, s, a) = above;'),
 ('K6 count: nBelow without the FW count (C21)', BODY, 'nBelow = nNWb + nFWb;', 'nBelow = nNWb;'),
 ('K6 range: NW clamp one active row less (C21)', BODY, 'Pol({1, 1}, {nS + 2, nNW + 2})', 'Pol({1, 1}, {nS + 2, nNW + 1})'),
 ('K7 guard: FW pack when nFWMax = 0 (C26)', BODY, 'if (p.nFWMax > 0) {\n    for (int iW = 1; iW <= p.nWings; ++iW) {\n      const F3 r = x[iW - 1].rFW;', 'if (p.nFWMax >= 0) {\n    for (int iW = 1; iW <= p.nWings; ++iW) {\n      const F3 r = x[iW - 1].rFW;'),
 ('K7 offset: unpack NW block size off by one row (C26)', BODY, '        [=](int c, int s, int a) { v(c, s, a) = vw[(c - 1) + ld * (base + s - 1 + n1 * (a - 1))]; });\n    iP += n1 * (p.nNWMax + 1);',
  '        [=](int c, int s, int a) { v(c, s, a) = vw[(c - 1) + ld * (base + s - 1 + n1 * (a - 1))]; });\n    iP += n1 * p.nNWMax;'),
 ('K7 offset: pack reshape transposed (C26)', BODY, 'rw[(c - 1) + ld * (base + s - 1 + n1 * (a - 1))] = r(c, s, a); });\n    iP += n1 * (p.nNWMax + 1);',
  'rw[(c - 1) + ld * (base + (a - 1) + (p.nNWMax + 1) * (s - 1))] = r(c, s, a); });\n    iP += n1 * (p.nNWMax + 1);'),
 ('API: means over p%nWings wings only, not size(m%W) (equivalent in L0: size(m%W) = nWings)', API, 'for (int i = 0; i < W.extent(0); ++i) {', 'for (int i = 0; i < nWings; ++i) {', 'equivalent'),
 ('shim C13: t > FreeWakeStart', FVW, '   bFree = 0\n   if ((t>= p%FreeWakeStart)) then', '   bFree = 0\n   if ((t> p%FreeWakeStart)) then'),
 ('shim: bFree never set', FVW, '      bFree = 1\n', '      bFree = 0\n'),
 ('shim C1: visc_fact regrouped', FVW, 'visc_fact = 2.0_ReKi * CoreSpreadAlpha * p%CoreSpreadEddyVisc * p%KinVisc\n   else if', 'visc_fact = 2.0_ReKi * CoreSpreadAlpha * (p%CoreSpreadEddyVisc * p%KinVisc)\n   else if'),
 ('shim: unknown reg. method error not set', FVW, '   else if (p%WakeRegMethod/=idRegConstant .and. p%WakeRegMethod/=idRegStretching) then\n      ErrStat = ErrID_Fatal', '   else if (.false.) then\n      ErrStat = ErrID_Fatal'),
 ('shim C23: K4 kernel taken with other shapes', FVW, 'if (ofk_wc_same(x, states(1)) .and. ofk_wc_same(states(1), states(2))) then', 'if (.true.) then'),
 ('shim K3: stage 3 called as stage 2', FVW, 'ofk_handle(m), 3, ofk_handle(x)', 'ofk_handle(m), 2, ofk_handle(x)'),
 ('shim K5: sentinel -999.0', SUBS, 'ofk_handle(x), -999.9_ReKi) /= 0) then', 'ofk_handle(x), -999.0_ReKi) /= 0) then'),
 ('shim K6: warnings use nBelowFW for nBelow', SUBS, "   if (nBelow>0) then\n      print*,'[WARN] Check the simulation, some vortices were found below the ground: ',nBelow",
  "   if (nBelow>0) then\n      print*,'[WARN] Check the simulation, some vortices were found below the ground: ',nBelowFW"),
 ('shim K7: kernel refuses (r_wind "too small"): pin fallback (equivalent by design)', SUBS, 'int(size(r_wind,2),IntKi), &', 'int(size(r_wind,2),IntKi)-1000000, &', 'equivalent'),
]
env0 = dict(os.environ, OMP_PROC_BIND='false', OFK_L0_CASES=os.environ.get('OFK_L0_CASES', '150'))
RUN = os.path.join(root, 'tests/wake-convection/run_l0.sh')
def run(build, i):
    b = subprocess.run(['cmake', '--build', build, '-j', '8', '--target', 'l0_wc'], capture_output=True, text=True)
    if b.returncode:
        return 'BUILD FAILED: ' + b.stdout[-300:].replace('\n', ' ')
    r = subprocess.run(['bash', RUN, os.path.join(build, 'l0_wc'), os.path.join(build, f'mut{i:02d}.log')],
                       capture_output=True, text=True, env=env0)
    return r.stdout.strip()[-400:]
caught = total = 0
for i, mm in enumerate(M):
    name, f, old, new = mm[:4]
    expect = mm[4] if len(mm) > 4 else 'caught'
    if only and str(i) not in only: continue
    src = open(f).read()
    assert src.count(old) == 1, (i, name, src.count(old))
    open(f, 'w').write(src.replace(old, new))
    try:
        for bd in builds:
            v = run(bd, i)
            tag = 'BUILDFAIL' if v.startswith('BUILD FAILED') else ('MISSED ' if v.startswith('PASS') else 'CAUGHT ')
            if expect == 'caught':
                total += 1; caught += tag == 'CAUGHT '
            print(f'MUTATION {i:2d} {tag} [{os.path.basename(bd)}] ({expect}) {name}\n    {v}', flush=True)
    finally:
        open(f, 'w').write(src)
for bd in builds:
    subprocess.run(['cmake', '--build', bd, '-j', '8', '--target', 'l0_wc'], capture_output=True)
print(f'MUTATION VERDICT: caught {caught}/{total} (equivalent-by-design mutations not counted)')
