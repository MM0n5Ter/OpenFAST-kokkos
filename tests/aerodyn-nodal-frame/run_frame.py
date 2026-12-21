"""Differential polar projections against the archived renamed pin."""
from pathlib import Path
import re
import subprocess as sp
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
BASE=HERE.parent/"aerodyn-calc-write-all-bld-nd-output"
sys.path[:0]=[str(HERE),str(BASE)]
from run_l0 import build_parts, generate_channels, MODULE
ND=Path("modules/aerodyn/src")/(MODULE+".f90")
CPP=ROOT/"src/modules/kokkos/src/aerodyn-calc-write-all-bld-nd-output/nodal_output.cpp"


def generate(work):
    s=(BASE/"l0_all_blade_node.f90").read_text()
    i=s.index("   call NWTC_Init")
    j=s.index("contains\n",i)
    s=s[:i]+"""   integer :: probe,unit
   type(options) :: opt
   character(ChanLen),parameter :: names(*)=[character(ChanLen):: &
      'VUNDXP','VUNDYP','VUNDZP','VDISXP','VDISYP','VDISZP','STVXP','STVYP','STVZP', &
      'VINDXP','VINDYP','VINDZP','FXP','FYP','FZP','MXP','MYP','MZP', &
      'FBXP','FBYP','FBZP','MBXP','MBYP','MBZP']
   call NWTC_Init(EchoLibVer=.false.)
   open(newunit=unit,file='frame.bin',form='unformatted',access='stream',status='new')
   do probe=1,408
      write(test_name,'(a,i0)') 'frame ',probe
      opt=options(blades=1+mod(probe,7),sample=1+mod(probe/3,2),rotor=1+mod(probe/7,2))
      opt%requested=min(opt%blades,1+mod(probe/2,3))
      opt%scale=real(mod(151*probe,277)+1,ReKi)/32
      if (mod(probe,3)==0) opt%wake=WakeMod_FVW
      if (mod(probe,5)==0) opt%wake=WakeMod_none
      if (probe==1) opt=options(blades=5,requested=3)
      call exercise(opt,names,'5,1,5')
   end do
   close(unit)
   print *, 'PASS frame',total

"""+s[j:]
    i=s.index("   subroutine exercise(")
    j=s.index("   subroutine layout()",i)
    s=s[:i]+"""   subroutine exercise(o,fields,selection)
      type(options), intent(in) :: o
      character(*), intent(in) :: fields(:),selection
      type(fixture), target :: a,b
      real(R8Ki) :: d(3,3),c,s,v,w
      real(ReKi) :: buffer(216)
      integer :: n
      call setup_one(a,o,fields,selection,.false.)
      call setup_one(b,o,fields,selection,.true.)
      c=cos(probe*0.031_R8Ki)
      s=sin(probe*0.031_R8Ki)
      v=cos(probe*0.073_R8Ki)
      w=sin(probe*0.073_R8Ki)
      d(1,:)=[c*v,s*v,-w]
      d(2,:)=[-s,c,0._R8Ki]
      d(3,:)=[c*w,s*w,v]
      if (probe==2) d=identity
      if (probe==3) d=turn
      a%u%HubMotion%Orientation(:,:,1)=d
      b%u%HubMotion%Orientation(:,:,1)=d
      call matched(a,b,o,ErrID_None)
      n=a%p%BldNd_TotNumOuts
      call require(n==72*o%requested,'polar count')
      call sentinels(a,n)
      buffer=-812.25_ReKi
      buffer(1:n)=a%y%WriteOutput(6:5+n)
      write(unit) buffer
      call destroy(a)
      call destroy(b)
   end subroutine

end program
"""
    (work/"caller.f90").write_text(s)


def run(primary,root,cfg,mode):
    build=primary.parent/("openfast-pin-"+cfg)
    pin,fc,flags,libs=build_parts(build)
    saved=ROOT/"build-selection"/cfg
    work=root/(mode+"-"+cfg)
    work.mkdir()
    def command(*args):
        sp.run(args,cwd=work,check=True)
    if mode=="active":
        from capture_frame import record
        record(primary,build,pin,work,cfg,fc,flags,libs)
        return
    generate_channels((pin/ND).read_text(),work/"channel_inventory.inc")
    generate(work)
    cov=mode in ("inlinecov","releasecov")
    on=mode in ("on","control","inlinecov","releasecov")
    opts=["-O0","-ffrontend-optimize"] if mode=="inlinecov" else ["-O3"]
    coverage=["--coverage"] if cov else []
    oracle=saved/"oracle.o"
    if cov:
        command(fc,*flags,*opts,*coverage,"-c",saved/"oracle.f90","-o","oracle.o")
        oracle=work/"oracle.o"
    objs=[saved/"candidate.o"]
    if mode!="pin":
        command(fc,*flags,*opts,*coverage,*(["-DOPENFAST_KOKKOS"] if on else []),
                "-c",ROOT/"src"/ND,"-o","candidate.o")
        objs=["candidate.o"]
        refs=sp.check_output(["nm","-u",work/"candidate.o"],text=True)
        suffix="r4" if cfg=="r4" else "r8"
        if re.findall("ofk_nodal_frame_r[48]",refs)!=([f"ofk_nodal_frame_{suffix}"] if on else []):
            raise ValueError("binding")
    if on:
        src=CPP
        if mode=="control":
            text=CPP.read_text()
            assert text.count("0, c, -s, 0, s, c")==1
            src=work/"wrong.cpp"
            src.write_text(text.replace("0, c, -s, 0, s, c","0, c, s, 0, -s, c"))
        command("g++","-std=c++20","-O0" if cov else "-O3",*coverage,"-ffp-contract=off",
                "-fno-math-errno","-fno-trapping-math","-c",src,"-o","nodal.o")
        objs.extend(["nodal.o",ROOT/"build-nodes"/("on-"+cfg)/"lookup.o","-lstdc++"])
    command(fc,"-I",work,"-I",saved,*flags,"-O0","-fcheck=all","-c","caller.f90","-o","caller.o")
    command(fc,*flags,*coverage,"-Wl,--stack,33554432","caller.o",oracle,*objs,*libs,"-o","frame.exe")
    result=sp.run([work/"frame.exe"],cwd=work,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors="replace")
    (work/"run.log").write_text(result.stdout)
    print(result.stdout[:650])
    if mode=="control":
        if not result.returncode or not re.search("frame 1.*complete output buffer",result.stdout):
            raise ValueError("missed control")
        return
    result.check_returncode()
    data=(work/"frame.bin").read_bytes()
    if len(data)!=408*216*(4 if cfg=="r4" else 8) or data!=(root/("pin-"+cfg)/"frame.bin").read_bytes():
        raise ValueError("stream")
    if cov:
        command("gcov","-b","-c","candidate.o","oracle.o","nodal.o")


if __name__=="__main__":
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),*sys.argv[3:])
