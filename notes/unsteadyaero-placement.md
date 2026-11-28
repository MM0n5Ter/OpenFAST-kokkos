# UnsteadyAero placement and interface contract

Written 2026-11-28 against `deps/openfast` at `12fa3fc671502a40f1071d323c4dbfb522e29b3f`. The project checkout starts at `46ebb5d355afeef91d62b859bb83d76883e8720f`. References below are to the frozen upstream unless explicitly labelled **overlay**.

## Production boundary

UA can run independently through the original single-airfoil driver. Each station owns a history. Calls at successive times for that station must preserve order, even when a solver evaluates the same time more than once. BEMT enables shed effects and FVW disables them.

The double-precision overlay keeps the public Fortran entries. For models 2/3 it dispatches attached flow, separation lags, vortex response, discrete transitions and force coefficients to C++. Models 4/5/6 dispatch their state derivatives and loads. Model 7 dispatches pitch-rate history, effective angles, stall activation and loads. The steady/disabled path, AirfoilInfo lookups, registry storage, time integration orchestration and error/I/O behavior use the pinned Fortran.

AeroDyn passes one blade station per call. Its production path runs the shared numerical body on the CPU. Independent records for the same calculation can also be passed to a Kokkos parallel loop. That batch API takes host input and output buffers and performs synchronous copies. It is exercised on the device explicitly. Ordinary AeroDyn calls do not collect station batches. A device-resident end-to-end step would require a different call site and separately measured data lifetime/transfer costs. [Testing and results](../tests/unsteadyaero/unit.md)

## 1. Anatomy of a UA step and its callers

### Standalone driver

`modules/aerodyn/src/UnsteadyAero_Driver.f90:103-107` initializes AirfoilInfo and UA. Its prescribed-angle loop at `:225-251` does:

```text
read/construct the input history and associated times
  -> UA_CalcOutput at t, using the existing states
  -> write/store the outputs at t
  -> UA_UpdateStates, advancing the states to t + dt
```

`UA_UpdateStates` takes an array of input samples **and their times**, not just a single current angle (`UnsteadyAero.f90:2332-2353`). Preserve the original driver's order; changing to update-before-output introduces a one-step shift. The driver's `UA_End` call is at `UnsteadyAero_Driver.f90:279-280`.

For one node and blade in the prescribed-angle driver there is one `CalcOutput` and one `UpdateStates` per loop iteration. This is a driver fact, not a universal framework call count: callers can re-evaluate outputs and copy states.

### Module calls

```text
UA_Init (UnsteadyAero.f90:1103)
  -> validate input and AirfoilInfo, set parameters, initialize state and output storage
UA_CalcOutput (:3439)
  -> normalize/guard inputs, AirfoilInfo lookups, selected UA model, output coefficients
UA_UpdateStates (:2332)
  -> input interpolation and guards
  -> models 2/3: UA_UpdateDiscOtherState (:2060)
       -> ComputeKelvinChain (:327), lookup/exponential helpers, discrete history updates
  -> continuous models: steady initialization + RK4/AB4/ABM4/BDF2
       -> UA_CalcContStateDeriv (:2658), AirfoilInfo, small state vector
UA_End (:4145)
  -> close UA's output file; generated Destroy routines handle allocated objects
```

The RK4 path contains four derivative stages (`:2960-3051`); AB4/ABM4 have startup/history logic, and BDF2 has a solve/Jacobian (`:3066-3434`). Counting each method's actual derivative/lookup work belongs in a future measured performance study, not in this baseline claim.

### Existing callers that must keep working

| Caller | Boundary and evidence |
|---|---|
| Standalone UA driver | `UnsteadyAero_Driver.f90:107,242,250,279`: init, outputs, updates and end |
| BEMT | `BEMT.f90:685,985,1359`: main lifecycle; `:1459,1776`: initialization for linearization and state derivative |
| FVW/OLAF | `FVW.f90:1702,1810,1859,1863`: UA wrappers; current **overlay** counterparts are `src/modules/aerodyn/src/FVW.f90:1706,1814,1863,1867` |

BEMT sets `ShedEffect=.true.` (`BEMT.f90:146`); the current **overlay** FVW sets it `.false.` (`src/modules/aerodyn/src/FVW.f90:1700`) because shed-vorticity effects are already supplied by the vortex model. A UA-only test must exercise both settings before claiming the two integrations equivalent.

## 2. Dimensions and workload

- Framework state is indexed by node and blade: `i` is the node and `j` the blade (`UnsteadyAero.f90:2337-2338`). Let `N = nNodesPerBlade * numBlades`.
- The standalone driver initially uses one node and blade. A full rotor may have, for example, 3 blades and 50 nodes: `N=150`. This is an illustrative size, not a measured performance case.
- Per-node model arithmetic and lookup work are bounded independently of the OLAF wake size. A simulation has `K` causally ordered time steps, giving roughly O(K*N) UA work with model/integrator-dependent constants.
- Continuous element storage has seven declared state slots (`UnsteadyAero_Registry.txt:111-112`); this does not mean every model has seven active physical states. Preserve each model's actual initialized/active-state semantics.
- The inventory script is OLAF-oriented. `kernel-inventory.py --md .../UnsteadyAero.f90` reports no wake-scale loops and HOST hints throughout. It does not recognize all node/blade dimensions; the explicit node/blade analysis above is the correction. The shared scanner is unchanged in this milestone.

## 3. CPU/GPU boundary and state ownership

AeroDyn owns its station state on the host. Ordinary public calls pass a single record to the CPU body. An explicit device batch copies its records to the selected Kokkos execution space and copies results back before returning. These experimental batches reuse the common process runtime and allocate temporary buffers per call.

| Routine group | Initial placement | Criteria L1-L4 and reason |
|---|---|---|
| Init, reinit, validation, output setup and file I/O | HOST | Not large per-step work; allocation, validation and I/O stay with the Fortran framework |
| `UA_CalcOutput`, `UA_UpdateStates`, `ComputeKelvinChain` | HOST | Per-node work, not wake-scale; calls host AirfoilInfo; state is host-owned; one station per public call with host airfoil data |
| `UA_CalcContStateDeriv` and time integrators | HOST | Small per-node state vectors; causal stages/history and host lookups; BDF2 uses LAPACK |
| Scalar helpers (`Get_ExpEqn`, `Get_f`, `Get_Tu`, BV helpers) | HOST | Tiny calls with no batch boundary; a launch per helper has no established benefit |
| A batch of prepared station records | Implemented through Kokkos | Explicit caller supplies the records. Collecting them in BEMT/FVW and making them resident would change the integration boundary. |

The `criteria.md` L gates currently express OLAF wake dimensions. This note applies their intent to UA, without changing the global criteria or declaring UA's small work GPU-ready. The L0/driver gate is useful regardless of future placement.

State ownership remains in the existing registry types: `x`, `xd`, `OtherState`, and `m`. In particular `UA_CalcOutput` has `misc intent(inout)` (`:3454`), so output evaluation can modify workspace/warning state even though `x/xd/OtherState` are input-only there. Use separate instances on the reference and test sides. Do not alias their allocatable components with pointer assignment.

A future state-owning port must account for generated `UA_Copy*`, pack/unpack/checkpoint operations, reinitialization, and framework restore/re-evaluation paths (A6/A7). Copying a process-local C++ handle through registry state is not an acceptable shortcut.

## 4. Numerical boundaries

The model kernels are in src/modules/kokkos/src/unsteadyaero. Each takes explicit station records. The AeroDyn overlay supplies airfoil table results, selected host math values and state in the same order as the pin; it handles warnings and partial outputs before returning. Independent batches have separate inputs and outputs and no per-instance global storage. For meaningful timing, keep all allocations and both transfers inside the measured batch call.

## 5. Fusion candidates and boundaries

| ID | Candidate | Legality / status |
|---|---|---|
| UA-F1 | Arithmetic inside one selected per-node routine | Potential B if evaluation order, branches and observable outputs are unchanged; implemented per model as recorded above |
| UA-F2 | Batch independent nodes with private temporary storage | Potential B per node; requires demonstrated independence of AirfoilInfo calls, `m` workspace, warnings and shared output buffers |
| UA-F3 | Cache AirfoilInfo results | DEFERRED; cache key must include every observable lookup input (`Re`, `UserProp`, angle, model/parameters), errors and table identity/content; no blanket cross-step reuse |

Do not fuse `UA_CalcOutput` with `UA_UpdateStates`: their ordering and re-evaluation are public API behavior. Do not parallelize different times of one history. Do not fuse across another team's BEMT/FVW boundary. Do not silently replace AirfoilInfo's interpolation or model selection.

## 6. Audit list and L0 mapping

Case IDs below are requirements for the harness; a case is **pending** until the unit card has an executed result and evidence. Baseline-vs-baseline success verifies the harness, not a new implementation.

| ID | Trap / evidence | Required case |
|---|---|---|
| UA-A1 | Initialization allocates/initializes output storage but does not calculate the physical output (`:1118-1119`) | `first_step` calls `CalcOutput` explicitly |
| UA-A2 | Output at t precedes update to t+dt (`UnsteadyAero_Driver.f90:242-250`) | `model2_history`, `model3_history`; preserve sample/time alignment |
| UA-A3 | Both input samples and their times drive interpolation (`:2376`) | `nonuniform_input_times`; log the full input history |
| UA-A4 | FirstPass and models 2/3 step-zero behavior (`:2389,2500,2512`) | `first_step`, `reinit` |
| UA-A5 | `UA_fixInputs` protects low relative speed (`:4308-4328`); output and update call it | `zero_speed`, `near_zero_speed` |
| UA-A6 | Angles are radians inside UA, rates rad/s (`UnsteadyAero_Registry.txt:217,221`); driver input formats may use degrees | `unit_conversion` with explicit units in fixtures |
| UA-A7 | BEMT/FVW use different shed-effect settings | `shed_effect_on`, `shed_effect_off` |
| UA-A8 | Lookup and fitted-curve branches differ (`:585-649`) | `lookup_true`, `lookup_false`; public initialization rejects FLookup=false at the pin |
| UA-A9 | Node/blade state must be private; CalcOutput changes `m` | `multi_instance`, `state_restore`, `ref_repeat` |
| UA-A10 | Model selection has more branches than the two supplied regression cases (`:1492`) | `invalid_model`; record untested valid models explicitly |
| UA-A11 | Discrete activation/clamp thresholds can change a trajectory | `threshold_history`; evaluate both sides of selected thresholds |
| UA-A12 | Generated Copy/Destroy operations own allocatable state; `UA_End` only closes the file (`:4145-4159`) | `reinit`, `state_restore`, repeated-run leak checks |
| UA-A13 | Default-kind constants depend on compiler flags | `precision_metadata`; preserve flags and pass affected constants at any later C++ boundary |
| UA-A14 | Tolerant/quantized file comparison alone cannot establish bitwise internal agreement | full-precision `model2_history`/`model3_history` L0 outputs and state; separately run upstream r-test |

`scripts/literal-kinds.py` reports 13 non-single-exact default-kind literals in this file: `:1820,1915-1920,2135,2144,2159,3817,3819,3821`. This is an inventory, not a claim that those lines are all reached by UAMod 2/3. Preserve the actual compiler/precision configuration and test the branches declared in scope.

## 7. Harness and hand-off

Build the original `UnsteadyAero` twice with distinct module names and distinct Fortran module-output directories; shared `UnsteadyAero_Types`, AirfoilInfo and NWTC dependencies stay unchanged. Initialize independent states/workspace for each side. Before a production overlay exists, this is a ref-vs-ref harness and must be labelled as such.

Start with the pinned `ua_redfreq` cases (`UA2.dvr`, `UA3.dvr`), then the public-entry-point L0 histories and audit cases. Do not substitute `ctest -R OLAF` for UA coverage. Later integration checks must exercise both BEMT and FVW **with UA enabled**, plus relevant linearization/state-derivative behavior if that remains in the module's declared scope.

Execution results and remaining gates are recorded in [the unit card](../tests/unsteadyaero/unit.md).
