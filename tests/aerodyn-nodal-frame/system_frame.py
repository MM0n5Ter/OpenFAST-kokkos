"""Relink the nodal module and kernel against the unit 22 checkpoint."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess as sp
import sys

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tests/aerodyn-set-cant-angle"))
from system_cant import BINARIES, DRIVER, campaign, compare, determinism, exports, link


def main(primary,root,job):
    prior=ROOT/"build-node-clearance/system"
    build=ROOT/"build-nd5"
    out=root/"system"
    linked=out/"linked"
    if job=="link":
        link(build,prior/"linked",root/"on-r8",linked,[DRIVER,*BINARIES[2:]],radius=True,nodal=True)
        link(ROOT/"build-vtk/fomp",prior/"omp",root/"on-omp",out/"omp",[DRIVER],radius=True,nodal=True)
    elif job=="exports":
        for dll in BINARIES[3:]:
            compare(exports,prior/"linked"/dll,linked/dll)
    elif job=="det":
        fixture=out/"fixture"
        for path,src in (("r8/frame.bin","pin-r8/frame.bin"),("on-r8/caller.o","on-r8/caller.o")):
            target=fixture/path
            target.parent.mkdir(parents=True)
            target.write_bytes((root/src).read_bytes())
        determinism(primary,build,out/"det",fixture,relinked=linked,oracle=ROOT/"build-selection/r8/oracle.o",
                    dump="frame.bin",binding="ofk_nodal_frame_r8",generated_cases=True)
    elif job=="reg":
        symbols=sp.check_output(["nm",build/BINARIES[1]],text=True).lower()
        if "ofk_nodal_" in symbols or "calc_writeallbldndoutput" in symbols:
            raise ValueError("unit test requires relinking")
        with ThreadPoolExecutor(2) as pool:
            jobs=[pool.submit(campaign,primary,build,out/m,m,relinked=linked,saved_unit=prior) for m in ("strict","fast")]
            for future in jobs:
                future.result()
    else:
        raise ValueError(job)


if __name__=="__main__":
    main(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),sys.argv[3])
