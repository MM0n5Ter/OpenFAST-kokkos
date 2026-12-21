! Unit olaf-rest, sub-unit S2 fvw-step-host: Fortran interfaces of the C API (olaf-rest/fvw_host.hpp). #include in the
! specification part of module FVW_Subs (the overlay), inside #ifdef OPENFAST_KOKKOS; needs iso_c_binding (c_int,
! c_ptr) and NWTC_Library (ReKi). Every function returns 0, or 1 when the C++ refused the call before writing (the
! shim then runs the pin's body).
   interface
      integer(c_int) function ofk_fvwh_enabled() bind(C, name='ofk_fvwh_enabled')
         import :: c_int
      end function ofk_fvwh_enabled
      integer(c_int) function ofk_fvwh_map_ll_nw(p, m, z, x) bind(C, name='ofk_fvwh_map_ll_nw')
         import :: c_int, c_ptr
         type(c_ptr), value :: p, m, z, x
      end function ofk_fvwh_map_ll_nw
      integer(c_int) function ofk_fvwh_map_nw_fw(p, m, x) bind(C, name='ofk_fvwh_map_nw_fw')
         import :: c_int, c_ptr
         type(c_ptr), value :: p, m, x
      end function ofk_fvwh_map_nw_fw
      integer(c_int) function ofk_fvwh_wind_ll(V_wind, ld, ncol, p, m) bind(C, name='ofk_fvwh_wind_ll')
         import :: c_int, c_ptr, ReKi
         real(ReKi),     intent(in) :: V_wind(*)
         integer(c_int), value      :: ld, ncol
         type(c_ptr),    value      :: p, m
      end function ofk_fvwh_wind_ll
      integer(c_int) function ofk_fvwh_alpha_vrel(M_ag, Vstr, Vind, Vwnd, KinVisc, Chord, Vrel, alpha, Re) &
            bind(C, name='ofk_fvwh_alpha_vrel')
         import :: c_int, ReKi, R8Ki
         real(R8Ki), intent(in   ) :: M_ag(3,3)
         real(ReKi), intent(in   ) :: Vstr(3), Vind(3), Vwnd(3), KinVisc, Chord
         real(ReKi), intent(  out) :: Vrel, alpha, Re
      end function ofk_fvwh_alpha_vrel
      integer(c_int) function ofk_fvwh_aero_outs(M_sg, M_ag, Vstr, Vind, Vwnd, KinVisc, Chord, AxInd, TanInd, Vrel, &
            phi, alpha, Re, Urel_s) bind(C, name='ofk_fvwh_aero_outs')
         import :: c_int, ReKi, R8Ki
         real(R8Ki), intent(in   ) :: M_sg(3,3), M_ag(3,3)
         real(ReKi), intent(in   ) :: Vstr(3), Vind(3), Vwnd(3), KinVisc, Chord
         real(ReKi), intent(  out) :: AxInd, TanInd, Vrel, phi, alpha, Re, Urel_s(3)
      end function ofk_fvwh_aero_outs
      integer(c_int) function ofk_fvwh_pack_ll(p, m, inductionAtCP, CPs, ld, ncol, nCPs) bind(C, name='ofk_fvwh_pack_ll')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value         :: p, m
         integer(c_int), value         :: inductionAtCP, ld, ncol
         real(ReKi),     intent(inout) :: CPs(*)
         integer(c_int), intent(inout) :: nCPs
      end function ofk_fvwh_pack_ll
      integer(c_int) function ofk_fvwh_unpack_ll(p, m, inductionAtCP, Uind, ld, ncol) bind(C, name='ofk_fvwh_unpack_ll')
         import :: c_int, c_ptr, ReKi
         type(c_ptr),    value      :: p, m
         integer(c_int), value      :: inductionAtCP, ld, ncol
         real(ReKi),     intent(in) :: Uind(*)
      end function ofk_fvwh_unpack_ll
   end interface
