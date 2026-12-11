#!/usr/bin/env python3
"""aerodyn-step analysis: calls per time step of the AeroDyn step routines and their main callees, from the
gprof flat profiles of scripts/aerodyn-step/prof.sbatch (-pg pin tree ov6-ads-pg, 1 thread).
usage: calls.py <run dir>      (reads <run>/<case>.pg/flat.txt)
Routines that gfortran inlined (-O3) have no count: they print '-'."""
import sys, re, os
run = sys.argv[1]
STEPS = {'glue5mw': 9600, 'gluemhk': 6000, 'glueawt': 5000, 'adgs': 9600, 'admhk': 6000, 'olaf': 300}
ROUT = ['ad_updatestates', 'ad_calcoutput', 'ad_calcwind', 'ad_calcwind_rotor', 'ad_calcwind_gs', 'rotcalcoutput',
        'setinputs', 'setdisturbedinflow', 'setsectavginflow', 'setinputsforbemt', 'diskavgvalues',
        'storepitchandazimuth', 'calculate_meshorientation_nosweeppitchtwist', 'calculate_meshorientation_rel2hub',
        'calculate_meshorientation_liftingline', 'twisttoecant_fromlocalpolar', 'twrinfl', 'twrinflarray',
        'gettowerprops', 'getlocaltowerprops', 'twrinfl_nearestline2element', 'twrinfl_nearestpoint',
        'calculatetowerinfluence', 'gsinfl', 'getlocalgsprops', 'gsinfl_nearestline2element', 'calculategsinfluence',
        'setinputsforfvw', 'setoutputsfrombemt', 'setoutputsfromfvw', 'adtwr_calcoutput', 'adgs_calcoutput',
        'rotcalcbuoyantloads', 'rotcalcaddedmassinertialoads', 'rotcalcnacelledrag', 'tfin_calcoutput', 'rotcavtcrit',
        'rotwriteoutputs', 'ad_copyinput', 'ad_destroyinput', 'ad_input_extrapinterp', 'ad_copyinflowtype',
        'bemt_updatestates', 'bemt_calcoutput', 'fvw_updatestates', 'fvw_calcoutput', 'ifw_flowfield_getvelacc',
        'wavefield_getwavevelacc_ad', 'transfer_point_to_line2', 'lapack_dgemm', 'eulerextract']
def load(f):
    d = {}
    if not os.path.exists(f): return d
    for l in open(f):
        p = l.split()
        if len(p) >= 7 and re.match(r'^[\d.]+$', p[0]) and p[3].isdigit():
            m = re.match(r'__(\w+?)_MOD_(\w+)', p[-1]); n = (m.group(2) if m else p[-1]).lower()
            d[n] = d.get(n, 0) + int(p[3])
    return d
cases = [c for c in STEPS if os.path.exists(f'{run}/{c}.pg/flat.txt')]
data = {c: load(f'{run}/{c}.pg/flat.txt') for c in cases}
print('calls per step (gprof count / steps); - = not seen (inlined or not called)')
print(f"{'routine':44s}" + ''.join(f'{c:>10s}' for c in cases))
print(f"{'(steps)':44s}" + ''.join(f'{STEPS[c]:>10d}' for c in cases))
for r in ROUT:
    vals = [data[c].get(r) for c in cases]
    if all(v is None for v in vals): continue
    print(f'{r[:44]:44s}' + ''.join(f'{(v / STEPS[c]):>10.2f}' if v is not None else f"{'-':>10s}" for v, c in zip(vals, cases)))
