"""Extract the original frame loop unchanged into two isolated GNU CPU oracles."""
from pathlib import Path
import sys

src=Path(sys.argv[1]).read_text()
start=src.index("      do iB=1,p%NumBlades",src.index("! Precalculate the R_pi"))
loop=src[start:src.index("      enddo",start)+len("      enddo")]
with Path(sys.argv[2]).open("x") as stream:
    for kind in (4,8):
        stream.write(f"""subroutine pin_r{kind}(n,TwoPi,hub,R_pi,trig) bind(C)
  implicit none
  integer, parameter :: ReKi={kind}
  integer,value :: n
  real(ReKi), value :: TwoPi
  real(8),intent(in) :: hub(3,3)
  real(ReKi),intent(out) :: R_pi(3,3,n),trig(3)
  type params
    integer :: NumBlades
  end type
  type mesh
    real(8) :: Orientation(3,3,1)
  end type
  type input
    type(mesh) :: HubMotion
  end type
  type(params) :: p
  type(input) :: u
  real(ReKi) :: psi_hub,R_ph(3,3)
  integer :: iB
  p%NumBlades=n
  u%HubMotion%Orientation(:,:,1)=hub
{loop}
  trig=[psi_hub,R_ph(2,2),R_ph(2,3)]
end subroutine
""")
