# Phase VI simulation

This case compares a rigid, two-bladed upwind rotor with the [Sequence S tunnel measurements](../reference/phase-vi/README.md). The [pinned power-curve case](https://github.com/OpenFAST/r-test/tree/dfb039d20845b292c2df21fdf2dcbe1b1eb499b3/glue-codes/openfast/UAE_Upwind_Rigid_WRamp_PwrCurve) uses steady blade-element momentum theory at zero yaw, 71.9 rpm and 1.246 kg/m³. Dynamic inflow, unsteady airfoil aerodynamics and tower influence are disabled. Differences from the tunnel include those model assumptions and variations in the actual speed, pitch and density. We compare by nominal wind speed without fitting or rescaling the loads.

## Two wind histories

- **Ramp** preserves the regression case's wind and time settings. After 5 s at 5 m/s, wind increases to 25 m/s at 25 s. The CSV retains all 201 instantaneous outputs from 5 to 25 s at 0.1 s intervals.
- **Plateaus** approximates the fixed-speed tunnel runs. Each integer speed from 5 to 25 m/s lasts 4 s, with 1 s linear transitions. For each speed, the CSV records the end time and the mean over the last three revolutions (180 / 71.9 s). The extractor linearly interpolates the window boundaries and uses trapezoidal integration on the 0.04 s output grid. The three-turn average reduces the influence of blade azimuth on the single-blade root loads. Each tunnel campaign lasted 30 s.

Both use a 0.004 s solution step. The preparer adds two diagnostic moment channels and requests text and uncompressed binary outputs. The extractor reads the double-precision `.outb` (file ID 3) because [OpenFAST rounds text values to single precision](https://github.com/OpenFAST/openfast/blob/12fa3fc671502a40f1071d323c4dbfb522e29b3f/modules/openfast-library/src/FAST_Subs.f90#L5500).

## Measured quantities

| CSV column | OpenFAST calculation | Tunnel channel |
|---|---|---|
| `power_kw` | `RotPwr`, mechanical shaft power in kW | `ROTPOW` |
| `torque_knm` | `RotTorq`, low-speed shaft torque in kN·m | `LSSTQCOR` |
| `flap_knm` | Blade 1 root moment about the tip chord, positive downwind, in kN·m | `B1RFB` |

The root lies at 0.432 m, or 8.59% of the tip radius, matching the gauge location. The tip chord angle is 4.815° blade pitch plus −1.815° twist. We project the coned-frame moments as `sin(3°) × RootMIP1 + cos(3°) × RootMOoP1`. The CSV keeps both source moments and both blade-frame moments for inspection. The [measurement notes](../reference/phase-vi/README.md) link to the gauge definitions and ElastoDyn transformations.

The extractor verifies channel names and units, finite values, sample times and the wind trace. At each output it also checks that `RotPwr = RotTorq × 71.9 × π / 30` and that the same projection at 4.815° recovers `RootMFlp1`. These checks test internal consistency. Agreement with the tunnel is a separate comparison.

## Run one solver locally

From the repository root, use Python 3 with NumPy, the pinned OpenFAST and r-test submodules, and a double-precision `openfast` on `PATH`. This example keeps solver outputs separate from the prepared decks.

```sh
scripts=benchmarks/phase-vi-bar/phase-vi
work=$(mktemp -d)
python3 "$scripts/prepare.py" "$work/ramp"
python3 "$scripts/prepare.py" "$work/holds" --plateaus
case_name=UAE_Upwind_Rigid_WRamp_PwrCurve
for series in "$work/ramp" "$work/holds"; do
    cp -R "$series/input" "$series/run"
    (cd "$series/run" && openfast "$case_name/$case_name.fst") || exit 1
    python3 "$scripts/extract.py" "$series/run" "$series/loads.csv" || exit 1
done
echo "$work"
```
