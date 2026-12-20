"""Windows incremental gates for AD_SetVTKSurface against the SIMD checkpoint."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/"aerodyn-set-cant-angle"))
from system_cant import BINARIES, DRIVER, build_parts, campaign, compare, determinism, exports, link


def main(primary, root, job, *, blade=False, radius=False, scalars=False, bemt_radius=False, loads=False, wind_power=False, buoyancy=False, velocity=False, induced=False, kinematics=False, summary=False, angles=False, clearance=False):
    repo = HERE.parents[1]
    if clearance:
        prior = repo/"build-output-angles/system"
        caller = root/"on-r8/l0_clearance.f90"
        dump, binding, routine = "clearance.bin", "ofk_output_clearance_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif angles:
        prior = repo/"build-rotor-summary/system"
        caller = root/"on-r8/l0_angles.f90"
        dump, binding, routine = "angles.bin", "ofk_output_angles_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif summary:
        prior = repo/"build-section-kinematics/system"
        caller = root/"on-r8/l0_summary.f90"
        dump, binding, routine = "summary.bin", "ofk_output_rotor_summary_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif kinematics:
        prior = repo/"build-induced-velocity/system"
        caller = root/"on-r8/l0_kinematics.f90"
        dump, binding, routine = "kinematics.bin", "ofk_output_kinematics_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif induced:
        prior = repo/"build-node-velocities/system"
        caller = root/"on-r8/l0_induced.f90"
        dump, binding, routine = "induced.bin", "ofk_output_induced_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif velocity:
        prior = repo/"build-buoyancy-loads/system"
        caller = root/"on-r8/l0_velocity.f90"
        dump, binding, routine = "velocity.bin", "ofk_output_blade_velocity_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif buoyancy:
        prior = repo/"build-hub-wind-power/system"
        caller = root/"on-r8/l0_buoyancy.f90"
        dump, binding, routine = "buoyancy.bin", "ofk_output_loads_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif wind_power:
        prior = repo/"build-rotor-loads/system"
        caller = root/"on-r8/l0_power.f90"
        dump, binding, routine = "power.bin", "ofk_output_blade_power_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif loads:
        prior = repo/"build-bemt-radius-simd/system"
        caller = root/"on-r8/l0_loads.f90"
        dump, binding, routine = "loads.bin", "ofk_output_loads_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif bemt_radius:
        prior = repo/"build-rotor-scalars/system"
        caller = root/"on-r8/l0_bemt_radius.f90"
        dump, binding, routine = "radius.bin", "ofk_output_bemt_radius_r8", "aerodyn_io_mod_calc_writeoutput"
        radius = True
    elif scalars:
        prior = repo/"build-radius/system"
        caller = HERE.parent/"aerodyn-rotor-scalars/l0_scalars.f90"
        dump, binding, routine = "scalars.bin", "ofk_output_speed_r8", "calc_omega"
        radius = True
    elif radius:
        prior = repo/"build-blade-inputs/system"
        caller = HERE.parent/"aerodyn-calc-max-radius/l0_radius.f90"
        dump, binding, routine = "radius.bin", "ofk_output_radius_r8", "calc_maxradius"
    elif blade:
        prior = repo/"build-tower/system"
        caller = HERE.parent/"aerodyn-read-blade-inputs/l0_blade.f90"
        dump, binding, routine = "blade.bin", "ofk_blade_angles_r8", "readbladeinputs"
    else:
        prior = repo/"build-cant-simd/system"
        caller = HERE/"l0_tower.f90"
        dump, binding, routine = "radii.bin", "ofk_vtk_tower_r8", "ad_setvtksurface"
    build = repo/"build-nd5"
    out = root/"system"
    linked = out/"linked"
    saved = primary/"build-vtk-port/r8-on"
    if job=="link":
        link(build, prior/"linked", root/"on-r8", linked, [DRIVER, *BINARIES[2:]], tower=not (blade or radius), blade=blade, radius=radius)
        link(repo/"build-vtk/fomp", prior/"omp", root/"on-omp", out/"omp", [DRIVER], tower=not (blade or radius), blade=blade, radius=radius)
    elif job=="exports":
        for dll in BINARIES[3:]:
            compare(exports, prior/"linked"/dll, linked/dll)
    elif job=="reg":
        symbols = sp.check_output(["nm", build/BINARIES[1]], text=True).lower()
        if velocity and "ofk_output_tower_velocity_r8" in symbols:
            raise ValueError("tower velocity binding in OFF build")
        if wind_power and "ofk_output_hub_wind_r8" in symbols:
            raise ValueError("test requires hub wind relinking")
        if scalars and ("calc_chi0" in symbols or "ofk_output_skew_r8" in symbols):
            raise ValueError("test requires skew relinking")
        if binding in symbols or routine in symbols:
            raise ValueError("test requires relinking")
        with ThreadPoolExecutor(2) as pool:
            jobs = [pool.submit(campaign, primary, build, out/mode, mode,
                                relinked=linked, saved_unit=prior) for mode in ("strict", "fast")]
            for future in jobs:
                future.result()
    elif job=="det":
        _, fc, flags, _ = build_parts(primary.parent/"openfast-pin-r8")
        sp.run([fc, "-I", root/"on-r8", "-I", saved, *flags, "-O0", "-fcheck=all",
                "-c", caller, "-o", "caller.o"], cwd=root/"on-r8", check=True)
        fixture = out/"fixture"
        (fixture/"r8").mkdir(parents=True)
        (fixture/"on-r8").mkdir()
        (fixture/"r8"/dump).write_bytes((root/"pin-r8"/dump).read_bytes())
        (fixture/"on-r8/caller.o").write_bytes((root/"on-r8/caller.o").read_bytes())
        determinism(primary, build, out/"det", fixture, relinked=linked, oracle=saved/"oracle.o",
                    dump=dump, binding=binding, generated_cases=True)
    else:
        raise ValueError(job)


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), sys.argv[3], blade="--blade" in sys.argv[4:], radius="--radius" in sys.argv[4:], scalars="--scalars" in sys.argv[4:], bemt_radius="--bemt-radius" in sys.argv[4:], loads="--loads" in sys.argv[4:], wind_power="--wind-power" in sys.argv[4:], buoyancy="--buoyancy" in sys.argv[4:], velocity="--velocity" in sys.argv[4:], induced="--induced" in sys.argv[4:], kinematics="--kinematics" in sys.argv[4:], summary="--summary" in sys.argv[4:], angles="--angles" in sys.argv[4:], clearance="--clearance" in sys.argv[4:])
