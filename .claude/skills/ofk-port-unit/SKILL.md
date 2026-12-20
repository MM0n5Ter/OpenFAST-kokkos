---
name: ofk-port-unit
description: Port one OpenFAST Fortran unit (an API contract such as ui_seg, InducedVelocitiesAll_*, a FlowField routine) to C++/Kokkos behind its frozen Fortran interface, with L0 differential tests and the API/Regression/Performance gates. Use after ofk-analyze-unit has produced the placement note, when asked to "port X to Kokkos", "write the Kokkos kernel for X", or "add the L0 test for X".
---

# Port a unit to Kokkos behind its frozen interface

Template to copy: `examples/fortran-kokkos/`. It is verified on Kokkos 5.3.0 OpenMP: L0 206/206 bitwise, `capi_smoke` OK. On the H100: worst relative error 2.3e-18.
The rules at the Fortran↔C++ boundary are in `notes/build-kokkos-fortran.md` §6. Follow them all.
Gates: `notes/criteria.md`. Harness: `notes/harness.md`. Process, gate order and cost rules: `notes/process.md`.

## Inputs you need before writing code
- The unit's placement note (`notes/<module>-placement.md`). If it is missing, run the `ofk-analyze-unit` skill first.
- The unit card `tests/<unit>/unit.md`, with:
  - the contract (routines and signatures);
  - the declared equivalence class per output (B / R1 / R2);
  - the audit list.

## Steps (one unit = one branch = one PR)

1. **Freeze the contract.** Copy the routine signatures from the pin into the unit card. Mark intent(inout) arrays that are accumulated into, over-sized arrays ("n++"), and 1-based index arrays.
2. **L0 first (it is the oracle).**
   - Build `oracle_<unit>` from the **pin's** files with `examples/fortran-kokkos/rename_modules.py` (`X` → `X_ref`). Do not rename shared modules (`NWTC_Library`, `*_Types`).
   - Run the `nm` check (harness.md §1.4).
   - Write `tests/<unit>/l0_<routine>.f90` from `examples/fortran-kokkos/tests/l0_ui_part.f90`:
     - a fixed edge case per audit item;
     - every `select case` value;
     - sentinel tails and nonzero initial outputs;
     - non-contiguous sections;
     - then randomized cases (`OFK_L0_SEED`, `OFK_L0_CASES`, `OFK_L0_RTOL`).
   - Run it ref-vs-ref first. It must give exactly 0.
   - The class-B oracle is the pin built with **OPENMP=OFF** and its exact flags (`-fdefault-real-8 -fdefault-double-8`, per-file `-fno-trapping-math`). With OpenMP on, the Fortran's `!$OMP SIMD` reductions reorder its own sums.
   - Check L0 sensitivity by mutation: break each guard or constant by hand, and confirm L0 fails.
   - To link the pin's NWTC library: `module load openblas/0.3.28`, `-DBLA_VENDOR=OpenBLAS`. Worked example: `tests/biotsavart-direct/`.
3. **Kernel.** Follow `notes/architecture.md` §2–3:
   - Put the shared body in `src/modules/kokkos/src/<unit>/<unit>_body.hpp` (one directory per unit, named like `tests/<unit>/`; shared code in `common/`), and instantiate it in `<unit>_strict.cpp` (FMA off) and `<unit>_fast.cpp` (FMA on).
   - Select the mode at runtime with `OFK_MODE`. Strict must be class B against the Fortran on the CPU; fast must reach the declared class against strict.
   - Wrap the body in a mode namespace (ODR, architecture.md §3). Follow the CPU vectorization recipe there, and check it with `-fopt-info-vec`.
   - Measure the Fortran's own FMA spread (`l0_*_ffma`) before declaring the fast-mode bound.
   - An FMA variant must earn its place end to end: if the gain shows only in the kernel, or any L0 case exceeds the per-case claim-3 limit, keep the FMA-free variant as default (decision #15). Keep every case that exceeds a limit as a fixed, reproducible L0 case, and call an explanation plausible until it is shown.
   - Template: `src/modules/kokkos/src/biotsavart-direct/biotsavart_direct_*` and `tests/biotsavart-direct/`.
   - Both modes must be deterministic.

   Also:
   - `extern "C" ofk_<unit>_<routine>`; `ReKi` from `OPENFAST_DOUBLE_PRECISION`; `LayoutLeft` views of extent `(3,n)`.
   - Constants reproduced bit for bit. **Pass flag-dependent constants (default-kind literals such as `MINNORM`, `epsilon`-based ones) from the Fortran shim.** Do not hard-code them: OpenFAST's double build uses `-fdefault-real-8`, so `1e-4` is a double there.
   - Compile `ofk_kernels` with `-fno-math-errno -fno-trapping-math`. These are gfortran's defaults and do not change values.
   - nvcc rejects an extended lambda whose first capture of a variable is inside `if constexpr`. Capture before the branch.
   - One functor or template instantiation per regularization branch. Keep the guards literally.
   - Same per-target sum order for class B.
   - Pick the pattern from the placement note (square: `RangePolicy`; skinny: `TeamPolicy` reduce, class R1; tree: flat arrays and an explicit stack).
   - Persistent device buffers live in a per-instance handle (`type(c_ptr)` in a unit-internal Fortran type). No C++ globals per instance. Catch every exception.
4. **Shim.** In the overlay copy of the Fortran file (`src/modules/<mod>/src/<file>`). If the file is not there yet, copy it from `deps/openfast/modules/<mod>/src/` first. The overlay picks it up automatically (`notes/overlay.md`)., keep the module name and public interface, and change only the body:
   `#ifdef OPENFAST_KOKKOS` → `call ofk_<unit>_<routine>(...)`, `#else` → the original body.
5. **Run the gates** (`tools/gate.sh <unit> api|reg|perf` once it exists; until then the commands in harness.md):
   - **R1** on Serial/OpenMP (login node) and CUDA (`srun -p h100 --gres=gpu:1`; the cluster Kokkos CUDA build is sm_90);
   - **A1–A6**;
   - **R6** (`aerodyn_utest`, `ctest -R OLAF`);
   - **P2** (no CPU slowdown) and **P4** (small cases).
6. **Record** in the unit card: PASS/FAIL per ID with evidence, worst L0 error per backend, timings, and E1–E6.
7. **Record cost (money and time)** before ending every session, including sessions that end in failure: failed attempts are part of the unit's cost.
   - Name every Slurm job `ofk-<unit>-<what>`.
   - Then run:
     ```bash
     tools/cost/session_cost.py --session <id-prefix> --ledger tools/cost/ledger.csv --unit <unit> --phase port|debug \
         --note "<one line>" --gpu-h <from tools/cost/compute_hours.sh> [--human-min N]
     ```

## Toolchain on this cluster
- `module load gcc/12.3.0 cmake/3.31.12 cuda/12.3.0`.
- Kokkos 5.3.0 installs (shared, C++20) under `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/`:
  - `kokkos-5.3.0-omp` (Serial + OpenMP);
  - `kokkos-5.3.0-cuda-h100` (CUDA sm_90 + OpenMP; compile with its `bin/nvcc_wrapper`, `NVCC_WRAPPER_DEFAULT_COMPILER=g++`).
- Compile everything, CUDA included, on the login node. Only GPU *runs* need a job.
- OpenFAST builds: `tools/openfast-build.sh pin|off|omp|fomp|cuda-a100|cuda-h100 <builddir>` (login node). CUDA keeps `CMAKE_CXX_COMPILER=g++`; `kokkos_compilation(GLOBAL)` is in `src/modules/kokkos/ofk_kernels.cmake`. GPU partitions:
  - `-p h100,h200` (both sm_90; `cuda-h100` trees);
  - `-p a100` (sm_80; `cuda-a100` trees).
  - Both queues can wait hours to days. `sbatch --test-only` estimates are unreliable.
- r-test:
  - it is initialized in `deps/openfast`;
  - overlay builds use `deps/openfast/reg_tests/r-test` directly;
  - use the Python at `/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/venv-rtest` (numpy, bokeh, pyOpenFAST), plus `vtk`, which `py_ad_B1n2_OLAF` needs;
  - build trees under `opt/build/` need the symlink `opt/build/reg_tests/r-test -> deps/openfast/reg_tests/r-test`, because the pyOpenFAST tests import `driver_utilities` from `<build>/../reg_tests/r-test/modules`. It already exists.
  - compare `.outb` channel data with `tests/biotsavart-direct/cmp_outb.py`.
- The Noether `pack4` install is static and non-PIC, so it cannot go into the C-binding `.so`. Do not use it for OpenFAST.
- **Unit 2 lessons on running jobs:**
  - P2 compares against the `fomp` build (Fortran `OPENMP=ON` plus Kokkos-OpenMP), and against `openfast-pin-fomp` on the same node.
  - Never run concurrent jobs with `OMP_PROC_BIND=spread`; they pin to the same cores.
  - `bc` is not installed.
  - Every new translation unit with device arithmetic must be listed as strict or fast in `src/modules/kokkos/ofk_kernels.cmake`, because nvcc uses FMA by default.
  - R8 and claim 1 at system level need full-precision text output, not `.outb`.
- **GPU nodes are AMD EPYC, and the cluster OpenBLAS is a zen4 (AVX-512) build.**
  - The A100 nodes (EPYC 7443, Zen3) die with "Illegal instruction" in `dgemm_` on any full OpenFAST run.
  - In every GPU job script, after `module load`, put this first on the library path: `export LD_LIBRARY_PATH=/weka/scratch/jhu/zli426/zzhan381/Transformation/opt/openblas-0.3.28-portable/lib:$LD_LIBRARY_PATH`. That is our build: LP64, DYNAMIC_ARCH, Haswell baseline.
  - The login node and `med` are Intel Sapphire Rapids, so a test that passes there proves nothing about the GPU nodes' CPU side.
- **Shared source tree:** `src/` is shared by every unit in flight. Never rebuild another unit's build tree, and never let a queued job's build tree be reconfigured. Each unit uses its own build dirs.
- **Fast GPU correctness checks:** `interactive_gpu` has A100 MIG slices with no queue and a 4 h limit. Use `kokkos-5.3.0-cuda-a100` and the `*-a100` build trees (`opt/build/build-a100.sh`). It is not for timing.
- CPU timing jobs: use the `med` partition, because `interactive_cpu` caps a user at 4 CPUs. The h100 queue can wait hours, so submit GPU runs early.
- Login nodes have no GPU. GPU jobs share a PI-wide limit of 16 GPUs: check `squeue`/`stree --limits` before submitting, and use `sbatch` rather than a blocking `srun` when the group is at its limit.

- **Unit 3 lessons (device algorithms, mutation checks):**
  - Write a device algorithm generic over the execution space, with team size 1 on host backends, and give it a runtime switch that forces it on the CPU (`OFK_TC_DEVBUILD=1`). Then the whole CPU L0 tests it on the login node in seconds, before any GPU job.
  - Give every device rewrite of a host algorithm a self-check switch that runs both and compares the exact parts bit for bit (integers, copies, min/max; `OFK_TC_DEVBUILD_CHECK=1`). It turns "R2 passes" into "same structure", and it is what catches the device-only mutations: R2 alone does not.
  - Determinism without atomics: a fixed pairwise tree over team scratch (fixed team size) for float sums; integer scans for every partition and offset. Stable ranks inside a team tile come from one exclusive team scan of byte-packed `uint64` octant counts (tile <= 255).
  - Run mutation checks on a **copy** of `src/` with its own test tree (`tests/treecode/` + `examples/fortran-kokkos/`, `-DOPENFAST_SOURCE=<repo>/deps/openfast`), never on `src/` itself: another build may be reading `src/` at the same time. Template: `tests/treecode/mutate.py`.
  - Slurm stores a copy of the batch script at submission, so editing it under a *queued* job is safe; helper scripts the job calls at runtime (`run_case.sh`, `r8.py`) are not.
  - When queued jobs hold your build trees, build the new code into prefixed trees (`U3=u3d tests/treecode/build_u3.sh …`, `ov3-*`) and point job scripts at them through environment variables, not by editing paths.

- **Unit 4a lessons (host-space kernels, iterative solvers, counting without editing the oracle):**
  - To read a value the Fortran never outputs (e.g. an iteration count) **without editing the oracle**: in L0, wrap a cross-file call with `-Wl,--wrap=__<module>_MOD_<proc>` and a C forwarder (`tests/circulation-solve/afi_count.c`); for whole OpenFAST binaries (no gdb/perf here), `tests/circulation-solve/itertrace.c` puts ptrace breakpoints on a function entry and a call site (`nm`/`objdump` addresses, non-PIE). Check that traced outputs equal untraced ones.
  - Run **ref vs ref per L0 case**: the pin itself reads uninitialised memory in some corners (a wing with no control point). Gate those cases only on the outputs the pin reproduces, and say so.
  - The r-test set has degenerate cases (`ad_Sphere_OLAF`: no lifting line at all). A shim that rejects empty extents aborts there. Accept zero sizes, or keep the pin's empty loop, and add the case to L0.
  - Under nvcc, `KOKKOS_FORCEINLINE_FUNCTION` makes a helper `__host__ __device__`, and namespace-scope `constexpr` tables become "undefined in device code". For host-space-only code use a plain `inline __attribute__((always_inline))`, which is what the macro expands to under g++ (same object code, checked with `objdump`).
  - A replayed cache can be **memory-bound**. Recomputing cheap terms (a cross product) by the same expressions from the same inputs gives the same bits and halves the traffic. Check `-fopt-info-vec`: a 4-iteration `omp simd` loop of doubles got 16-byte vectors, while 8 iterations gave 32-byte ones.
  - The login node can be at load 20+ on 4 cores. Parallel timings there are meaningless: time on `med`.

- **Unit 5/S2 lessons (oracle from a routine inside a huge module, tests/tower-influence/):**
  - When the module (AeroDyn.f90) cannot be built alone, extract the routines verbatim by pin line range with a script that asserts the first and last lines (`extract_oracle.py`), rename `X` → `X_ref` only outside string literals (RoutineName goes into ErrMsg, which L0 compares), and give them reduced registry types with the pin's field names plus the real ModMesh `MeshType`.
  - `MeshCommit` wants every node in an element of one dimensionality. To test arbitrary element tables (order, subsets), commit a plain chain, then overwrite `ElemTable(ELEMENT_LINE2)%nelem` and `ElemNodes`.
  - Read every variable a search loop writes, not only the ones guarded by the minimum test: AeroDyn's `r_TowerBlade` is written by every on-element element, so the clearance uses the last one's (audit #24).
  - Keep a shim's write-back order with partial outputs on error (fatal tower strike: `TwrClrnc` up to and including the strike node, `DisturbedInflow` up to the node before it).
- **Unit 5/S5+S6 lessons (libgfortran by CPU, SP-only mutation misses, tests/mhk-loads/, tests/rotor-outputs/):**
  - A library call of the pin can sum differently per CPU (`matmul(transpose(A), x)`: Intel fused chain, AMD `fma(a3,x3,a1x1+a2x2)`). Probe the process's library once per call with exact inputs whose results differ by mode, keep the probe in one shared file (`common/ofk_matmul_t_fma.inc`, `#include`d by every shim) and run L0 on each CPU kind.
  - A rounding mutation that DP catches and SP misses (fused vs plain double sums, then rounded to float): construct the case, do not search randomly. Make the sum cancel (`c1*v1 + c2*v2` with `c2*v2 ~ -c1*v1`, ~1e-6 left) so the product's rounding reaches float precision; a float/double emulation in Python (`fractions` for the exact fma, glibc `atan2f/cosf/sinf` through `ctypes` when the operands come from libm) finds operands in seconds.
  - Allocate-on-assignment: a registry `{:}` field that the pin only ever assigns as a whole array (`m%NacDragF = matmul(...)`) is unallocated until then; a shim that passes it to C crashes. Grep the pin for whole-array assignments of every `_ofk` argument, reproduce the assignment's allocation in the shim, and let the L0 start from the init's allocation state (an L0 driver that allocates everything hides it).
  - System mutations need outputs that show last bits: the shipped ES15.8E2 text and compressed `.outb` hide them; write ES25.16E3 text in the mutation harness, and use a glue case where the loads feed back (AD-driver load outputs often read nothing).
  - Error paths at system level: an r-test driver with SeaState cannot reach AeroDyn's seabed check (SeaState's own `Z_Depth` check fails first); turn `CompSeaSt` off in the constructed case.
- **Unit 5/S4 lessons (BLAS products, batching a callee, tests/bemt-inputs/):**
  - Strict mode can keep a pin's `LAPACK_gemm` bitwise by calling `dgemm_` from C++ with the same arguments; declare it `__attribute__((weak))` so trees without BLAS still link, and fall back to Fortran if it is null. An inline FMA chain **starting from +0** (k ascending) matched OpenBLAS 0.3.28's small 3×3 kernel bit for bit on Sapphire Rapids; starting from the first product differed only in signed zeros (which `atan2` turns into ±π).
  - gfortran's inline `matmul`/`dot_product`/`sum` start from +0: `0 + (-0) = +0`. Reproduce the `+0` start; identity and −identity DCMs are the L0 case that shows it.
  - gfortran `-cpp` is traditional: no `##` pasting in Fortran macros; `#define` one name per entry point. `MHK_None` already comes from NWTC_Library; an extracted oracle that calls `LAPACK_gemm` needs `use NWTC_LAPACK`.
  - To test a shim that batches calls into another module, give the stand-in that module's non-pointwise corners (IfW `Point_FieldType` indexes by `IStart`) and warnings: otherwise the shim's guards are mutations L0 cannot see.
  - Mutation runs: copy `src/` + the test dir once, configure once, then mutate/restore one file per mutation (incremental rebuild, ~30 s each). A copy outside the repo needs `-DOPENFAST_PIN_BUILD` explicitly.
  - Copy the sources with `shutil.copy`, not `copytree`'s default `copy2`: `copy2` keeps the repo's old mtimes, so a mutant object left in the reused build tree by the previous run is "newer" and survives into the next run's unmutated baseline (shim phase: the baseline failed on a stale fast-mode object).
  - One kernel call per rotor over per-blade mesh allocations: register each blade's arrays with a tiny C call (pointers only, thread scratch; clear the table when blade 0 is registered) instead of copying or `c_loc` (needs TARGET). Make the kernel refuse an incomplete table: then a wrong-index registration falls back to the pin (a guarded, equivalent mutation, not a crash on a stale pointer).
  - Threshold and clamp branches (`x <= 0.01_ReKi`, `acos(max(-1,min(1,r)))`) are never hit exactly by random cases: emulate the pin's chain in Python (float64, numpy float32 for SP), search inputs that land on the threshold, between the ReKi and the R8 literal, or give |r| = 1 + ulp, and make them fixed cases per precision (K3/K4 mutations 47, 52, 53).
  - In a verbatim shim block that calls another shimmed routine, `#define Name Name_ofk` before the block in the L0 file keeps the overlay text unchanged.
  - A sign-of-zero mutation that random cases catch only sometimes: enumerate small exact inputs (DCMs with ±0 off-diagonals and ±1 diagonals; all arithmetic exact) in a scratch Python emulation of both orders, and make the pattern that differs a fixed L0 case (a half turn about z for the hub caught `matmul` from the first product in every run).

- **Unit 5/S3 lessons (tests/gs-influence/):**
  - A REAL exponent (`x ** (0.5_ReKi*GSBlendExp)` = `x**3.0`) stays a libm `pow` call in gfortran (gcc expands `pow(x,c)` only for c in {-1, 0, 0.5, 1, 2} without -ffast-math): call `pow`, not `x*x*x`. Check with `nm -u` on the oracle object.
  - When the pin returns early on an error (GS strike), a timing with many points can time the early return: make the timing points error-free and have the perf driver print the pin's status.
  - A tolerance guard (`EqualRealNos(den,0)`) needs a fixed case per kind with `den` between 0 and the tolerance, and a zero inflow component so a tiny deficit is not absorbed (SP: spacing at 8 is 1e-6).
  - Find the r-tests that use a feature by grepping the input **values** (`grep -rE '^\s*[12]\s+GSPotent'`), not the case names: `5MW_Land_QuadRotor_DLL_WSt_OLAF` has 12 GS members and `GSAero` on, the only case where the GS loads reach an output.
  - A channel can be computed and still be written as invalid: AeroDyn marks `BNClrnc` invalid unless tower influence is on (`AeroDyn_IO.f90:2350`). Check the channel's range in a test output (it read 0.0 everywhere) before relying on it, and turn on what the pin needs to emit it.
  - After a fatal error, `aerodyn_driver` fills the remaining `.outb` rows with the last computed row: the abort step is the first row from which every row repeats (`strike_gs.sh`), not the file size.
  - When the serial path bypasses the handle, make the L0 handle test assert that serial variants create **no** handle (`ofk_*_stats` returns 1): that turns the bypass into a checked property.

- **Unit 5/S6 lessons (tests/mhk-loads/):**
  - gfortran does not inline `matmul(transpose(A), x)`: it calls libgfortran's `_gfortran_matmul_r8`, built with `-ffast-math` and dispatched by CPU, which **fuses** `s += a*b` on FMA CPUs (vector×matrix library calls did not fuse here). Count the calls per routine with `objdump -dr <oracle.o> | grep matmul_r8`, reproduce with an explicit `Kokkos::fma` chain from +0, and let the shim probe the process's libgfortran (one 3×3 product per call) instead of assuming the CPU.
  - NaN sign/payload is not reproducible from source (x86 returns the first operand's NaN; commutative operand order is each compiler's choice): compare "both NaN" as equal, count those values separately, and say so in the card.
  - To test the shim's "error left by a ModMesh call" paths at L0, make `Transfer_Point_to_Line2` fail by setting the source mesh's `ElemTable(ELEMENT_POINT)%nelem = 0` after `MeshMapCreate` (restore it before `MeshDestroy`).

- **Unit 5/S5 lessons (tests/rotor-outputs/):**
  - libgfortran's `matmul(transpose(A), x)` (3×3, R8) sums differently per CPU: Intel (AVX2/AVX-512 kernels) a fused chain from +0; AMD EPYC 7443 (`avx128_fma3` kernel) `fma(A(3,i), x(3), (0 + A(1,i)x(1)) + (0 + A(2,i)x(2)))`; vector×matrix `matmul(v, A)` is plain on both. S6's probe (inexact product in k = 2) reports 0 on AMD; a probe with the inexact product in k = 3 tells mode 2. Measure with `tests/rotor-outputs/matmul_diag.f90` (200 000 random products against each candidate) on each CPU kind before trusting a probe.
  - Compare screen output too: `-Wl,--wrap=__nwtc_io_MOD_wrscr` plus a C hash of every message (`wrscr_capture.c`) turns `WrScr` order and text into an L0 output.
  - Park-Miller with consecutive seeds gives correlated first draws: discard a few draws per case, or the case mix (e.g. which `Wake_Mod`) collapses.
  - A routine that never calls ModMesh can be tested on reduced mesh types holding only the fields it indexes (no `MeshCreate`).

- **Unit 5/S1 second item lessons (dead-work skips proven by poison, tests/ad-wind/poison.sh):**
  - Prove a "nobody reads it" skip by poisoning, not by reading: fill exactly the values to be skipped with NaN in an instrumented copy (env-selected sets in one binary), require byte-identical outputs on every case, and run controls that poison a read slice and must change outputs; explain every control that does not change (e.g. prescribed circulation never reads the LL wind).
  - A skip changes every debugging dump that records the skipped storage, including other units' dumps: sibling harnesses comparing "all pin paths vs default" will flag it. Locate the differing bytes (layout-aware script) before excluding a dump, and exclude only that comparison.
  - A/B switches that cover two items of one unit (`OFK_ADW` = W1-W3 + wake skip) do not time either item alone: time against a tree built from the previous commit, and use a no-feature control case.
  - Jobs that cross midnight change "Date:" lines in stdout: mask them in stdout comparisons.

- **Unit wake-convection lessons (private module procedures, registry views in L0, tests/wake-convection/):**
  - Private module procedures (`FVW.f90`'s `FVW_CalcContStateDeriv` etc.) cannot be called from L0: extract them by name (assert one begin/end line each) from the pin AND from the overlay into two test modules (`extract_fvw.py`); replace a cross-unit callee with `use M, X_unused => X` plus a stand-in module.
  - Compile the registry `*_Types.f90` and `*_Views.f90` in the test tree: an SP L0 tree then needs only `openfast-pin-sp`'s NWTC library. Define `OPENFAST_DOUBLE_PRECISION` for C++ only in DP trees (`add_compile_definitions($<$<COMPILE_LANGUAGE:CXX>:...>)`) before `ofk_add_kernels()`.
  - Keep random L0 configs inside the input domain: the pin can write out of bounds outside it (`nNWPanels=0` + `WakeAtTE`, audit C28) and corrupt the heap of both sides ("corrupted size vs. prev_size" in a later `Destroy`).
  - `open(newunit=u)` gives a negative unit: test a logical, not `u > 0` (an R7 dump stayed empty).
  - A Serial-backend L0 without a Serial-only Kokkos install: a test-only `OFK_<UNIT>_HOST_EXEC=Kokkos::Serial` define for the unit's execution space.

## Never
- Edit `deps/openfast`.
- Edit a caller to make a port fit (that fails A2).
- Loosen a declared equivalence class without a sign-off in the unit card.
- Port a unit's tests in the same step as the unit (testing.md: the oracle stays one step behind).
