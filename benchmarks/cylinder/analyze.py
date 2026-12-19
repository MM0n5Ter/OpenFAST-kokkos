"""Validate matched trajectories, export channel errors and physical comparisons."""
import csv
import json
from pathlib import Path

import numpy as np

from run import digest, verify
from dispatch import active, counters

BASE = Path(__file__).resolve().parent
REPORT = BASE/'report'
MODES = ['pin','strict','fast']


def save(path, rows):
    with path.open('w',newline='') as f:
        w = csv.DictWriter(f,fieldnames=rows[0],lineterminator='\n')
        w.writeheader()
        w.writerows(rows)


def same(a,b):
    return np.array_equal(a.view(np.uint64),b.view(np.uint64))


def metric(case, channel, mode, ref, a, b):
    diff = a-b
    rms = np.sqrt(np.mean(diff**2))
    peak = np.max(abs(diff))
    scale = np.max(abs(b))
    return dict(case=case,channel=channel,mode=mode,reference=ref,n=len(a),
                max_abs=peak,max_rel=peak/scale if scale else '',rmse=rms,
                nrmse=rms/b.std() if np.ptp(b) else '',bitwise=int(same(a,b)))


def read(wd, case, mode, meta):
    (f,) = wd.glob('*.out')
    log = (wd/'stdout.log').read_text(errors='replace')
    if (wd/'rc').read_text().strip()!='0' or 'terminated normally' not in log:
        raise ValueError(wd)
    if mode!='pin' and ('speed' not in meta or meta['model']!='control'):
        if 'tower-influence: mode='+mode not in log:
            raise ValueError('Missing tower path in '+str(wd))
    with f.open() as stream:
        for line in stream:
            if line.split()[:1]==['Time']:
                break
        names = line.split()
        units = next(stream).split()
        a = np.loadtxt(stream).T.copy()
    t = np.arange(2501)*.002 if 'speed' in meta else np.array([0,.0125])
    if (len(names)!=len(set(names)) or len(names)!=len(units) or
            a.shape!=(len(names),len(t)) or not np.isfinite(a).all()
            or not np.allclose(t,a[0],atol=1e-10,rtol=0)):
        raise ValueError(f)
    return names,units,a,f


def phase(data, angles):
    # Nodes 9 and 10 bracket 47% of the undeformed radius.
    w = (.47*5.029-.432-1.91495)/(2.11605-1.91495)
    cn = (1-w)*data['AB1N009Cn']+w*data['AB1N010Cn']
    az = np.rad2deg(np.unwrap(np.deg2rad(data['Azimuth'])))
    if not np.all(np.diff(az)>0) or abs(az[-1]-2160)>.001:
        raise ValueError('Expected six revolutions')
    return np.mean([np.interp(angles+360*k,az,cn) for k in range(3,6)],axis=0)


def analyze(root, *, backend=None, output=BASE, reused_pin=False):
    if backend and output.resolve()==BASE.resolve():
        raise ValueError('Keep forced-path results separate from the original CPU report')
    dispatch = []
    cases = json.loads((root/'pin/cases.json').read_text())
    required = {f'field{i:02}' for i in range(33)} | {
        m+str(v) for m in ['control','powles','eames'] for v in (7,17)}
    if set(cases)!=required:
        raise ValueError('Expected the complete 39-case cylinder suite')
    expected = digest(root/'pin/sha256.txt')
    obs = np.loadtxt(BASE/'reference/measured.csv',delimiter=',',skiprows=1)
    precision,perf,checks,field,shadow,drift = [],[],[],[],[],[]
    for mode in MODES:
        verify(root/mode)
        if digest(root/mode/'sha256.txt')!=expected:
            raise ValueError(mode)
    for case,meta in cases.items():
        values = {}
        if 'speed' in meta:
            angle,measured = obs[obs[:,0]==meta['speed'],1:].T
        for mode in MODES:
            wd = root/mode/case
            names,units,a,f = read(wd,case,mode,meta)
            info = json.loads((wd/'cmd.txt').read_text())
            tm = json.loads((wd/'time.json').read_text())
            if info['env']['OFK_MODE'] != ('fast' if mode=='fast' else 'strict'):
                raise ValueError(f'Mode mismatch in {wd}')
            if mode!='pin' and active(meta):
                if info.get('tower_backend')!=backend:
                    raise ValueError(f'Unexpected execution path in {wd}')
                if backend:
                    log = (wd/'stdout.log').read_text(errors='replace')
                    calls = counters(log,mode,backend)
                    if (backend=='Cuda') != (info['gpu']!='none'):
                        raise ValueError(f'GPU metadata mismatch in {wd}')
                    dispatch.append(dict(case=case,mode=mode,backend=backend,
                                         calls=calls,dispatched=calls))
            if info['inputs']!=expected:
                raise ValueError(case)
            perf.append(dict(case=case,mode=mode,cpu=info['cpu'],threads=info['env']['OMP_NUM_THREADS'],
                             gpu=info['gpu'],steps=meta['steps'],**tm,wall_s_step=tm['wall_s']/meta['steps']))
            if backend:
                perf[-1]['reused'] = int((wd/'reused.txt').exists() or
                                         (reused_pin and mode=='pin'))
            if mode=='pin':
                ref,labels,pinfile = a,(names,units),f
            else:
                if labels!=(names,units) or not same(a[0],ref[0]):
                    raise ValueError(case)
                errors = [metric(case,n,mode,'pin',u,v) for n,u,v in zip(names[1:],a[1:],ref[1:])]
                precision.extend(errors)
                checks.append(dict(case=case,mode=mode,channels=len(errors),
                                   identical=sum(e['bitwise'] for e in errors),
                                   same_data=int(same(a,ref)),same_file=int(digest(f)==digest(pinfile))))
                scale = abs(ref[1:]).max(axis=1)
                nz = scale>0
                err = (abs(a[1:][nz]-ref[1:][nz])/scale[nz,None]).max(axis=0)
                drift.append(dict(case=case,mode=mode,t=a[0],err=err))
            data = dict(zip(names,a))
            if 'speed' in meta:
                values[mode] = phase(data,angle)
                precision.append(metric(case,'Cn47',mode,'tunnel',values[mode],measured))
            else:
                values[mode] = np.array([[data[f'AB1N{i:03}VDis{axis}i'][-1]
                                          for axis in 'xy'] for i in range(1,len(meta['y'])+1)])
        if 'speed' in meta:
            for i,az in enumerate(angle):
                shadow.append(dict(case=case,speed=meta['speed'],azimuth=az,measured=measured[i],
                                   **{m:values[m][i] for m in MODES}))
        else:
            x = meta['x']
            for i,y in enumerate(meta['y']):
                q = (x*x+y*y)**2
                field.append(dict(x=x,y=y,u=10*(1+(y*y-x*x)/q),v=-20*x*y/q,
                                  **{m+k:values[m][i,j] for m in MODES for j,k in enumerate('uv')}))
    for k in 'uv':
        for m in MODES:
            err = metric('field',k,m,'doublet',np.array([r[m+k] for r in field]),np.array([r[k] for r in field]))
            precision.append(err)
            if err['max_abs']>1e-10:
                raise ValueError(err)
    for group in ['field','uae']:
        for m in MODES:
            rows = [p for p in perf if p['mode']==m and p['case'].startswith('field')==(group=='field')
                    and not p.get('reused')]
            if not rows:
                continue
            print(group,m,'wall sum',sum(p['wall_s'] for p in rows),'median',np.median([p['wall_s'] for p in rows]))
    for m in MODES[1:]:
        rows = [c for c in checks if c['mode']==m]
        print(m,{k:sum(c[k] for c in rows) for k in ['channels','identical','same_data','same_file']},
              max((e['max_rel'],e['case'],e['channel']) for e in precision
                  if e['mode']==m and e['reference']=='pin' and e['max_rel']!=''))
    print(len(field),'probes')
    for e in precision:
        if e['reference']!='pin':
            print(e['case'],e['channel'],e['mode'],e['max_abs'],e['rmse'])
    (output/'perf').mkdir(parents=True,exist_ok=True)
    (output/'report').mkdir(parents=True,exist_ok=True)
    if backend:
        if len(dispatch)!=74:
            raise ValueError('Expected 37 active cases per port mode')
        save(output/'report/dispatch.csv',dispatch)
        for m in MODES[1:]:
            print(backend,m,'dispatched',sum(r['calls'] for r in dispatch if r['mode']==m))
    save(output/'perf/perf.csv',perf)
    for name,rows in [('precision',precision),('checks',checks),('field',field),('shadow',shadow)]:
        save(output/'report'/(name+'.csv'),rows)
    return field,shadow,perf,drift,precision


if __name__=='__main__':
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument('root',type=Path)
    parser.add_argument('--backend',choices=['OpenMP','Cuda'])
    parser.add_argument('--output',type=Path,required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True)
    analyze(args.root,backend=args.backend,output=args.output)
