"""Link the new header objects in isolated copies and check against saved fifth-unit decks."""
import argparse
from pathlib import Path
import os
import shutil
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-bld-nd-outs-set-out-param"))
from review_cpu import relink, saved, DRIVER, DLLS


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("objects","prior","build","full","output"):
        parser.add_argument(key,type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    driver = output/"fomp"
    relink(args.build.resolve(),driver,args.objects.resolve()/"on-omp",[DRIVER])
    relink(args.full.resolve(),output/"r8",args.objects.resolve()/"on-r8",DLLS)
    for path in [driver/DRIVER,*[output/"r8"/dll for dll in DLLS]]:
        if "ofk_nodal_headers" not in sp.check_output(["nm",path],text=True).split():
            raise ValueError(f"missing header binding in {path}")
    decks = args.prior/"decks"
    for mode in ("strict","fast"):
        prior = decks/mode/"modules/aerodyn"
        dest = output/mode
        env = dict(os.environ,OFK_MODE=mode,OMP_NUM_THREADS="4",OPENBLAS_NUM_THREADS="1",OMP_DYNAMIC="FALSE")
        shutil.copytree(prior/"BAR_Baseline",dest/"BAR_Baseline")
        for name in ("ad_B1n2_OLAF","ad_MultipleHAWT","ad_MHK_RM1_Fixed"):
            folder = dest/name
            shutil.copytree(prior/name,folder,ignore=shutil.ignore_patterns("*.log","*.out","*.outb","vtk*","*.html"))
            with (folder/"driver.log").open("xb") as log:
                sp.run([driver/DRIVER,"ad_driver.dvr"],env=env,cwd=folder,stdout=log,stderr=sp.STDOUT,check=True)
            log = (folder/"driver.log").read_bytes()
            if ("OFK_MODE="+mode).encode() not in log or b"terminated normally" not in log:
                raise ValueError(folder)
            data = saved(folder)
            if data!=saved(prior/name):
                raise ValueError(f"unexpected change in {folder}")
            pin = saved(decks/"pin/modules/aerodyn"/name)
            for key,rows in data.items():
                if rows[:2]!=pin[key][:2] or (mode=="strict" and rows!=pin[key]):
                    raise ValueError(f"pin mismatch in {folder}/{key}")
                print(mode,name,key,len(rows)-2,len(rows[0].split()),"same mode exact, pin exact",rows==pin[key],flush=True)


if __name__=="__main__":
    main()
