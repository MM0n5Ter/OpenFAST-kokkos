! Unit olaf-rest, sub-unit S3 fvw-wake-pack: Fortran interfaces of the C API (olaf-rest/fvw_pack.hpp). #include in the
! specification part of module FVW_Subs (the overlay), inside #ifdef OPENFAST_KOKKOS; needs iso_c_binding (c_int,
! c_ptr) and NWTC_Library (ReKi). Handles are ofk_handle(x) (FVW_Views). Every function returns 0, or 1 when the C++
! refused the call before writing (the shim then runs the pin's body).
   interface
      integer(c_int) function ofk_fvwp_enabled() bind(C, name='ofk_fvwp_enabled')
         import :: c_int
      end function ofk_fvwp_enabled
      integer(c_int) function ofk_fvwp_pack_cps(p, x, m, nNWEff, nFWEff, sentinel, nCPs) bind(C, name='ofk_fvwp_pack_cps')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value         :: p, x, m
         integer(c_int), value         :: nNWEff, nFWEff
         real(ReKi),     intent(in   ) :: sentinel
         integer(c_int), intent(inout) :: nCPs
      end function ofk_fvwp_pack_cps
      integer(c_int) function ofk_fvwp_unpack_uind(p, m, nNWEff, nFWEff, s9999, s2222) bind(C, name='ofk_fvwp_unpack_uind')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, m
         integer(c_int), value      :: nNWEff, nFWEff
         real(ReKi),     intent(in) :: s9999, s2222
      end function ofk_fvwp_unpack_uind
      integer(c_int) function ofk_fvwp_pack_segments(p, x, iDepthStart, bMirror, nNW, nFW, SegConnct, ldC, nColC, &
            SegPoints, ldP, nColP, SegGamma, nGam, SegEpsilon, nEps, nSeg, nSegP) bind(C, name='ofk_fvwp_pack_segments')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value         :: p, x
         integer(c_int), value         :: iDepthStart, bMirror, nNW, nFW, ldC, nColC, ldP, nColP, nGam, nEps
         integer(c_int), intent(inout) :: SegConnct(*)
         real(ReKi),     intent(inout) :: SegPoints(*), SegGamma(*), SegEpsilon(*)
         integer(c_int), intent(inout) :: nSeg, nSegP
      end function ofk_fvwp_pack_segments
      integer(c_int) function ofk_fvwp_seg2part(Sgmt, nSeg, partPerSegment, regFunctionPart, Part, sentinel) &
            bind(C, name='ofk_fvwp_seg2part')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: Sgmt, Part
         integer(c_int), value      :: nSeg, partPerSegment, regFunctionPart
         real(ReKi),     intent(in) :: sentinel
      end function ofk_fvwp_seg2part
      integer(c_int) function ofk_fvwp_wind_grid(V_wind, ld, ncol, p, m) bind(C, name='ofk_fvwp_wind_grid')
         import :: c_int, c_ptr, ReKi
         real(ReKi),     intent(in) :: V_wind(*)
         integer(c_int), value      :: ld, ncol
         type(c_ptr),    value      :: p, m
      end function ofk_fvwp_wind_grid
      integer(c_int) function ofk_fvwp_grid_pack(g, CPs, ldC, nColC, Uind, ldU, nColU) bind(C, name='ofk_fvwp_grid_pack')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value         :: g
         real(ReKi),     intent(inout) :: CPs(*), Uind(*)
         integer(c_int), value         :: ldC, nColC, ldU, nColU
      end function ofk_fvwp_grid_pack
      integer(c_int) function ofk_fvwp_grid_deflate(Uind, ldU, nColU, g) bind(C, name='ofk_fvwp_grid_deflate')
         import :: c_int, c_ptr, ReKi
         real(ReKi),     intent(in) :: Uind(*)
         integer(c_int), value      :: ldU, nColU
         type(c_ptr),    value      :: g
      end function ofk_fvwp_grid_deflate
   end interface
