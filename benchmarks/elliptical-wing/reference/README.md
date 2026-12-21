# Benchmark 1 reference · Prandtl lifting line

[Results](../report/README.md) · [Reproduction guide](../README.md) · [Analytic constants](theory.json) · [Prepared inputs](../input/decks.tar.xz)

The reference is an ideal stationary wing with an elliptical planform and a prescribed wake. No measured dataset enters this benchmark. The r-test description points to van Garrel (2003), ECN-C-03-079, p. 29. The [team plan](../../../notes/benchmarks.md) lists the validation literature.

## Input and reference files

Both cases come from OpenFAST r-test revision `dfb039d20845b292c2df21fdf2dcbe1b1eb499b3`. Paths are relative to `deps/openfast/reg_tests/r-test/`.

| Configuration | Input |
|---|---|
| [AeroDyn driver](https://github.com/OpenFAST/r-test/tree/dfb039d20845b292c2df21fdf2dcbe1b1eb499b3/modules/aerodyn/ad_EllipticalWingInf_OLAF) | `modules/aerodyn/ad_EllipticalWingInf_OLAF/ad_driver.dvr` |
| [Coupled OpenFAST](https://github.com/OpenFAST/r-test/tree/dfb039d20845b292c2df21fdf2dcbe1b1eb499b3/glue-codes/openfast/EllipticalWing_OLAF) | `glue-codes/openfast/EllipticalWing_OLAF/EllipticalWing_OLAF.fst` |

The two cases ship identical copies of [Elliptic_Reference.csv](Elliptic_Reference.csv) and [Elliptic_NumReference40.csv](Elliptic_NumReference40.csv) under `AnalyticalResults/`. [analyze.py](../analyze.py) verifies both pairs before copying them. The first table supplies the fourth column, Gamma, for `gamma_archive_rmse`. The second preserves the numerical 40-station solution for comparison. Both tables and the original inputs come from r-test under the [Apache 2.0 license](LICENSE). [prepare.py](../prepare.py) creates the output settings, mesh variants and vortex-core controls on separate copies.

## Quantities and errors

The span is 5 m and the centre chord is 1 m. The area is πb/4, the aspect ratio is b²/S and the incoming wind is (1, 0, 0.1) m/s. With α = atan2(0.1, 1) in radians and U = √1.01 m/s, the reference lift coefficient and circulation are

$$
C_L = \frac{2\pi\alpha}{1+2/\mathrm{AR}} = 0.47653023, \qquad
\Gamma(y) = \frac{U C_L}{2}\sqrt{1-\xi^2}, \qquad \xi = 2y/b-1.
$$

- **Whole-wing lift** uses the projected force (Fz − 0.1 Fx)/U divided by ½ρU²S, with ρ = 1.225 kg/m³. Fz is `RtAeroFzh` for the driver and the negative of `RtAeroFyh` in the rotated coupled frame. The chord-weighted average of section lift omits local speed and force projection.
- **Circulation** uses trapezoidal integration over the nonuniform span. The relative L₂ error divides the norm of the difference by the norm of the analytic circulation. The separate archive RMSE interpolates the computed profile to the r-test coordinates.
- **Port agreement** compares each time series with the same-machine Fortran result. Maximum relative difference divides the peak absolute difference by the peak absolute reference value. Normalized RMSE divides RMSE by the reference standard deviation. Changed constant signals have a blank normalized RMSE. Counts include Time. The [checks table](../report/checks.csv) distinguishes equal numerical channels from byte-identical output files.
