#!/usr/bin/env python3
"""System-level shim mutations of unit 5 S4 (bemt-inputs), adapted from tests/gs-influence/mutate_sys.py: each shim rule
in the AeroDyn.f90 overlay broken once, on a COPY of the repo (src/ and tools/ copied, deps/ linked), never on the repo.
Each mutation: patch the copy, rebuild aerodyn_driver (+ openfast for glue cases), run tests/bemt-inputs/sys_bi.sh on the
listed cases (default vs OFK_BI=fortran vs all pin paths), restore.
  mutate_sys.py <copy root> <build dir> <work dir> [mutation indices, default all]
Verdict lines: MUT <k> <name>: CAUGHT (<failing cases>) | MISSED | BUILD FAILED."""
import os, shutil, subprocess, sys
root, build, work = sys.argv[1:4]
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
AD = 'src/modules/aerodyn/src/AeroDyn.f90'
NSPT = ("         if (OFK_BI_NSPT(int(p%NumBlNds, c_int), u%HubMotion%Orientation(:,:,1), u%BladeRootMotion(k)%Orientation(:,:,1), &\n"
        "                          u%BladeMotion(k)%Orientation, m%orientationAnnulus(:,:,:,k), twist(:,k), toe(:,k), cant(:,k)) /= 0) exit")
LL = ("         if (OFK_BI_LL(int(p%NumBlNds, c_int), u%BladeMotion(k)%Orientation, m%orientationAnnulus(:,:,:,k), &\n"
      "                        twist(:,k), toe(:,k), cant(:,k)) /= 0) exit")
STORE = "   m%SectAvgInflow(:, 1:nNd, 1:p%NumBlades) = reshape(avg, [3, nNd, p%NumBlades])"
M = [  # name, old, new, cases
 ('write-back target: NSPT writes every blade into orientationAnnulus(:,:,:,1)',
  NSPT, NSPT.replace('m%orientationAnnulus(:,:,:,k)', 'm%orientationAnnulus(:,:,:,1)'), 'combined b1n2'),
 ('node index order: SetSectAvgInflow stores the nodes reversed',
  STORE, STORE.replace('reshape(avg,', 'reshape(avg(:, nN:1:-1),'), 'awtsa mhksa'),
 ('which routine: the LiftingLine shim calls the NoSweepPitchTwist kernel',
  LL, NSPT, 'kite vawt'),
 ('sector-average weight: 1/(nPer-1) instead of 1/nPer',
  "   wgt  = 1.0_ReKi/p_AD%SA_nPerSec\n", "   wgt  = 1.0_ReKi/(p_AD%SA_nPerSec-1)\n", 'awtsa mhksa'),
 ('sector-average count: the average sums nPer-1 points per node',
  "   if (OFK_BI_SECT_AVG(int(nN, c_int), int(nPer, c_int), SectVel, wgt, avg) /= 0) return",
  "   if (OFK_BI_SECT_AVG(int(nN, c_int), int(nPer-1, c_int), SectVel, wgt, avg) /= 0) return", 'awtsa mhksa'),
 ('accumulate vs overwrite: SetSectAvgInflow adds to the previous SectAvgInflow',
  STORE, STORE.replace('= reshape(', '= m%SectAvgInflow(:, 1:nNd, 1:p%NumBlades) + reshape('), 'awtsa mhksa'),
 ('sector tower influence skipped in the batch',
  "   if (p%TwrPotent /= TwrPotent_none .or. p%TwrShadow /= TwrShadow_none) then\n      call TwrInflArray( p, u, RotInflow, m, rA, avg",
  "   if (.false.) then\n      call TwrInflArray( p, u, RotInflow, m, rA, avg", 'awtsa mhksa'),
 ('Rel2Hub: the two position outputs swapped',
  "x_hat_disk, orientationAnnulus, elemPosRelToHub_save, &\n                          elemPosRotorProj_save) == 0) return",
  "x_hat_disk, orientationAnnulus, elemPosRotorProj_save, &\n                          elemPosRelToHub_save) == 0) return", 'mhkpolar'),
 ('TwistToeCant: toe and cant swapped',
  "R_li, twist, toe, cant) == 0) return", "R_li, twist, cant, toe) == 0) return", 'mhkpolar'),
 ('StorePitchAndAzimuth: pitch from theta(1) (azimuth) instead of theta(3)',
  "            m%AllOuts( BPitch(  k) ) = -theta(3)*R2D\n         endif\n         if (k<=size(m%hub_theta_x_root)) then\n             m%hub_theta_x_root(k) = theta(1)\n         end if\n      end do\n      if (k > p%NumBlades) return",
  "            m%AllOuts( BPitch(  k) ) = -theta(1)*R2D\n         endif\n         if (k<=size(m%hub_theta_x_root)) then\n             m%hub_theta_x_root(k) = theta(1)\n         end if\n      end do\n      if (k > p%NumBlades) return",
  'combined mhk awt'),
 # ---- K3/K4 (DiskAvgValues_kernel, SetInputsForBEMT_kernel); a text that occurs in both OFK_BI_BEMT calls is replaced in both
 ('K4: the SectAvg branch passes DisturbedInflow (sector average ignored)',
  "u%HubMotion%RotationVel(:,1), m%DisturbedInflow, m%SectAvgInflow,", "u%HubMotion%RotationVel(:,1), m%DisturbedInflow, m%DisturbedInflow,",
  'awtsa mhksa0 wturbsa'),
 ('K4: every call writes m%BEMT_u(1) (indx ignored)',
  "   associate (b => m%BEMT_u(indx))\n      if (p_AD%SectAvg) then", "   associate (b => m%BEMT_u(1))\n      if (p_AD%SectAvg) then", 'mhk awt'),
 ('K4: AeroProjMod passed as 1',
  "int(p%AeroProjMod, c_int), int(p%BEM_Mod, c_int)", "1_c_int, int(p%BEM_Mod, c_int)", 'mhkpolar mhkll'),
 ('K4: BEM_Mod passed as BEMMod_2D (chi0 sign dropped)',
  "int(p%AeroProjMod, c_int), int(p%BEM_Mod, c_int)", "int(p%AeroProjMod, c_int), 1_c_int", 'mhkpolar'),
 ('K3: every blade registered with blade 1 inflow (SetInputsForFVW path)',
  "   do k = 1, p%NumBlades\n      if (OFK_BI_BLADE(int(k-1, c_int), int(p%NumBlades, c_int), RotInflow%Blade(k)%InflowVel, &",
  "   do k = 1, p%NumBlades\n      if (OFK_BI_BLADE(int(k-1, c_int), int(p%NumBlades, c_int), RotInflow%Blade(1)%InflowVel, &", 'kite vawt'),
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
    assert orig.count(old) >= 1, (k, name, orig.count(old))
    open(p, 'w').write(orig.replace(old, new))
    b = subprocess.run(['bash', os.path.join(root, 'tools/openfast-build.sh'), 'omp', build],
                       env=dict(os.environ, OFK_TARGETS='aerodyn_driver openfast', OFK_JOBS=os.environ.get('OFK_JOBS', '12')),
                       capture_output=True, text=True)
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {k} {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    r = subprocess.run(['bash', os.path.join(repo, 'tests/bemt-inputs/sys_bi.sh'), build, os.path.join(work, f'm{k}')] + cases.split(),
                       capture_output=True, text=True, env=dict(os.environ, OFK_NP='6', OFK_BASELINE=os.environ['OFK_BASELINE']))
    fails = [l.split()[1].rstrip(':') for l in r.stdout.splitlines() if l.startswith('SYS ') and ': FAIL' in l]
    print(f"MUT {k} {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED'}", flush=True)
    open(os.path.join(work, f'm{k}.out'), 'w').write(r.stdout)
