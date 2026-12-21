#!/bin/bash
# Unit olaf-rest S2, "SP quirk" of Wings_Panelling (FVW_Wings.f90:148-158 on the pin): in single precision,
#   P_ref = Position(ReKi) + TranslationDisp(R8Ki)          (stored as ReKi)
#   LE    = P_ref + DP_LE(1)*Orientation(2,1:3,iSpan)(R8Ki)  (evaluated in R8Ki, stored as ReKi)
# The same statements, compiled by gfortran 12.3 with OpenFAST's SP flags, do not use the stored (rounded) P_ref in
# every component. This script measures it on random inputs and prints one verdict line per component: which of
#   c0 = ReKi(R8(P_ref rounded) + R8(dle)*ori)   (the language's semantics)
#   v5 = ReKi(R8(pos) + td + R8(dle)*ori)        (the unrounded sum reused)
# matches the compiled Fortran. Work files in <work dir>.
#   tests/olaf-rest/sp_quirk.sh <work dir>
set -eu
W=$1; mkdir -p $W; cd $W
module load gcc/12.3.0 >/dev/null 2>&1 || true
cat > t.f90 <<'EOF'
program t
  implicit none
  real(4) :: pos(3), pref(3), dle, le(3), ch
  real(8) :: td(3), ori(3)
  integer :: i, k
  do k = 1, 20000
    call random_number(pos); pos = (pos-0.5)*80.
    call random_number(td); td = (td-0.5)*3.
    call random_number(ori); ori = ori*2.-1.
    call random_number(ch); ch = ch*3.
    pref = pos + td
    dle = -ch/4.
    le = pref + dle*ori
    write(*,'(3Z9,1X,3Z17,1X,Z9,1X,3Z17,1X,3Z9,1X,3Z9)') (transfer(pos(i),1),i=1,3), (transfer(td(i),1_8),i=1,3), &
       transfer(ch,1), (transfer(ori(i),1_8),i=1,3), (transfer(pref(i),1),i=1,3), (transfer(le(i),1),i=1,3)
  enddo
end program
EOF
gfortran -fPIC -ffree-line-length-none -cpp -fstack-reuse=none -O3 t.f90 -o t && ./t > t.txt
python3 - t.txt <<'EOF'
import struct, sys
import numpy as np
f = lambda h: np.float32(struct.unpack('>f', bytes.fromhex(h.zfill(8)))[0])
d = lambda h: np.float64(struct.unpack('>d', bytes.fromhex(h.zfill(16)))[0])
bad = [[0, 0] for _ in range(3)]; n = 0
for line in open(sys.argv[1]):
    t = line.split(); n += 1
    pos = [f(x) for x in t[0:3]]; td = [d(x) for x in t[3:6]]; ch = f(t[6]); ori = [d(x) for x in t[7:10]]
    le = [f(x) for x in t[13:16]]
    dle = np.float32(-(ch / np.float32(4)))
    for i in range(3):
        c0 = np.float32(np.float64(np.float32(np.float64(pos[i]) + td[i])) + np.float64(dle) * ori[i])
        v5 = np.float32(np.float64(pos[i]) + td[i] + np.float64(dle) * ori[i])
        bad[i][0] += int(c0 != le[i]); bad[i][1] += int(v5 != le[i])
for i in range(3):
    print(f"SP quirk component {i+1}: {n} samples; rounded P_ref (c0) mismatches {bad[i][0]}, unrounded (v5) mismatches {bad[i][1]}")
EOF
