"""Classify fixed-size MATMUL arithmetic and audit the three-blade driver output."""
import csv
from fractions import Fraction
from hashlib import sha256
import math
from pathlib import Path
import re
import struct
import sys

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from probe_modes import MODES, vectors


def save(path, headers, rows):
    with path.open('x',newline='') as stream:
        writer=csv.writer(stream,lineterminator='\n')
        writer.writerow(headers.split())
        writer.writerows(rows)


def reductions(a,i):
    separate=fused=0.
    for k in range(3):
        x,y=a[i+3*k],a[9+k]
        separate += x*y
        fused = float(Fraction(x)*Fraction(y)+Fraction(fused))
    return separate,fused


def classify(root,out):
    inputs=list(vectors())
    if b''.join(struct.pack('<12d',*v) for v in inputs)!=(root/'vectors.bin').read_bytes():
        raise ValueError('Wrong probe vectors')
    summary=[]
    for mode,flags in MODES.items():
        wd=root/mode
        imported='_gfortran_matmul_r8' in (wd/'imports.txt').read_text().split()
        pairs=list(struct.iter_unpack('<6d',(wd/'results.bin').read_bytes()))
        count=0
        for v,record in zip(inputs,pairs,strict=True):
            for i in range(3):
                separate,fused=reductions(v,i)
                if record[i+3]!=separate or record[i]!=(fused if imported else separate):
                    raise ValueError((mode,i,record))
                count+=int(separate!=fused)
        if not count or imported!=(mode in ('plain','debug','library')):
            raise ValueError(f'Unexpected GNU lowering in {mode}')
        summary.append([' '.join(flags),int(imported),3*len(inputs),count,
                        count if imported else 0,pairs[0][0].hex(),pairs[0][3].hex()])
    save(out/'matmul-modes.csv','flags matmul_import elements distinguishing differences fortran_first cpp_first',summary)


def trig_reference(x,first):
    # At this fixed argument, consecutive partial sums enclose the limit
    # once the alternating terms decrease. Evaluate both bounds exactly.
    if not 4<x<4.2:
        raise ValueError(x)
    q=Fraction(x)
    term=total=q**first
    for k in range(first+2,83,2):
        term *= -q*q/(k*(k-1))
        total += term
    if float(total)!=float(total-term):
        raise ValueError('Rounding ambiguous')
    return float(total)


def trigonometry(frame,out):
    psi,c,s=struct.unpack('<3d',(frame/'win-trig.bin').read_bytes())
    samples=[tuple(map(float.fromhex,line.split()[3:])) for line in
             (frame/'native.log').read_text().splitlines() if line.startswith('psi cos sin ')]
    if len(samples)!=6 or samples[-2]!=samples[-1] or (psi,c)!=samples[-1][:2]:
        raise ValueError('Unexpected trig capture')
    rows=[]
    for name,i,win,linux in [('cos',0,c,samples[-1][1]),('sin',1,s,samples[-1][2])]:
        nearest=trig_reference(psi,i)
        if nearest!=linux or (i==0 and win!=linux) or (i==1 and
                (win==linux or math.nextafter(win,linux)!=linux)):
            raise ValueError(name)
        rows.append([name,psi.hex(),win.hex(),linux.hex(),nearest.hex()])
    save(out/'trig-rounding.csv','function argument windows_pin linux_pin nearest_binary64',rows)


def helix(root,out):
    rows=[]
    for mode in ['pin','strict','fast']:
        wd=root/mode
        log=(wd/'driver.log').read_text(errors='replace')
        if 'terminated normally' not in log or (mode!='pin' and 'OFK_MODE='+mode not in log):
            raise ValueError(wd)
        deck=(wd/'Helix_AeroDyn.dat').read_bytes()
        if not re.search(rb'(?m)^3 +BldNd_BladesOut\b',deck):
            raise ValueError('Missing blade 3')
        lines=(wd/'ad_driver.out').read_bytes().splitlines()
        start=next(i for i,r in enumerate(lines) if r.split()[:1]==[b'Time'])
        payload=lines[start:]
        names=payload[0].decode().split()
        units=payload[1].decode().split()
        invalid=[n for n,u in zip(names,units,strict=True) if u=='INVALID']
        if invalid!=['B1N9Clrnc']:
            raise ValueError(f'Unexpected invalid channels {invalid}')
        data=[list(map(float,r.split())) for r in payload[2:]]
        if len(data)!=2 or len(names)!=1098 or any(len(r)!=len(names) or
               not all(map(math.isfinite,r)) for r in data):
            raise ValueError('Incomplete table')
        if mode=='pin':
            reference,original,inputs=data,payload,deck
            continue
        if (deck!=inputs or original[:2]!=payload[:2] or
                [r[0] for r in data]!=[r[0] for r in reference]):
            raise ValueError('Inconsistent comparison')
        if mode=='strict' and payload!=original:
            raise ValueError('Strict output changed')
        for suffix in ('VUndxp','VUndyp','VUndzp','Fxp','Fyp','Fzp'):
            indices=[names.index(f'AB3N{i:03}{suffix}') for i in range(1,52)]
            unit='(m/s)' if suffix.startswith('V') else '(N/m)'
            if any(units[i]!=unit for i in indices):
                raise ValueError(suffix)
            delta=[abs(r[i]-a[i]) for r,a in zip(data,reference) for i in indices]
            peak=max(abs(a[i]) for a in reference for i in indices)
            rows.append([mode,suffix,len(delta),sum(v!=0 for v in delta),max(delta),
                         max(delta)/peak if peak else ''])
    save(out/'blade3.csv','mode channel samples differences max_abs peak_normalized',rows)


if __name__=='__main__':
    root,frame,out=map(Path,sys.argv[1:])
    out.mkdir(parents=True)
    classify(root/'probe',out)
    trigonometry(frame,out)
    helix(root/'helix',out)
    stream=(root/'debug-final/loads.bin').read_bytes()
    with (HERE/'results.csv').open() as f:
        pin,=[r for r in csv.DictReader(f) if r['config']=='r8' and r['mode']=='pin']
    if sha256(stream).hexdigest()!=pin['sha256'] or len(stream)!=int(pin['bytes']):
        raise ValueError('Debug stream changed')
    print('Numeric evidence verified')
