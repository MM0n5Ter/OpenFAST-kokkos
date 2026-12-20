"""Check nodal binaries using the fifth-unit CTest registration and saved inputs."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent/"aerodyn-bld-nd-outs-set-out-param"))
from review_cpu import relink, DRIVER, DLLS
from run_system import campaign, determinism


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("primary","build","selection","headers","out"):
        parser.add_argument(key,type=Path)
    parser.add_argument("--nodes",action="store_true",help="verify the node selection stream and binding")
    args = parser.parse_args()
    p,build,prev,root,out = [v.resolve() for v in (args.primary,args.build,args.selection,args.headers,args.out)]
    binding = "ofk_nodal_check_nodes" if args.nodes else "ofk_nodal_headers"
    dump = "nodes.bin" if args.nodes else "headers.bin"
    linked = out/"linked"
    relink(build,linked,root/"on-r8",[DRIVER,"glue-codes/openfast/openfast.exe"])
    for dll in DLLS:
        (linked/dll).parent.mkdir(exist_ok=True,parents=True)
        shutil.copyfile(root/"drivers/r8"/dll,linked/dll)
    for name in [DRIVER,"glue-codes/openfast/openfast.exe",*DLLS]:
        if binding not in sp.check_output(["nm",linked/name],text=True).split():
            raise ValueError(name)
    with ThreadPoolExecutor(3) as pool:
        jobs = [pool.submit(campaign,p,build,out/mode,mode,relinked=linked,saved_unit=prev/"system")
                for mode in ("strict","fast")]
        jobs.append(pool.submit(determinism,p,build,out/"det",root,relinked=linked,
                                oracle=prev/"r8/oracle.o",dump=dump,binding=binding))
        for job in jobs:
            job.result()


if __name__=="__main__":
    main()
