"""Generate the renamed pin and expose its private induction routines for L0."""
import subprocess
import sys
from pathlib import Path

helper, source, output = sys.argv[1:]
subprocess.run([sys.executable, helper, source, output, "BEMTUnCoupled"], check=True)
reference = Path(output)
text = reference.read_text()
anchor = "   public :: BEMTU_Test_ACT_Relationship"
if text.count(anchor) != 1:
    raise RuntimeError("Cannot find BEMT public declaration anchor in the pin")
reference.write_text(text.replace(anchor, anchor + "\n   public :: getTangentialInduction, inductionFactors0, inductionFactors2, getEmpiricalCoefficients\n   public :: axialInductionFromEmpiricalThrust"))
