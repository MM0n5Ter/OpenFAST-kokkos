# Benchmark 2 · Flow past a cylinder

[Four-page PDF](../benchmark_cylinder.pdf) · [Results](report/README.md) · [Reference data](reference/README.md) · [Timings](perf/perf.csv)

This is the local CPU run for Job 4. The report follows the elliptical-wing presentation from main at 839177d and the reproducible data layout of Benchmark 3 at bff1d10. The merged-tree gate and GPU configurations remain open. This test has no OLAF wake or VTK requirement.

## Rebuild the report without running OpenFAST

Start in this directory and use Python 3.12 with NumPy and Matplotlib. The recorded analysis used NumPy 2.5.5 and Matplotlib 3.11.2. Only re-extraction from the external report needs PyMuPDF (2.3).

```sh
sha256sum -c archives.sha256
work=$(mktemp -d)
for a in runs/*.tar.xz; do tar -xf "$a" -C "$work"; done
python render.py "$work"
```

Each archive contains a configuration directory with the complete input tree, case definitions, SHA-256 manifest and 39 run directories. Each directory contains cmd.txt, return code, raw stdout, output files and timing. The input manifest digest is `6126b3340ba8f7a640e1ea65c2f19e5db428226cd68e0faf06730131615f4b2b`. In archived cmd.txt files, PIN and PORT replace machine-specific executable roots. Input files, outputs, logs and timings retain their recorded bytes. A fresh run uses the provided executable roots.

## Reproduce the solver runs

The original is OpenFAST 12fa3fc671502a40f1071d323c4dbfb522e29b3f with r-test dfb039d20845b292c2df21fdf2dcbe1b1eb499b3. The port uses codex/nodal-main 7334d6212edef1f8e77091531919988374294658 with uncommitted changes through the nodal frame unit. The commit alone cannot reconstruct this overlay. [Source hashes](input/overlay.sha256) identify the local src tree. Executable hashes are in each cmd.txt.

Both builds used Windows x64, GCC 16.2, double precision, Release Fortran -O3 and OPENMP=OFF for Fortran. The port uses the build-nd5 configuration with Kokkos OpenMP, C++ -O3 -DNDEBUG, OFK_FAST_FMA=ON, OFK_FAST_HOST_FLAGS=-march=x86-64-v3 and OFK_FAST_VECTOR_LIBM=OFF. The incremental binaries are under build-nodal-frame/system/linked. The original came from openfast-pin-r8. Set PIN and PORT to build roots containing modules/aerodyn/aerodyn_driver and glue-codes/openfast/openfast. The Windows run added toolchain/ucrt64/bin to PATH using --runtime-bin. Use native paths appropriate for the Python interpreter.

```sh
tar -xf input/decks.tar.xz -C "$work"
python run.py "$work/input" "$work/new" "$PIN" "$PORT" --cpu "Intel Core Ultra 7 255H" --runtime-bin "$UCRT_BIN"
python render.py "$work/new"
```

Substitute the actual CPU model when changing hardware. Omit --runtime-bin when libraries are already available. To generate fresh inputs, use `python prepare.py "$RTEST" "$work/fresh"` with the pinned reg_tests/r-test directory. Archived inputs are authoritative for line endings. Run directories must be new. The runner rotates configuration order and verifies each copied input before and after execution. The analyzer checks exit status, tower mode in active cases, time grids, channel names, units, finite output and the analytic field.

## Geometry and processing

* **Field** · ad_5MW_GSPotent supplies the driver template. A single stationary vertical blade uses sweep offsets as lateral probes in a uniform 90 m tower segment. The hub is at 60 m and the tower radius is 1 m. Each overhang sets x. VDisxi and VDisyi sample the inertial velocity at the last recorded step. The grid spans ±4 radii in steps of 0.25 with r ≤ 1.01 omitted. TwrPotent=1, TwrShadow=0, induction and unsteady aerodynamics off. In radius units the total velocity divided by inflow speed is (1 + (y² − x²)/r⁴, −2xy/r⁴).
* **Rotor** · UAE_Dnwind_YRamp_WSt supplies the coupled model. Use steady wind, zero shear and yaw, fixed 72 rpm, 3.4° cone, 4.815° collective plus −1.815° tip twist, BEM, UA_Mod=3 and DBEMT_Mod=0. ServoDyn and structural degrees of freedom are off. The physical tower has diameters 0.6096 and 0.4064 m joined from z=3.4 to 3.9 m. TwrPotent=0 throughout. Compare TwrShadow=0, 1 and 2 with Cd=1 and TI=0.10. AeroDyn disables unsteady aerodynamics at constant-polar node 3 on both blades.
* **Loads** · Use AeroDyn chord-normal Cn from blade 1. Linear interpolation between nodes 9 and 10 uses radii 0.432 + 1.91495 and 0.432 + 2.11605 m to reach 0.47 × 5.029 m. Each 5 s simulation spans six revolutions at 0.002 s steps. Interpolate on unwrapped azimuth, then average turns 4–6 on the measured grid.

[Additional OpenMP tower dispatch check](staged/README.md) · [Per-case call counts](staged/active.csv)
