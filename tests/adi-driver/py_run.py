#!/usr/bin/env python3
"""Run an r-test py_ad_* driver (pyOpenFAST, ctypes on libaerodyn_inflow_c_binding.so) with a given library, and dump
every output channel of every step as raw float64 (the driver's own .out has only 7 decimals).
  py_run.py <py_ad_driver.py> <library .so> <dump file> <variant>
variant: '-' as the r-test; 'hhvtk': store_hub_height_velocity=True and write_vtk=2 (unit adi-driver, HHVel and VTK
paths of ADI_Init/ADI_CalcOutput). Run from the case directory (the driver reads its inputs from the cwd).
"""
import importlib.util
import sys

import numpy as np

script, lib, dump, variant = sys.argv[1:5]
spec = importlib.util.spec_from_file_location("py_ad_driver", script)
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
mod.get_library_path = lambda module_name: lib   # instead of the build-dir search relative to the cwd
lc = mod.LibraryConfig()
if variant == "hhvtk":
    lc.store_hub_height_velocity = True
    lc.write_vtk = 2
drv = mod.AeroDynDriver(mod.AeroDynConfig(), lc)
drv.run_simulation()
v = np.ascontiguousarray(drv.all_output_channel_values, dtype=np.float64)
if v.size == 0:
    sys.exit("py_run: empty output")
v.tofile(dump)
print(f"py_run: {v.shape[0]} steps x {v.shape[1]} values dumped")
