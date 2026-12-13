# AeroDyn SetOutParam

Job 4 analysis at overlay `6f3e066`, against frozen OpenFAST
`12fa3fc`. No implementation or L0 run is included in this analysis.

## Contract and boundary

- `AeroDyn_IO.f90:2318–2329` exposes
  `SetOutParam(OutList, p, p_AD, ErrStat, ErrMsg)`. `OutList` is an
  assumed-shape array of fixed-width `character(ChanLen)` names, with
  `ChanLen=20` and `OutStrLenM1=19` (`NWTC_Base.f90:38–39`).
- The routine reads only `p%NumOuts`, `NumBlades`, `NBlOuts`,
  `NTwOuts`, `TwrPotent`, `TwrShadow`, `DBEMT_Mod`, `MHK` and
  `NacelleDrag`. It allocates and fills `p%OutParam`. It does not
  read or modify `p_AD`, whose public argument stays in the signature.
  Each test supplies independent caller-owned rotor parameters.
  See `AeroDyn_IO.f90:2341–2603`.
- The normal caller has already set the counts and configuration.
  It calls this routine in parameter setup before all-blade-node
  setup (`AeroDyn.f90:1672–1688`). L0 accepts
  `0 <= NumOuts <= size(OutList)`, blade and tower output counts
  in 0–9, and positive blade counts. Counts that would overrun the
  input or make mask subscripts invalid are upstream validation
  cases. They do not acquire new semantics here.
- Normal allocation yields indices 0 through `NumOuts`, including
  the zero-request case. Slot 0 contains index `Time` (0), name
  `Time`, units `(s)`, sign 1. Slots 1 onward preserve input order,
  duplicates and original fixed-width spelling in `Name`.
  Initialization exposes names and units to downstream consumers,
  and runtime output uses `SignM * AllOuts(Indx)`
  (`AeroDyn_IO.f90:2560–2600`, `AeroDyn.f90:111–112,2568`).
- Lookup uses the three aligned generated tables of 1,606 entries.
  Aliases can resolve to the same output index, so the table length
  and largest output index differ (`AeroDyn_IO_Params.f90:1590,1889,2091,2293`).
  Keep that table source of truth. The all-blade-node selector
  `BldNdOuts_SetOutParam` is a separate unit.
- `FindValidChannelIndx` uppercases a temporary string and searches
  its first 19 characters. Initial `-` or `_` is removed before
  lookup and sets the sign to -1. Initial `m` or `M` first gets a
  full lookup, then a lookup without the prefix on a miss. The pinned
  AeroDyn table has no canonical M-leading name, so the first-hit
  branch is a shared helper contract rather than a reachable case
  for this table (`NWTC_Num.f90:2437–2480`).

| Channel result | Indx | Units | SignM | Effect on diagnostics |
| --- | --- | --- | --- | --- |
| Known and enabled | Generated index | Generated units | Lookup sign | None |
| Known and disabled for this configuration | 0 | INVALID | 0 | None |
| Unknown | 0 | INVALID | 0 | Append a fatal message and continue processing the list |

These are executable behaviors. The nearby warning comment does not
match the unknown-channel branch. `ErrStat` and `ErrMsg` are reset
on entry. The unknown-channel message includes the original requested
name, and repeated errors accumulate in request order with newline
and fixed-length buffer semantics (`AeroDyn_IO.f90:2341–2344,2577–2600`,
`NWTC_Base.f90:92–109`). Passing an already allocated `OutParam`
exercises the allocation-error path at `AeroDyn_IO.f90:2560–2564`.
State remains on the host. This is initialization work over a channel
list, with no wake-scale kernel, device transfer or fusion candidate.

## L0 plan

Use a renamed oracle compiled from the pinned file. Share
`AeroDyn_Types`, the generated tables and NWTC with the candidate.
Link both into the same test harness and call them with independent
copies of each fixture. The test reports the case name, request index,
field and first differing value.

| L0 case | Stimulus and checks |
| --- | --- |
| `empty_time_slot` | Empty request list and `NumOuts=0`. Verify allocation bounds 0:0, complete time slot, success and cleared diagnostic sentinels. |
| `ordered_aliases_duplicates` | Request `B1AeroFx`, `B1FldFx`, then a duplicate and a different channel. Assert alias indices match and slots keep original spelling, order and units as reported by the oracle. |
| `case_sign_and_width` | Use `B1Azimuth` in mixed case and with each of `-`, `_`, `m`, `M`. Include trailing padding, a leading blank, a blank token, a bare prefix and a doubled prefix. Include malformed long tokens at the 19/20-character search boundary. Request `Time` explicitly to distinguish a lookup token from the implicit slot. |
| `tower_influence_mask` | Request `B1N1Clrnc` with both switches off, potential only, shadow only, and both on. Disable clearance only when both are off. Keep the blade and node enabled for this check. |
| `dbemt_mask` | Request `DBEMTau1` for modes off, 1, 2 and 3. Check the disabled record and enabled controls. |
| `mhk_drag_matrix` | Cross MHK enabled/disabled with nacelle drag enabled/disabled. Request `HbFbx`, `B1N1Fbn`, `TwN1Fbx`, `NcFbx`, `NcFdx` and `NcFxi` with the relevant nodes enabled. Nacelle total loads are masked only when both flags are off. |
| `tower_node_bounds` | Use `NTwOuts=0,1,8,9` with `TwN1VRel`, `TwN2VRel`, `TwN9VRel` and a representative load. Check the last enabled slot and first disabled slot where each exists. |
| `blade_and_node_bounds` | Cross blade counts 1, 2, 3 and a synthetic 4 at this routine boundary with node counts 0, 1, 8 and 9. Use `B1Azimuth` and `B3Azimuth` to distinguish blade-wide channels from `B1N1Alpha`, `B1N9Alpha` and `B3N1Alpha`. Check combined masks and ensure the 4-blade fixture does not imply a fourth table slot. |
| `disabled_vs_unknown` | Mix enabled, signed-but-disabled, and two distinct unknown tokens, with a valid token after the first unknown. Check status, the complete accumulated message in order, and all slots. Repeat with a short diagnostic buffer to exercise truncation. |
| `prefix_only_count` | Use `NumOuts < size(OutList)` with an unknown token in the unused tail. Check that the tail creates neither an output slot nor a diagnostic. |
| `allocation_and_isolation` | Call with preallocated `OutParam` and compare the fatal message and preserved entries. Reset/deallocate the array before a normal retry. Interleave calls for two fresh rotors with distinct masks, then recheck the first rotor. |
| `generated_table_sweep` | Feed all 1,606 names through the oracle and candidate with an all-enabled fixture, then across switch and count fixtures above. Compare per entry and ensure a change to any table/index/units mapping is detectable. |
| `seeded_mixed_lists` | Seeds 1 and 7, 200 fixtures each, with randomized valid counts, flags, table names, duplicates, signs and unknown tokens. Keep fixed cases for branch reachability. |

Mask reference: `AeroDyn_IO.f90:2351–2420` for feature switches and
`2423–2550` for tower, blade and blade-node bounds.

## Acceptance

1. Class B exact comparison of status, every character of the
   fixed-length diagnostic, allocation state and bounds, and every
   `Indx`, `Name`, `Units`, `SignM` field. Compare characters
   including padding, and compare fields rather than derived-type
   memory padding. Verify input strings, configuration and `p_AD`
   remain unchanged. Require zero mismatches.
2. Run the fixed and seeded cases with matched GNU CPU configurations
   in Serial R4/R8 and OpenMP R8. Use a bounds-checking build as an
   extra check on supported count edges. Audit gcov sites against
   the masks, channel classification and allocation-error paths.
   Exercise mutation sensitivity for a mask, prefix, table index or
   units, and diagnostic severity. The shared M-leading-name hit,
   allocator exhaustion and out-of-contract counts are documented
   separately from the unit's reachable branches.
3. At integration, prove the OFF fallback and unchanged Fortran
   entry point, compare saved channel headers and units, and run
   the applicable AeroDyn and full Phase 3 regressions. The L0
   scope excludes VTK, ADI lifecycle and `BldNdOuts_SetOutParam`.
   Local L0 success cannot close those other units.
