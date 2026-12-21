"""Exercise active support clearances with two private 5MW r-test variants."""
from pathlib import Path
import csv
import hashlib
import re
import shutil
import subprocess as sp
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from capture_clearance import payload, records


def run(primary,build):
    frozen=primary/"deps/openfast/reg_tests/r-test"
    source=frozen/"modules/aerodyn/ad_5MW_GSPotent"
    baseline=frozen/"glue-codes/openfast/5MW_Baseline"
    out=build/"support"
    out.mkdir()
    shutil.copytree(baseline/"Airfoils",out/"Airfoils")
    shutil.copyfile(baseline/"NRELOffshrBsline5MW_AeroDyn_blade.dat",out/"NRELOffshrBsline5MW_AeroDyn_blade.dat")
    rows=[]
    for mode in (2,3):
        deck=(source/"AeroDyn.dat").read_text().replace("../../../glue-codes/openfast/5MW_Baseline/","../")
        deck,count=re.subn(r"(?m)^0( +NBlOuts\b)",r"3\g<1>",deck)
        if count!=1:
            raise ValueError("selection")
        if mode==3:
            deck,count=re.subn(r"(?m)^0( +TwrPotent\b)",r"1\g<1>",deck)
            if count!=1:
                raise ValueError("tower")
            deck=deck.replace('"RtSpeed"','"B1N1Clrnc,B1N2Clrnc,B1N3Clrnc"\n"RtSpeed"')
        dvr,count=re.subn(r"(?m)^ *30( +TMax\b)",r"0.025\g<1>",(source/"ad_driver.dvr").read_text())
        if count!=1:
            raise ValueError("duration")
        for label in ("pin_trace","on_trace","on"):
            folder=out/f"{mode}-{label}"
            folder.mkdir()
            (folder/"AeroDyn.dat").write_text(deck)
            (folder/"ad_driver.dvr").write_text(dvr)
            exe=build/"capture-r8"/label/"driver.exe"
            with (folder/"log").open("xb") as log:
                sp.run([exe,"ad_driver.dvr"],cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
            result=payload(folder/"ad_driver.outb")
            if "terminated normally" not in (folder/"log").read_text(errors="replace"):
                raise ValueError(folder)
            if label=="pin_trace":
                ref=result
                trace=(folder/"trace.bin").read_bytes()
            if result!=ref or label=="on_trace" and (folder/"trace.bin").read_bytes()!=trace:
                raise ValueError("output mismatch")
        calls=list(records(trace,"r8"))
        if [r[:7] for r in calls]!=[(mode,k,19,3,1,9,19) for k in (1,2,3)]*3:
            raise ValueError([r[:7] for r in calls])
        wins=[0,0,0]
        for r in calls:
            for node,reported in zip(r[4:7],r[-3:]):
                gs=r[6+node+(19 if mode==3 else 0)]
                if mode==3:
                    tower=r[6+node]
                    wins[0 if tower<gs else 1 if gs<tower else 2]+=1
                    if reported!=min(gs,tower):
                        raise ValueError("minimum")
                elif reported!=gs:
                    raise ValueError("support")
        rows.append([mode,len(calls),len(calls)*3,*wins,hashlib.sha256(trace).hexdigest()])
        print(rows[-1])
    with (out/"support.csv").open("x",newline="") as f:
        writer=csv.writer(f,lineterminator="\n")
        writer.writerow("mode records slots tower_lower support_lower ties sha256".split())
        writer.writerows(rows)


if __name__=="__main__":
    run(*(Path(v).resolve() for v in sys.argv[1:]))
