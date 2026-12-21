! Unit ad-setup-linear: field-by-field dump of everything AD_Init returns, through the registry's pack
! routines (every field of every type, meshes included), one file per argument and call:
! adinit.<call>.<arg>.bin in the working directory. Linked into aerodyn_driver/openfast with
! -Wl,--wrap=__aerodyn_MOD_ad_init (wrap.c), so neither the oracle nor the callers are edited.
subroutine ofk_adsl_dump(InitInp, u, p, x, xd, z, OtherState, y, m, Interval, InitOut, ErrStat, ErrMsg)
   use AeroDyn_Types
   implicit none
   type(AD_InitInputType)       :: InitInp
   type(AD_InputType)           :: u
   type(AD_ParameterType)       :: p
   type(AD_ContinuousStateType) :: x
   type(AD_DiscreteStateType)   :: xd
   type(AD_ConstraintStateType) :: z
   type(AD_OtherStateType)      :: OtherState
   type(AD_OutputType)          :: y
   type(AD_MiscVarType)         :: m
   real(DbKi)                   :: Interval
   type(AD_InitOutputType)      :: InitOut
   integer(IntKi)               :: ErrStat
   character(*)                 :: ErrMsg
   integer, save :: ncall = 0
   ncall = ncall + 1
   call one('initinp'); call one('p'); call one('x'); call one('xd'); call one('z'); call one('os')
   call one('u'); call one('y'); call one('m'); call one('initout'); call one('status')
contains
   subroutine one(what)
      character(*), intent(in) :: what
      type(RegFile) :: RF
      integer :: un
      integer(IntKi) :: es
      character(ErrMsgLen) :: em
      character(256) :: fn
      write(fn, '(a,i0,a)') 'adinit.', ncall, '.'//what//'.bin'
      open(newunit=un, file=trim(fn), form='unformatted', access='stream', status='replace', action='write')
      call InitRegFile(RF, un, es, em)
      select case (what)
      case ('initinp'); call AD_PackInitInput(RF, InitInp)
      case ('p');       call AD_PackParam(RF, p)
      case ('x');       call AD_PackContState(RF, x)
      case ('xd');      call AD_PackDiscState(RF, xd)
      case ('z');       call AD_PackConstrState(RF, z)
      case ('os');      call AD_PackOtherState(RF, OtherState)
      case ('u');       call AD_PackInput(RF, u)
      case ('y');       call AD_PackOutput(RF, y)
      case ('m');       call AD_PackMisc(RF, m)
      case ('initout'); call AD_PackInitOutput(RF, InitOut)
      case ('status');  call RegPack(RF, Interval); call RegPack(RF, ErrStat); call RegPack(RF, ErrMsg)
      end select
      call CloseRegFile(RF, es, em)
      if (es /= ErrID_None) print *, 'ofk_adsl_dump: ', trim(what), ': ', trim(em)
      close(un)
   end subroutine
end subroutine
