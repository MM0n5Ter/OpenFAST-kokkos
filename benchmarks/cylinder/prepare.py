"""Build independent input trees from the pinned r-test."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys


def edit(deck, **fields):
    for name, value in fields.items():
        pattern = r'(?m)^[ \t]*\S+([ \t]+' + re.escape(name) + r'(?=\s))'
        deck, count = re.subn(pattern, lambda m: str(value) + m[1], deck)
        if count != 1:
            raise ValueError((name, count))
    return deck


def outputs(deck, key, names):
    return re.sub(r'(?ms)(^[ \t]*' + key + r'\s+[^\n]*\n).*?^END',
                  lambda m: m[1] + ''.join(f'"{n}"\n' for n in names) + 'END', deck, count=1)


def tower(deck, rows):
    lines = deck.splitlines()
    i = next(i for i, s in enumerate(lines) if 'NumTwrNds' in s) + 3
    lines[i:i+12] = [f'{z} {diam} 1 0.10 0 0 0' for z, diam in rows]
    return edit('\n'.join(lines)+'\n', NumTwrNds=len(rows))


def build(rtest, root):
    root.mkdir(parents=True)
    cases = {}
    fast = rtest/'glue-codes/openfast'
    five = fast/'5MW_Baseline'
    ad = rtest/'modules/aerodyn/ad_5MW_GSPotent'
    shutil.copytree(five/'Airfoils', root/'Airfoils')
    blade = (five/'NRELOffshrBsline5MW_AeroDyn_blade.dat').read_text().splitlines()
    dvr = edit((ad/'ad_driver_tower.dvr').read_text(), TMax=0.025, DT=0.0125,
               HWindSpeed=10, OutFileFmt=1, OutFmt='"ES25.16E3"',
               **{'NumBlades(1)':1, 'ShftTilt(1)':0, 'Precone(1)':0,
                  'Twr2Shft(1)':-30, 'RotSpeed(1)':0, 'HubHt(1)':60})
    field = edit((ad/'AeroDyn_TowerRef.dat').read_text(), Wake_Mod=0,
                 DBEMT_Mod=0, UA_Mod=0, TwrPotent=1, TwrShadow=0)
    field = field.replace('../../../glue-codes/openfast/5MW_Baseline/', '../')
    field = field.replace('../NRELOffshrBsline5MW_AeroDyn_blade.dat','probe.dat')
    field = tower(field, [(0,2),(30,2),(60,2),(90,2)])
    field = outputs(outputs(field,'OutList',[]),'OutList_Nodal',['VDisxi','VDisyi'])
    for idx in range(33):
        x = (idx-16)/4
        ys = [j/4 for j in range(-16,17) if x*x+(j/4)**2 > 1.01**2]
        path = root/f'field{idx:02}'
        path.mkdir()
        (path/'case.dvr').write_text(edit(dvr, **{'Overhang(1)':x}))
        (path/'AeroDyn_TowerRef.dat').write_text(field)
        # The tower is uniform in z. Sweep offsets along a vertical blade
        # place independent velocity probes at known lateral coordinates.
        rows = [f'{y+4} 0 {y} 0 0 0.1 1 '+' '.join(blade[6].split()[7:]) for y in ys]
        (path/'probe.dat').write_text(edit('\n'.join(blade[:6]+rows)+'\n',NumBlNds=len(ys)))
        cases[path.name] = dict(file='case.dvr', steps=2, x=x, y=ys)

    uae = fast/'UAE_Dnwind_YRamp_WSt'
    shared = fast/'UAE_VI'
    shutil.copytree(shared/'Airfoils', root/'UAE_VI/Airfoils')
    for src in shared.glob('*.dat'):
        shutil.copyfile(src,root/'UAE_VI'/src.name)
    files = {f.name:f.read_text() for f in uae.iterdir() if f.suffix in ['.dat','.fst']}
    for speed in [7,17]:
        for shadow, model in enumerate(['control','powles','eames']):
            path = root/f'{model}{speed}'
            path.mkdir()
            for name, deck in files.items():
                if name.endswith('.fst'):
                    fst = name
                    deck = deck.replace(deck.splitlines()[1], f"UAE Phase VI rigid downwind, zero yaw, {speed} m/s, {model}")
                    deck = edit(deck,TMax=5,DT=0.002,DT_Out=0.002,TStart=0,CompServo=0,
                                OutFileFmt=1,OutFmt='"ES25.16E3"')
                elif 'InflowWind' in name:
                    deck = edit(deck,WindType=1,HWindSpeed=speed,PLExp=0)
                    deck = outputs(deck,'OutList',[])
                elif 'ElastoDyn' in name:
                    deck = re.sub(r'(?m)^True( +\w*DOF\d?\s)',r'False\1',deck)
                    deck = edit(deck,DT=0.002,NacYaw=0,RotSpeed=72,**{'PreCone(1)':3.4,'PreCone(2)':3.4})
                    deck = outputs(deck,'OutList',['Azimuth'])
                elif 'AeroDyn' in name:
                    deck = tower(deck,[(0,.6096),(3.4,.6096),(3.9,.4064),(11.5,.4064)])
                    deck = edit(deck,TwrShadow=shadow,TwrPotent=0,BldNd_BladesOut=1)
                    deck = outputs(outputs(deck,'OutList',[]),'OutList_Nodal',['Cn'])
                (path/name).write_text(deck)
            cases[path.name] = dict(file=fst, steps=2500, speed=speed, model=model)
    (root/'cases.json').write_text(json.dumps(cases,indent=2)+'\n')
    (root/'sha256.txt').write_text(''.join(
        hashlib.sha256(f.read_bytes()).hexdigest()+'  '+f.relative_to(root).as_posix()+'\n'
        for f in sorted(root.rglob('*')) if f.is_file()))


if __name__ == '__main__':
    build(Path(sys.argv[1]),Path(sys.argv[2]))
