# BAR rotor comparison

**None of the cases in [Shaler et al. (2023), Tables 1, 6 and 7](https://wes.copernicus.org/articles/8/383/2023/) matches this benchmark.** For each wake size, compare the port with the pinned OpenFAST build running the same inputs. This tests numerical agreement and runtime. Comparing loads directly with the paper would also measure differences in rotor geometry, structural response and wind shear.

| Setting | [Pinned AeroDyn driver](https://github.com/OpenFAST/r-test/blob/dfb039d20845b292c2df21fdf2dcbe1b1eb499b3/modules/aerodyn/ad_BAR_OLAF/ad_driver.dvr) | Shaler et al. model comparison |
|---|---|---|
| Rotor | BAR_00, three blades, upwind (−7 m overhang) | BAR-DRC, three blades, downwind |
| Hub height and maximum chord | 140.825 m and [5.339 m](https://github.com/OpenFAST/r-test/blob/dfb039d20845b292c2df21fdf2dcbe1b1eb499b3/modules/aerodyn/BAR_Baseline/OpenFAST_BAR_00_AeroDyn_blade.dat) | 140.09 m and 4.74 m |
| Steady wind at zero yaw | 8 m/s at 140 m, shear exponent 0.60 | 8 m/s at hub height, shear exponents from 0 to 0.20 |
| Motion | Prescribed motion, 6 rpm and 0° pitch | ElastoDyn structural response with fixed rotor speed and pitch |

The [wake sweep](../../bar/prepare.py) retains these rotor and wind settings. Its short runs include startup. The paper's uniform-wind convergence study used 10-minute records after the initial transient (§2.3). Rotor power and thrust are common quantities, but the published averages cannot serve as numerical targets here. The [authors' data and scripts](https://github.com/kshaler4/OLAFValidation) and [Zenodo archive](https://doi.org/10.5281/zenodo.7697586) document the separate study.
