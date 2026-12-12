#!/usr/bin/env python3
"""System-level shim mutations of unit 5 S3 (gs-influence), adapted from tests/tower-influence/mutate_sys.py: each shim rule
in the AeroDyn.f90 overlay broken once, on a COPY of the repo (src/ and tools/ copied, deps/ linked), never on the repo.
Each mutation: patch the copy, rebuild aerodyn_driver (+ openfast for glue cases), run tests/gs-influence/sys_gs.sh on the
listed cases (default vs OFK_GS=fortran vs all pin paths), restore.
  mutate_sys.py <copy root> <build dir> <work dir> [mutation indices, default all]
Verdict lines: MUT <k> <name>: CAUGHT (<failing cases>) | MISSED | BUILD FAILED."""
import os, shutil, subprocess, sys
root, build, work = sys.argv[1:4]
repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
AD = 'src/modules/aerodyn/src/AeroDyn.f90'
WB = "            m%GSClrnc(j,k) = clr(i)\n            if (i == iStrike) then"
DI = "            end if\n            m%DisturbedInflow(:,j,k) = infl(:,i)\n         end do\n      end do\n   end block\nEND SUBROUTINE GSInfl_ofk"
M = [  # name, old, new, cases
 ('write-back order: DisturbedInflow of the strike node written before the strike test',
  WB, "            m%DisturbedInflow(:,j,k) = infl(:,i)\n" + WB, 'strike'),
 ('write-back order: points written back reversed (nPts+1-i)',
  DI, DI.replace('infl(:,i)', 'infl(:,nPts+1-i)'), 'gspot gsmix strike'),
 ('strike member: strike test dropped (no fatal error, the striking point written back)',
  "            if (i == iStrike) then", "            if (.false.) then", 'strike'),
 ('strike member: GSClrnc of the strike node not written; written after the strike test instead',
  [(WB, "            if (i == iStrike) then"),
   (DI, DI.replace("            m%DisturbedInflow(:,j,k) = infl(:,i)\n", "            m%GSClrnc(j,k) = clr(i)\n            m%DisturbedInflow(:,j,k) = infl(:,i)\n"))],
  None, 'gsmix awtmix'),
 ('accumulate vs overwrite: GSInfl_ofk starts from zero instead of DisturbedInflow (tower + undisturbed)',
  "            infl(:,i) = m%DisturbedInflow(:,j,k)", "            infl(:,i) = 0.0_ReKi", 'gspot gsshad'),
 ('accumulate vs overwrite: ADGS_CalcOutput_ofk does not zero GSLoad%Force (accumulates across calls)',
  "   y%GSLoad%Force  = 0.0_ReKi\n   y%GSLoad%moment = 0.0_ReKi\n   nMem = p%NMembers",
  "   y%GSLoad%moment = 0.0_ReKi\n   nMem = p%NMembers", 'quad'),
 ('member packing order: members packed in reverse order',
  "      associate( mem => p_GS%Members(iMem) )\n      n = mem%NElements + 1", "      associate( mem => p_GS%Members(nMem+1-iMem) )\n      n = mem%NElements + 1", 'gsmix quad'),
 ('member packing: radius table filled from Cd',
  "         rr(s+1:s+n)  = mem%R(1:n)", "         rr(s+1:s+n)  = mem%Cd(1:n)", 'gspot gsshad quad'),
 ('blade points: TranslationDisp left out (Position only)',
  "            pts(:,i)  = u%BladeMotion(k)%Position(:,j) + u%BladeMotion(k)%TranslationDisp(:,j)   ! as :6667",
  "            pts(:,i)  = u%BladeMotion(k)%Position(:,j)", 'gspot gsshad'),
]
os.makedirs(work, exist_ok=True)
for t in ('src', 'tools'):
    shutil.rmtree(os.path.join(root, t), ignore_errors=True); shutil.copytree(os.path.join(repo, t), os.path.join(root, t))
if not os.path.exists(os.path.join(root, 'deps')): os.symlink(os.path.join(repo, 'deps'), os.path.join(root, 'deps'))
sel = [int(x) for x in sys.argv[4:]] or range(len(M))
for k, (name, old, new, cases) in enumerate(M):
    if k not in sel: continue
    p = os.path.join(root, AD); orig = open(os.path.join(repo, AD)).read()
    mut = orig
    for o, n in (old if isinstance(old, list) else [(old, new)]):
        assert mut.count(o) == 1, (k, name, mut.count(o))
        mut = mut.replace(o, n)
    open(p, 'w').write(mut)
    b = subprocess.run(['bash', os.path.join(root, 'tools/openfast-build.sh'), 'omp', build],
                       env=dict(os.environ, OFK_TARGETS='aerodyn_driver openfast', OFK_JOBS=os.environ.get('OFK_JOBS', '12')),
                       capture_output=True, text=True)
    open(p, 'w').write(orig)
    if b.returncode:
        print(f'MUT {k} {name}: BUILD FAILED (see {build}.build.log)', flush=True); continue
    r = subprocess.run(['bash', os.path.join(repo, 'tests/gs-influence/sys_gs.sh'), build, os.path.join(work, f'm{k}')] + cases.split(),
                       capture_output=True, text=True, env=dict(os.environ, OFK_NP='6', OFK_BASELINE=os.environ['OFK_BASELINE']))
    fails = [l.split()[1].rstrip(':') for l in r.stdout.splitlines() if l.startswith('SYS ') and ': FAIL' in l]
    print(f"MUT {k} {name}: {'CAUGHT (' + ' '.join(fails) + ')' if fails else 'MISSED'}", flush=True)
    open(os.path.join(work, f'm{k}.out'), 'w').write(r.stdout)
