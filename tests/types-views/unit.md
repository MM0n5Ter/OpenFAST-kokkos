# Type views (infrastructure, not a ported unit)

Design and usage: [notes/types-views.md](../../notes/types-views.md). Generator: `tools/ofk-registry/`. Base at `b436339`, pin `12fa3fc`.

## What is tested

`ofk_types_views_test` is built inside the OpenFAST tree by the overlay and links the product's own `*_Types` modules. For every field of every generated type, Fortran allocates it (lower bound 0 on the first dimension, extents 2, 3, 2, ...) and fills a pattern, C++ reads it through the view and writes a second pattern, and Fortran checks what C++ wrote. For nested types and arrays of types, C++ must return the address Fortran took of the field or of the last element. The `MeshType` view is tested by hand on a three-node mesh. `OFK_VIEWS_BOUNDS_CHECK` is on.

## Results (2026-12-15, login node, GNU 12.3, Kokkos 5.3.0 OpenMP)

| Check | Result |
|---|---|
| Round trip, double precision (`tools/openfast-build.sh omp`) | **PASS**: 140 types, 1,541 fields and `MeshType`, 0 failures |
| Round trip, single precision (`omp` with `-DDOUBLE_PRECISION=OFF`) | **PASS**: same counts, 0 failures. `ReKi` is 4 bytes on both sides |
| Generated files are fresh (`regen.sh --check`, ctest `ofk_types_views_regen`) | PASS |
| Mutation M1: two members of a C++ record swapped | killed (the test crashes) |
| Mutation M2: Fortran reports the last element's address as the base | killed (`T_Sgmt%Points`, then abort on the bounds check) |
| Mutation M3: Fortran reports a lower bound off by one | killed (2 failures) |
| Full `omp` build with the views in `nwtclibs`, `basicaerolib`, `aeroacousticslib`, `aerodynlib`, `adilib`, `aerodyn_driver_subs` | builds |
| ctest `^ad_\|^ua_\|utest\|OLAF$\|UA4\|UA6\|ofk_types` on that build | 33 of 34 pass. `py_ad_B1n2_OLAF` fails on `import driver_utilities`: the known build-directory path problem of `notes/overlay.md` §4.3, not the views |
| `off` configuration | configures with no view file in any target (gate A5 is not affected) |

The rows above are the state at `5629f42`, before any routine used a view. Since then unit `ad-glue` uses them and added to the base: the `alloc` flag (`allocated()` is Fortran's, also true for an empty array; `has_data()`), `<field>_handle()`, `ArrOf::handle(i)`, a hand-written `OutParmType` view and the link anchors. The round-trip test covers these (`test_outparm`, `test_alloc` in `main.f90`) and passes with the same counts in double and single precision; see `tests/ad-glue/unit.md`.

## Not tested

- CUDA configurations (the views are host code; no device code is involved).
- Compilers other than GNU 12.3.
- Non-contiguous pointer fields (`has_data()` false by design; no case constructs one).
- Performance of building a view in isolation. Whole-run timing of the first user is in `tests/ad-glue/unit.md` (P2).
