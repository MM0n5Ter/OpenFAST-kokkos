#include "HostFrame.hpp"
namespace openfast::aerodyn::setup {
void AeroDyn_AD_SetInitOut(Frame& f) {
   // errStat = ErrID_None
   f.set(2, f.get(1));
   // errMsg = ""
   f.set(3, text(""));
   // InitOut % AirDens = p % AirDens
   f.set(5, f.get(4));
   // CALL AllocAry(InitOut % WriteOutputHdr, p % numOuts + p % AA % numOuts + p % BldNd_TotNumOuts, 'WriteOutputHdr', errStat2, errMsg2)
   f.service(6);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(7);
   // CALL AllocAry(InitOut % WriteOutputUnt, p % numOuts + p % AA % numOuts + p % BldNd_TotNumOuts, 'WriteOutputUnt', errStat2, errMsg2)
   f.service(8);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(9);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(10), f.get(11), Relation::ge))) {
     // RETURN
     return;
   }
   {
     const auto loop_1_end = f.get(12).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(13, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // InitOut % WriteOutputHdr(i) = p % OutParam(i) % Name
       f.set(15, f.get(14));
       // InitOut % WriteOutputUnt(i) = p % OutParam(i) % Units
       f.set(17, f.get(16));
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   if (bool(compare(f.get(18), v(std::int64_t(0)), Relation::gt))) {
     // i = p % NumOuts
     f.set(13, f.get(12));
     {
       const auto loop_2_end = f.get(19).integer();
       const auto loop_2_step = std::int64_t(1);
       for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
         f.set(20, v(loop_2_i));
         if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
         // i = i + 1
         f.set(13, (f.get(21) + v(std::int64_t(1))));
         // InitOut % WriteOutputHdr(i) = AA_InitOut % WriteOutputHdr(j)
         f.set(15, f.get(22));
         // InitOut % WriteOutputUnt(i) = AA_InitOut % WriteOutputUnt(j)
         f.set(17, f.get(23));
         loop_2_continue:;
       }
       loop_2_exit:;
     }
     {
       const auto loop_3_end = f.get(24).integer();
       const auto loop_3_step = std::int64_t(1);
       for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
         f.set(20, v(loop_3_i));
         if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
         // i = i + 1
         f.set(13, (f.get(21) + v(std::int64_t(1))));
         // InitOut % WriteOutputHdr(i) = AA_InitOut % WriteOutputHdrforPE(j)
         f.set(15, f.get(25));
         // InitOut % WriteOutputUnt(i) = AA_InitOut % WriteOutputUntforPE(j)
         f.set(17, f.get(26));
         loop_3_continue:;
       }
       loop_3_exit:;
     }
     {
       const auto loop_4_end = f.get(27).integer();
       const auto loop_4_step = std::int64_t(1);
       for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
         f.set(20, v(loop_4_i));
         if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
         // i = i + 1
         f.set(13, (f.get(21) + v(std::int64_t(1))));
         // InitOut % WriteOutputHdr(i) = AA_InitOut % WriteOutputHdrSep(j)
         f.set(15, f.get(28));
         // InitOut % WriteOutputUnt(i) = AA_InitOut % WriteOutputUntSep(j)
         f.set(17, f.get(29));
         loop_4_continue:;
       }
       loop_4_exit:;
     }
     {
       const auto loop_5_end = f.get(30).integer();
       const auto loop_5_step = std::int64_t(1);
       for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
         f.set(20, v(loop_5_i));
         if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
         // i = i + 1
         f.set(13, (f.get(21) + v(std::int64_t(1))));
         // InitOut % WriteOutputHdr(i) = AA_InitOut % WriteOutputHdrNodes(j)
         f.set(15, f.get(31));
         // InitOut % WriteOutputUnt(i) = AA_InitOut % WriteOutputUntNodes(j)
         f.set(17, f.get(32));
         loop_5_continue:;
       }
       loop_5_exit:;
     }
   }
   // CALL AllBldNdOuts_InitOut(InitOut, p, InputFileData, ErrStat2, ErrMsg2)
   f.service(33);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(34);
   if (bool(f.get(35))) {
     if (bool(compare(f.get(36), v(std::int64_t(0)), Relation::gt))) {
       // NumCoords = p_AD % AFI(1) % NumCoords
       f.set(37, f.get(36));
       {
         const auto loop_6_end = f.get(38).integer();
         const auto loop_6_step = std::int64_t(1);
         for (auto loop_6_i = v(std::int64_t(2)).integer(); ; loop_6_i += loop_6_step) {
           f.set(13, v(loop_6_i));
           if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
           if (bool(compare(f.get(39), f.get(40), Relation::ne))) {
             // CALL SetErrStat(ErrID_Info, 'Airfoil files do not contain the same number of x-y coordinates.', ErrStat, ErrMsg, RoutineName)
             f.service(41);
             // NumCoords = - 1
             f.set(37, unary(v(std::int64_t(1)), "-"));
             // EXIT
             goto loop_6_exit;
           }
           loop_6_continue:;
         }
         loop_6_exit:;
       }
       if (bool(compare(f.get(40), v(std::int64_t(0)), Relation::gt))) {
         if (bool(compare(f.get(40), v(std::int64_t(3)), Relation::lt))) {
           // CALL SetErrStat(ErrID_Info, 'Airfoil files with NumCoords > 0 must contain at least 2 coordinates.', ErrStat, ErrMsg, RoutineName)
           f.service(42);
           // RETURN
           return;
         }
         // ALLOCATE(InitOut % BladeShape(p % numBlades), STAT = ErrStat2)
         f.service(43);
         if (bool(compare(f.get(44), v(std::int64_t(0)), Relation::ne))) {
           // CALL SetErrStat(ErrID_Info, 'Error allocationg InitOut%AD_BladeShape', ErrStat, ErrMsg, RoutineName)
           f.service(45);
           // RETURN
           return;
         }
         {
           const auto loop_7_end = f.get(46).integer();
           const auto loop_7_step = std::int64_t(1);
           for (auto loop_7_i = v(std::int64_t(1)).integer(); ; loop_7_i += loop_7_step) {
             f.set(47, v(loop_7_i));
             if (loop_7_step > 0 ? loop_7_i > loop_7_end : loop_7_i < loop_7_end) break;
             // CALL allocAry(InitOut % BladeShape(k) % AirfoilCoords, 2, NumCoords - 1, InputFileData % BladeProps(k) % NumBlNds, 'AirfoilCoords', ErrStat2, ErrMsg2)
             f.service(48);
             // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
             f.service(49);
             // IF (ErrStat >= AbortErrLev) RETURN
             if (bool(compare(f.get(10), f.get(11), Relation::ge))) {
               // RETURN
               return;
             }
             {
               const auto loop_8_end = f.get(50).integer();
               const auto loop_8_step = std::int64_t(1);
               for (auto loop_8_i = v(std::int64_t(1)).integer(); ; loop_8_i += loop_8_step) {
                 f.set(20, v(loop_8_i));
                 if (loop_8_step > 0 ? loop_8_i > loop_8_end : loop_8_i < loop_8_end) break;
                 // f = InputFileData % BladeProps(k) % BlAFID(j)
                 f.set(52, f.get(51));
                 {
                   const auto loop_9_end = (f.get(40) - v(std::int64_t(1))).integer();
                   const auto loop_9_step = std::int64_t(1);
                   for (auto loop_9_i = v(std::int64_t(1)).integer(); ; loop_9_i += loop_9_step) {
                     f.set(13, v(loop_9_i));
                     if (loop_9_step > 0 ? loop_9_i > loop_9_end : loop_9_i < loop_9_end) break;
                     // InitOut % BladeShape(k) % AirfoilCoords(1, i, j) = InputFileData % BladeProps(k) % BlChord(j) * (p_AD % AFI(f) % Y_Coord(i + 1) - p_AD % AFI(f) % Y_Coord(1))
                     f.set(56, (f.get(53) * ((f.get(54) - f.get(55)))));
                     // InitOut % BladeShape(k) % AirfoilCoords(2, i, j) = InputFileData % BladeProps(k) % BlChord(j) * (p_AD % AFI(f) % X_Coord(i + 1) - p_AD % AFI(f) % X_Coord(1))
                     f.set(59, (f.get(53) * ((f.get(57) - f.get(58)))));
                     loop_9_continue:;
                   }
                   loop_9_exit:;
                 }
                 loop_8_continue:;
               }
               loop_8_exit:;
             }
             loop_7_continue:;
           }
           loop_7_exit:;
         }
       }
     }
   }
   // ALLOCATE(InitOut % BladeProps(p % numBlades), STAT = ErrStat2)
   f.service(60);
   if (bool(compare(f.get(44), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, "Error allocating memory for BladeProps.", ErrStat, ErrMsg, RoutineName)
     f.service(61);
     // RETURN
     return;
   }
   {
     const auto loop_10_end = f.get(46).integer();
     const auto loop_10_step = std::int64_t(1);
     for (auto loop_10_i = v(std::int64_t(1)).integer(); ; loop_10_i += loop_10_step) {
       f.set(47, v(loop_10_i));
       if (loop_10_step > 0 ? loop_10_i > loop_10_end : loop_10_i < loop_10_end) break;
       // CALL AD_CopyBladePropsType(InputFileData % BladeProps(k), InitOut % BladeProps(k), MESH_NEWCOPY, ErrStat2, ErrMsg2)
       f.service(62);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
       f.service(63);
       loop_10_continue:;
     }
     loop_10_exit:;
   }
   if (bool(compare(f.get(64), v(std::int64_t(0)), Relation::gt))) {
     // ALLOCATE(InitOut % TwrElev(p % NumTwrNds), STAT = ErrStat2)
     f.service(65);
     if (bool(compare(f.get(44), v(std::int64_t(0)), Relation::ne))) {
       // CALL SetErrStat(ErrID_Fatal, "Error allocating memory for TwrElev.", ErrStat, ErrMsg, RoutineName)
       f.service(66);
       // RETURN
       return;
     }
     if (bool(compare(f.get(67), f.get(68), Relation::eq))) {
       // InitOut % TwrElev(:) = InputFileData % TwrElev(:) - WtrDpth
       f.set(71, (f.get(69) - f.get(70)));
     } else {
       // InitOut % TwrElev(:) = InputFileData % TwrElev(:)
       f.set(71, f.get(69));
     }
     // ALLOCATE(InitOut % TwrDiam(p % NumTwrNds), STAT = ErrStat2)
     f.service(72);
     if (bool(compare(f.get(44), v(std::int64_t(0)), Relation::ne))) {
       // CALL SetErrStat(ErrID_Fatal, "Error allocating memory for TwrDiam.", ErrStat, ErrMsg, RoutineName)
       f.service(73);
       // RETURN
       return;
     }
     // InitOut % TwrDiam(:) = p % TwrDiam(:)
     f.set(75, f.get(74));
   }
}
void AeroDyn_AD_Init(Frame& f) {
   // errStat = ErrID_None
   f.set(2, f.get(1));
   // errMsg = ""
   f.set(3, text(""));
   // UnEcho = - 1
   f.set(4, unary(v(std::int64_t(1)), "-"));
   // CALL NWTC_Init(EchoLibVer = .FALSE.)
   f.service(5);
   // CALL DispNVD(AD_Ver)
   f.service(6);
   // nRotors = SIZE(InitInp % rotors)
   f.set(8, f.get(7));
   // ALLOCATE(x % rotors(nRotors), xd % rotors(nRotors), z % rotors(nRotors), OtherState % rotors(nRotors), STAT = errStat2)
   f.service(9);
   // IF (errStat2 /= 0) CALL SetErrStat(ErrID_Fatal, 'Allocating rotor states', errStat, errMsg, RoutineName)
   if (bool(compare(f.get(10), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Allocating rotor states', errStat, errMsg, RoutineName)
     f.service(11);
   }
   // ALLOCATE(u % rotors(nRotors), y % rotors(nRotors), InitOut % rotors(nRotors), InputFileData % rotors(nRotors), STAT = errStat2)
   f.service(12);
   // IF (errStat2 /= 0) CALL SetErrStat(ErrID_Fatal, 'Allocating rotor input/outputs', errStat, errMsg, RoutineName)
   if (bool(compare(f.get(10), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Allocating rotor input/outputs', errStat, errMsg, RoutineName)
     f.service(13);
   }
   // ALLOCATE(p % rotors(nRotors), m % rotors(nRotors), STAT = errStat2)
   f.service(14);
   // IF (errStat2 /= 0) CALL SetErrStat(ErrID_Fatal, 'Allocating rotor params/misc', errStat, errMsg, RoutineName)
   if (bool(compare(f.get(10), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Allocating rotor params/misc', errStat, errMsg, RoutineName)
     f.service(15);
   }
   // ALLOCATE(NumBlades(nRotors), STAT = errStat2)
   f.service(16);
   // IF (errStat2 /= 0) CALL SetErrStat(ErrID_Fatal, 'Allocating numblades per rotor', errStat, errMsg, RoutineName)
   if (bool(compare(f.get(10), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Allocating numblades per rotor', errStat, errMsg, RoutineName)
     f.service(17);
   }
   // ALLOCATE(AeroProjMod(nRotors), STAT = errStat2)
   f.service(18);
   // IF (errStat2 /= 0) CALL SetErrStat(ErrID_Fatal, 'Allocating AeroProjMod per rotor', errStat, errMsg, RoutineName)
   if (bool(compare(f.get(10), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Allocating AeroProjMod per rotor', errStat, errMsg, RoutineName)
     f.service(19);
   }
   // ALLOCATE(m % Inflow(3), STAT = errStat2)
   f.service(20);
   // IF (errStat2 /= 0) CALL SetErrStat(ErrID_Fatal, 'Allocating Inflow', errStat, errMsg, RoutineName)
   if (bool(compare(f.get(10), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Allocating Inflow', errStat, errMsg, RoutineName)
     f.service(21);
   }
   // ALLOCATE(m % Inflow(1) % RotInflow(nRotors), STAT = errStat2)
   f.service(22);
   // IF (errStat2 /= 0) CALL SetErrStat(ErrID_Fatal, 'Allocating rotor inflow', errStat, errMsg, RoutineName)
   if (bool(compare(f.get(10), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Allocating rotor inflow', errStat, errMsg, RoutineName)
     f.service(23);
   }
   if (bool(compare(f.get(24), f.get(1), Relation::ne))) {
     // CALL Cleanup
     f.service(25);
     // RETURN
     return;
   }
   // AeroProjMod = - 1
   f.set(26, unary(v(std::int64_t(1)), "-"));
   {
     const auto loop_1_end = f.get(27).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(28, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // CALL ValidateNumBlades(InitInp % rotors(iR) % NumBlades, ErrStat2, ErrMsg2)
       f.service(29);
       // IF (failed()) RETURN
       if (bool(f.get(30))) {
         // RETURN
         return;
       }
       // NumBlades(iR) = InitInp % rotors(iR) % NumBlades
       f.set(32, f.get(31));
       // p % rotors(iR) % NumBlades = InitInp % rotors(iR) % NumBlades
       f.set(33, f.get(31));
       // AeroProjMod(iR) = InitInp % rotors(iR) % AeroProjMod
       f.set(35, f.get(34));
       if (bool(compare(f.get(27), v(std::int64_t(1)), Relation::gt))) {
         // p % rotors(iR) % RootName = TRIM(InitInp % RootName) // '.AD.R' // TRIM(num2lstr(iR))
         f.set(38, binary(binary(intrinsic("trim", {f.get(36)}), text(".AD.R"), "//"), intrinsic("trim", {f.get(37)}), "//"));
       } else {
         // p % rotors(iR) % RootName = TRIM(InitInp % RootName) // '.AD'
         f.set(38, binary(intrinsic("trim", {f.get(36)}), text(".AD"), "//"));
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // p % RootName = TRIM(InitInp % RootName) // '.AD'
   f.set(39, binary(intrinsic("trim", {f.get(36)}), text(".AD"), "//"));
   // CALL GetPath(InitInp % InputFile, PriPath)
   f.service(40);
   if (bool(f.get(41))) {
     // CALL ProcessComFile(InitInp % InputFile, FileInfo_In, ErrStat2, ErrMsg2)
     f.service(42);
   } else {
     // CALL NWTC_Library_CopyFileInfoType(InitInp % PassedPrimaryInputData, FileInfo_In, MESH_NEWCOPY, ErrStat2, ErrMsg2)
     f.service(43);
   }
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   // CALL ParsePrimaryFileInfo(PriPath, InitInp, InitInp % InputFile, p % RootName, NumBlades, interval, FileInfo_In, InputFileData, UnEcho, ErrStat2, ErrMsg2)
   f.service(44);
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   {
     const auto loop_2_end = f.get(27).integer();
     const auto loop_2_step = std::int64_t(1);
     for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
       f.set(28, v(loop_2_i));
       if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
       if (bool(compare(f.get(45), unary(v(std::int64_t(1)), "-"), Relation::eq))) {
         if (bool(compare(f.get(46), f.get(47), Relation::ne))) {
           // CALL WrScr('[INFO] Using the input file input `BEM_Mod` to match BEM coordinate system outputs')
           f.service(48);
         }
         { const auto select_3 = f.get(49);
           if (bool(binary(select_3, f.get(50), "=="))) {
             // aeroprojmod(ir) = apm_bem_nosweeppitchtwist
             f.set(52, f.get(51));
           } else if (bool(binary(select_3, f.get(53), "=="))) {
             // aeroprojmod(ir) = apm_bem_polar
             f.set(52, f.get(54));
           } else {
             // CALL fatal('Input `BEM_Mod` not supported: ' // TRIM(num2lstr(inputfiledata % bem_mod)))
             f.service(55);
             // RETURN
             return;
           }
         }
       }
       loop_2_continue:;
     }
     loop_2_exit:;
   }
   // CALL AllocAry(calcCrvAngle, SUM(NumBlades), 'calcCrvAngle', ErrStat2, ErrMsg2)
   f.service(56);
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   // CALL ReadInputFiles(InitInp % InputFile, InputFileData, p % RootName, NumBlades, AeroProjMod, UnEcho, calcCrvAngle, ErrStat2, ErrMsg2)
   f.service(57);
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   if (bool(f.get(58))) {
     // InputFileData % DTAero = interval
     f.set(60, f.get(59));
     // InputFileData % UA_Init % UAMod = UA_None
     f.set(62, f.get(61));
     // InputFileData % TwrPotent = TwrPotent_none
     f.set(64, f.get(63));
     // InputFileData % TwrShadow = TwrShadow_none
     f.set(66, f.get(65));
     // InputFileData % TwrAero = TwrAero_none
     f.set(68, f.get(67));
     // InputFileData % GS % GSPotent = GSPotent_none
     f.set(168, f.get(167));
     // InputFileData % GS % GSShadow = GSShadow_none
     f.set(170, f.get(169));
     // InputFileData % GS % GSAero = GSAero_none
     f.set(172, f.get(171));
     // InputFileData % DBEMT_Mod = DBEMT_none
     f.set(70, f.get(69));
   }
   // CALL ValidateInputData(InitInp, InputFileData, NumBlades, calcCrvAngle, ErrStat2, ErrMsg2)
   f.service(71);
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   // k = 1
   f.set(72, v(std::int64_t(1)));
   {
     const auto loop_4_end = f.get(27).integer();
     const auto loop_4_step = std::int64_t(1);
     for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
       f.set(28, v(loop_4_i));
       if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
       {
         const auto loop_5_end = f.get(73).integer();
         const auto loop_5_step = std::int64_t(1);
         for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
           f.set(74, v(loop_5_i));
           if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
           // IF (calcCrvAngle(k)) CALL setCantAngle(InputFileData % rotors(iR) % BladeProps(I))
           if (bool(f.get(75))) {
             // CALL setCantAngle(InputFileData % rotors(iR) % BladeProps(I))
             f.service(76);
           }
           // k = k + 1
           f.set(72, (f.get(77) + v(std::int64_t(1))));
           loop_5_continue:;
         }
         loop_5_exit:;
       }
       loop_4_continue:;
     }
     loop_4_exit:;
   }
   // CALL Init_AFIparams(InputFileData, p % AFI, UnEcho, p % RootName, ErrStat2, ErrMsg2)
   f.service(78);
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   // p % Skew_Mod = InputFileData % Skew_Mod
   f.set(80, f.get(79));
   // p % UA_Flag = InputFileData % UA_Init % UAMod > UA_None
   f.set(82, compare(f.get(81), f.get(61), Relation::gt));
   // p % CompAeroMaps = InitInp % CompAeroMaps
   f.set(83, f.get(58));
   // p % DT = InputFileData % DTAero
   f.set(85, f.get(84));
   // p % Wake_Mod = InputFileData % Wake_Mod
   f.set(86, f.get(46));
   {
     const auto loop_6_end = f.get(27).integer();
     const auto loop_6_step = std::int64_t(1);
     for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
       f.set(28, v(loop_6_i));
       if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
       // p % rotors(iR) % AeroProjMod = AeroProjMod(iR)
       f.set(87, f.get(45));
       // CALL WrScr('   AeroDyn: projMod: ' // TRIM(num2lstr(p % rotors(iR) % AeroProjMod)))
       f.service(88);
       // CALL SetParameters(InitInp, InputFileData, InputFileData % rotors(iR), p % rotors(iR), p, ErrStat2, ErrMsg2)
       f.service(89);
       // IF (failed()) RETURN
       if (bool(f.get(30))) {
         // RETURN
         return;
       }
       loop_6_continue:;
     }
     loop_6_exit:;
   }
   {
     const auto loop_7_end = f.get(27).integer();
     const auto loop_7_step = std::int64_t(1);
     for (auto loop_7_i = v(std::int64_t(1)).integer(); ; loop_7_i += loop_7_step) {
       f.set(28, v(loop_7_i));
       if (loop_7_step > 0 ? loop_7_i > loop_7_end : loop_7_i < loop_7_end) break;
       // p % rotors(iR) % TFinAero = InputFileData % rotors(iR) % TFinAero
       f.set(91, f.get(90));
       // p % rotors(iR) % TFin % TFinMod = InputFileData % rotors(iR) % TFin % TFinMod
       f.set(93, f.get(92));
       // p % rotors(iR) % TFin % TFinArea = InputFileData % rotors(iR) % TFin % TFinArea
       f.set(95, f.get(94));
       // p % rotors(iR) % TFin % TFinIndMod = InputFileData % rotors(iR) % TFin % TFinIndMod
       f.set(97, f.get(96));
       // p % rotors(iR) % TFin % TFinAFID = InputFileData % rotors(iR) % TFin % TFinAFID
       f.set(99, f.get(98));
       // p % rotors(iR) % TFin % TFinChord = InputFileData % rotors(iR) % TFin % TFinChord
       f.set(101, f.get(100));
       // p % rotors(iR) % TFin % TFinKp = InputFileData % rotors(iR) % TFin % TFinKp
       f.set(103, f.get(102));
       // p % rotors(iR) % TFin % TFinSigma = InputFileData % rotors(iR) % TFin % TFinSigma
       f.set(105, f.get(104));
       // p % rotors(iR) % TFin % TFinAStar = InputFileData % rotors(iR) % TFin % TFinAStar
       f.set(107, f.get(106));
       // p % rotors(iR) % TFin % TFinKv = InputFileData % rotors(iR) % TFin % TFinKv
       f.set(109, f.get(108));
       // p % rotors(iR) % TFin % TFinCDc = InputFileData % rotors(iR) % TFin % TFinCDc
       f.set(111, f.get(110));
       loop_7_continue:;
     }
     loop_7_exit:;
   }
   // IF (ASSOCIATED(InitInp % FlowField)) p % FlowField => InitInp % FlowField
   if (bool(f.get(112))) {
     // p % FlowField => InitInp % FlowField
     f.service(113);
   }
   // CALL Init_GSParam(InputFileData % GS, p % GS, InputFileData % AirDens, InitInp % MHK, InitInp % WtrDpth, errStat2, errMsg2)
   f.service(173);
   // IF (Failed()) RETURN
   if (bool(f.get(30))) {
     return;
   }
   if (bool(compare(f.get(27), v(std::int64_t(1)), Relation::ge))) {
     // p % rotors(1) % hasGSMod = p % GS % hasGSMod
     f.set(178, f.get(174));
     // p % rotors(1) % GSPotent = p % GS % GSPotent
     f.set(179, f.get(175));
     // p % rotors(1) % GSShadow = p % GS % GSShadow
     f.set(180, f.get(176));
     // p % rotors(1) % GSAero = p % GS % GSAero
     f.set(181, f.get(177));
   }
   {
     const auto loop_gs1_end = f.get(27).integer();
     for (auto loop_gs1_i = std::int64_t(2); ; loop_gs1_i += 1) {
       f.set(28, v(loop_gs1_i));
       if (loop_gs1_i > loop_gs1_end) break;
       // p % rotors(iR) % hasGSMod = p % GS % hasGSMod
       f.set(182, f.get(174));
       // p % rotors(iR) % GSPotent = p % GS % GSPotent
       f.set(183, f.get(175));
       // p % rotors(iR) % GSShadow = p % GS % GSShadow
       f.set(184, f.get(176));
       // p % rotors(iR) % GSAero = GSAero_none
       f.set(185, f.get(171));
     }
   }
   {
     const auto loop_8_end = f.get(27).integer();
     const auto loop_8_step = std::int64_t(1);
     for (auto loop_8_i = v(std::int64_t(1)).integer(); ; loop_8_i += loop_8_step) {
       f.set(28, v(loop_8_i));
       if (loop_8_step > 0 ? loop_8_i > loop_8_end : loop_8_i < loop_8_end) break;
       // CALL Init_u(u % rotors(iR), p % rotors(iR), p, InputFileData % rotors(iR), InitInp % MHK, InitInp % WtrDpth, InitInp % rotors(iR), errStat2, errMsg2)
       f.service(114);
       // IF (failed()) RETURN
       if (bool(f.get(30))) {
         // RETURN
         return;
       }
       loop_8_continue:;
     }
     loop_8_exit:;
   }
   {
     const auto loop_9_end = f.get(27).integer();
     const auto loop_9_step = std::int64_t(1);
     for (auto loop_9_i = v(std::int64_t(1)).integer(); ; loop_9_i += loop_9_step) {
       f.set(28, v(loop_9_i));
       if (loop_9_step > 0 ? loop_9_i > loop_9_end : loop_9_i < loop_9_end) break;
       if (bool(compare(f.get(115), f.get(116), Relation::ne))) {
         // CALL SetBuoyancyParameters(InputFileData % rotors(iR), u % rotors(iR), p % rotors(iR), ErrStat2, ErrMsg2)
         f.service(117);
         // IF (failed()) RETURN
         if (bool(f.get(30))) {
           // RETURN
           return;
         }
       }
       loop_9_continue:;
     }
     loop_9_exit:;
   }
   {
     const auto loop_10_end = f.get(27).integer();
     const auto loop_10_step = std::int64_t(1);
     for (auto loop_10_i = v(std::int64_t(1)).integer(); ; loop_10_i += loop_10_step) {
       f.set(28, v(loop_10_i));
       if (loop_10_step > 0 ? loop_10_i > loop_10_end : loop_10_i < loop_10_end) break;
       if (bool(compare(f.get(115), f.get(116), Relation::ne))) {
         // CALL SetAddedMassInertiaParameters(InputFileData % rotors(iR), p % rotors(iR), ErrStat2, ErrMsg2)
         f.service(118);
         // IF (failed()) RETURN
         if (bool(f.get(30))) {
           // RETURN
           return;
         }
       }
       loop_10_continue:;
     }
     loop_10_exit:;
   }
   if (bool(compare(f.get(119), f.get(120), Relation::ne))) {
     {
       const auto loop_11_end = f.get(27).integer();
       const auto loop_11_step = std::int64_t(1);
       for (auto loop_11_i = v(std::int64_t(1)).integer(); ; loop_11_i += loop_11_step) {
         f.set(28, v(loop_11_i));
         if (loop_11_step > 0 ? loop_11_i > loop_11_end : loop_11_i < loop_11_end) break;
         // CALL Init_BEMTmodule(InputFileData, InputFileData % rotors(iR), u % rotors(iR), m % rotors(iR) % BEMT_u(1), p % rotors(iR), p, x % rotors(iR) % BEMT, xd % rotors(iR) % BEMT, z % rotors(iR) % BEMT, OtherState % rotors(iR) % BEMT, m % rotors(iR) % BEMT_y, m % rotors(iR) % BEMT, ErrStat2, ErrMsg2)
         f.service(121);
         // IF (failed()) RETURN
         if (bool(f.get(30))) {
           // RETURN
           return;
         }
         // CALL BEMT_CopyInput(m % rotors(iR) % BEMT_u(1), m % rotors(iR) % BEMT_u(2), MESH_NEWCOPY, ErrStat2, ErrMsg2)
         f.service(122);
         // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
         f.service(123);
         if (bool(f.get(124))) {
           // CALL Init_AAmodule(InitInp % rotors(iR), InputFileData, InputFileData % rotors(iR), u % rotors(iR), m % rotors(iR) % AA_u, p % rotors(iR), p, xd % rotors(iR) % AA, OtherState % rotors(iR) % AA, m % rotors(iR) % AA_y, m % rotors(iR) % AA, AA_InitOut, ErrStat2, ErrMsg2)
           f.service(125);
           // IF (failed()) RETURN
           if (bool(f.get(30))) {
             // RETURN
             return;
           }
         }
         loop_11_continue:;
       }
       loop_11_exit:;
     }
   } else {
     // IF (.NOT. ALLOCATED(m % FVW_u)) ALLOCATE(m % FVW_u(3))
     if (bool(unary(f.get(126), "not"))) {
       // ALLOCATE(m % FVW_u(3))
       f.service(127);
     }
     // CALL Init_OLAF(InputFileData, u, m % FVW_u(1), p, x % FVW, xd % FVW, z % FVW, OtherState % FVW, m, ErrStat2, ErrMsg2)
     f.service(128);
     // IF (failed()) RETURN
     if (bool(f.get(30))) {
       // RETURN
       return;
     }
     {
       const auto loop_12_end = v(std::int64_t(3)).integer();
       const auto loop_12_step = std::int64_t(1);
       for (auto loop_12_i = v(std::int64_t(2)).integer(); ; loop_12_i += loop_12_step) {
         f.set(129, v(loop_12_i));
         if (loop_12_step > 0 ? loop_12_i > loop_12_end : loop_12_i < loop_12_end) break;
         // CALL FVW_CopyInput(m % FVW_u(1), m % FVW_u(i), MESH_NEWCOPY, ErrStat2, ErrMsg2)
         f.service(130);
         // IF (failed()) RETURN
         if (bool(f.get(30))) {
           // RETURN
           return;
         }
         loop_12_continue:;
       }
       loop_12_exit:;
     }
   }
   {
     const auto loop_13_end = f.get(27).integer();
     const auto loop_13_step = std::int64_t(1);
     for (auto loop_13_i = v(std::int64_t(1)).integer(); ; loop_13_i += loop_13_step) {
       f.set(28, v(loop_13_i));
       if (loop_13_step > 0 ? loop_13_i > loop_13_end : loop_13_i < loop_13_end) break;
       // CALL Init_y(y % rotors(iR), u % rotors(iR), p % rotors(iR), errStat2, errMsg2)
       f.service(131);
       // IF (failed()) RETURN
       if (bool(f.get(30))) {
         // RETURN
         return;
       }
       loop_13_continue:;
     }
     loop_13_exit:;
   }
   {
     const auto loop_14_end = f.get(27).integer();
     const auto loop_14_step = std::int64_t(1);
     for (auto loop_14_i = v(std::int64_t(1)).integer(); ; loop_14_i += loop_14_step) {
       f.set(28, v(loop_14_i));
       if (loop_14_step > 0 ? loop_14_i > loop_14_end : loop_14_i < loop_14_end) break;
       // CALL Init_MiscVars(m % rotors(iR), p % rotors(iR), p, u % rotors(iR), y % rotors(iR), errStat2, errMsg2)
       f.service(132);
       // IF (failed()) RETURN
       if (bool(f.get(30))) {
         // RETURN
         return;
       }
       loop_14_continue:;
     }
     loop_14_exit:;
   }
   {
     const auto loop_15_end = f.get(27).integer();
     const auto loop_15_step = std::int64_t(1);
     for (auto loop_15_i = v(std::int64_t(1)).integer(); ; loop_15_i += loop_15_step) {
       f.set(28, v(loop_15_i));
       if (loop_15_step > 0 ? loop_15_i > loop_15_end : loop_15_i < loop_15_end) break;
       // CALL Init_RotInflow(p % rotors(iR), m % Inflow(1) % RotInflow(iR), errStat2, ErrMsg2)
       f.service(133);
       // IF (Failed()) RETURN
       if (bool(f.get(134))) {
         // RETURN
         return;
       }
       loop_15_continue:;
     }
     loop_15_exit:;
   }
   // CALL AllocAry(m % Inflow(1) % GSInflow % InflowVel, 3_IntKi, p % GS % NNodes, 'GSInflow%InflowVel', ErrStat2, ErrMsg2)
   f.service(186);
   // IF (Failed()) RETURN
   if (bool(f.get(134))) {
     return;
   }
   // m % Inflow(1) % GSInflow % InflowVel = 0.0_ReKi
   f.set(187, v(0.0));
   // CALL AD_CopyInflowType(m % Inflow(1), m % Inflow(2), MESH_NEWCOPY, ErrStat2, ErrMsg2)
   f.service(135);
   // IF (Failed()) RETURN
   if (bool(f.get(134))) {
     // RETURN
     return;
   }
   // CALL AD_CopyInflowType(m % Inflow(1), m % Inflow(3), MESH_NEWCOPY, ErrStat2, ErrMsg2)
   f.service(136);
   // IF (Failed()) RETURN
   if (bool(f.get(134))) {
     // RETURN
     return;
   }
   // CALL Init_States(m, p, OtherState, errStat2, errMsg2)
   f.service(137);
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   // InitOut % Ver = AD_Ver
   f.service(138);
   {
     const auto loop_16_end = f.get(27).integer();
     const auto loop_16_step = std::int64_t(1);
     for (auto loop_16_i = v(std::int64_t(1)).integer(); ; loop_16_i += loop_16_step) {
       f.set(28, v(loop_16_i));
       if (loop_16_step > 0 ? loop_16_i > loop_16_end : loop_16_i < loop_16_end) break;
       // CALL AD_SetInitOut(InitInp % MHK, InitInp % WtrDpth, p % rotors(iR), p, InputFileData % rotors(iR), AA_InitOut, InitOut % rotors(iR), errStat2, errMsg2)
       f.service(139);
       // IF (failed()) RETURN
       if (bool(f.get(30))) {
         // RETURN
         return;
       }
       loop_16_continue:;
     }
     loop_16_exit:;
   }
   if (bool(f.get(140))) {
     {
       const auto loop_17_end = f.get(141).integer();
       const auto loop_17_step = std::int64_t(1);
       for (auto loop_17_i = v(std::int64_t(1)).integer(); ; loop_17_i += loop_17_step) {
         f.set(129, v(loop_17_i));
         if (loop_17_step > 0 ? loop_17_i > loop_17_end : loop_17_i < loop_17_end) break;
         // IF (ALLOCATED(p % AFI(i) % X_Coord)) DEALLOCATE(p % AFI(i) % X_Coord)
         if (bool(f.get(142))) {
           // DEALLOCATE(p % AFI(i) % X_Coord)
           f.service(143);
         }
         // IF (ALLOCATED(p % AFI(i) % Y_Coord)) DEALLOCATE(p % AFI(i) % Y_Coord)
         if (bool(f.get(144))) {
           // DEALLOCATE(p % AFI(i) % Y_Coord)
           f.service(145);
         }
         loop_17_continue:;
       }
       loop_17_exit:;
     }
   }
   // InitOut % nNodesVel = 0
   f.set(146, v(std::int64_t(0)));
   {
     const auto loop_18_end = f.get(27).integer();
     const auto loop_18_step = std::int64_t(1);
     for (auto loop_18_i = v(std::int64_t(1)).integer(); ; loop_18_i += loop_18_step) {
       f.set(28, v(loop_18_i));
       if (loop_18_step > 0 ? loop_18_i > loop_18_end : loop_18_i < loop_18_end) break;
       // IF (u % rotors(iR) % HubMotion % committed) InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % HubMotion % nNodes
       if (bool(f.get(147))) {
         // InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % HubMotion % nNodes
         f.set(146, (f.get(148) + f.get(149)));
       }
       {
         const auto loop_19_end = f.get(150).integer();
         const auto loop_19_step = std::int64_t(1);
         for (auto loop_19_i = v(std::int64_t(1)).integer(); ; loop_19_i += loop_19_step) {
           f.set(72, v(loop_19_i));
           if (loop_19_step > 0 ? loop_19_i > loop_19_end : loop_19_i < loop_19_end) break;
           // IF (u % rotors(iR) % BladeMotion(k) % committed) InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % BladeMotion(k) % nNodes
           if (bool(f.get(151))) {
             // InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % BladeMotion(k) % nNodes
             f.set(146, (f.get(148) + f.get(152)));
           }
           loop_19_continue:;
         }
         loop_19_exit:;
       }
       // IF (u % rotors(iR) % TowerMotion % committed) InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % TowerMotion % nNodes
       if (bool(f.get(153))) {
         // InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % TowerMotion % nNodes
         f.set(146, (f.get(148) + f.get(154)));
       }
       // IF (u % rotors(iR) % NacelleMotion % committed) InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % NacelleMotion % nNodes
       if (bool(f.get(155))) {
         // InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % NacelleMotion % nNodes
         f.set(146, (f.get(148) + f.get(156)));
       }
       // IF (u % rotors(iR) % TFinMotion % committed) InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % TFinMotion % nNodes
       if (bool(f.get(157))) {
         // InitOut % nNodesVel = InitOut % nNodesVel + u % rotors(iR) % TFinMotion % nNodes
         f.set(146, (f.get(148) + f.get(158)));
       }
       loop_18_continue:;
     }
     loop_18_exit:;
   }
   {
     const auto loop_20_end = f.get(27).integer();
     const auto loop_20_step = std::int64_t(1);
     for (auto loop_20_i = v(std::int64_t(1)).integer(); ; loop_20_i += loop_20_step) {
       f.set(28, v(loop_20_i));
       if (loop_20_step > 0 ? loop_20_i > loop_20_end : loop_20_i < loop_20_end) break;
       // CALL AD_InitVars(iR, u % rotors(iR), p % rotors(iR), x % rotors(iR), z % rotors(iR), OtherState % rotors(iR), y % rotors(iR), m % rotors(iR), InitOut % rotors(iR), InputFileData % rotors(iR), InitInp % Linearize, InitInp % CompAeroMaps, ErrStat2, ErrMsg2)
       f.service(159);
       // IF (failed()) RETURN
       if (bool(f.get(30))) {
         // RETURN
         return;
       }
       loop_20_continue:;
     }
     loop_20_exit:;
   }
   // CALL ad_copyinput(u, m % u_perturb, mesh_newcopy, errstat2, errmsg2)
   f.service(160);
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   // CALL ad_copyoutput(y, m % y_lin, mesh_newcopy, errstat2, errmsg2)
   f.service(161);
   // IF (failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   if (bool(f.get(162))) {
     {
       const auto loop_21_end = f.get(27).integer();
       const auto loop_21_step = std::int64_t(1);
       for (auto loop_21_i = v(std::int64_t(1)).integer(); ; loop_21_i += loop_21_step) {
         f.set(28, v(loop_21_i));
         if (loop_21_step > 0 ? loop_21_i > loop_21_end : loop_21_i < loop_21_end) break;
         // CALL AD_PrintSum(InputFileData, p % rotors(iR), p, u, y, NumBlades(iR), InputFileData % rotors(iR) % BladeProps(:), ErrStat2, ErrMsg2)
         f.service(163);
         // IF (failed()) RETURN
         if (bool(f.get(30))) {
           // RETURN
           return;
         }
         loop_21_continue:;
       }
       loop_21_exit:;
     }
     if (bool(f.get(174))) {
       // CALL AD_PrintSum_GS(p % GS, p, u % rotors(1), ErrStat2, ErrMsg2); IF (Failed()) RETURN
       f.service(188);
       if (bool(f.get(30))) {
         return;
       }
     }
   }
   // Interval = p % DT
   f.set(165, f.get(164));
   // CALL Cleanup
   f.service(166);
}
void AeroDyn_AD_Init_Fatal(Frame& f) {
   // CALL SetErrStat(ErrID_Fatal, errMsg_in, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // CALL Cleanup
   f.service(2);
}
void AeroDyn_AD_Init_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
   // IF (Failed) CALL Cleanup
   if (bool(f.get(5))) {
     // CALL Cleanup
     f.service(6);
   }
}
void AeroDyn_AD_Init_Cleanup(Frame& f) {
   // CALL AD_DestroyInputFile(InputFileData, ErrStat2, ErrMsg2)
   f.service(1);
   // CALL NWTC_Library_Destroyfileinfotype(FileInfo_In, ErrStat2, ErrMsg2)
   f.service(2);
   // CALL AA_DestroyInitOutput(AA_InitOut, ErrStat2, ErrMsg2)
   f.service(3);
   // IF (ALLOCATED(NumBlades)) DEALLOCATE(NumBlades)
   if (bool(f.get(4))) {
     // DEALLOCATE(NumBlades)
     f.service(5);
   }
   // IF (ALLOCATED(AeroProjMod)) DEALLOCATE(AeroProjMod)
   if (bool(f.get(6))) {
     // DEALLOCATE(AeroProjMod)
     f.service(7);
   }
   // IF (ALLOCATED(calcCrvAngle)) DEALLOCATE(calcCrvAngle)
   if (bool(f.get(8))) {
     // DEALLOCATE(calcCrvAngle)
     f.service(9);
   }
   // IF (UnEcho > 0) CLOSE(UNIT = UnEcho)
   if (bool(compare(f.get(10), v(std::int64_t(0)), Relation::gt))) {
     // CLOSE(UNIT = UnEcho)
     f.service(11);
   }
}
void AeroDyn_AD_ReInit(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ''
   f.set(3, text(""));
   if (bool(unary(f.get(4), "not"))) {
     // CALL SetErrStat(ErrID_Fatal, 'When AD is reinitialized, DT must not change.', ErrStat, ErrMsg, RoutineName)
     f.service(5);
     // RETURN
     return;
   }
   if (bool(compare(f.get(6), f.get(7), Relation::ne))) {
     {
       const auto loop_1_end = f.get(8).integer();
       const auto loop_1_step = std::int64_t(1);
       for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
         f.set(9, v(loop_1_i));
         if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
         // CALL BEMT_ReInit(p % rotors(iR) % BEMT, x % rotors(iR) % BEMT, xd % rotors(iR) % BEMT, z % rotors(iR) % BEMT, OtherState % rotors(iR) % BEMT, m % rotors(iR) % BEMT, ErrStat, ErrMsg)
         f.service(10);
         if (bool(f.get(11))) {
           // CALL UA_ReInit(p % rotors(iR) % BEMT % UA, x % rotors(iR) % BEMT % UA, xd % rotors(iR) % BEMT % UA, OtherState % rotors(iR) % BEMT % UA, m % rotors(iR) % BEMT % UA, ErrStat2, ErrMsg2)
           f.service(12);
           // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
           f.service(13);
         }
         loop_1_continue:;
       }
       loop_1_exit:;
     }
   } else {
     // ErrStat = ErrID_Fatal
     f.set(2, f.get(14));
     // ErrMsg = 'AD_ReInit: Cannot reinitialize AeroDyn with OLAF'
     f.set(3, text("AD_ReInit: Cannot reinitialize AeroDyn with OLAF"));
   }
}
void AeroDyn_Init_MiscVars(Frame& f) {
   // errStat = ErrID_None
   f.set(2, f.get(1));
   // errMsg = ""
   f.set(3, text(""));
   // CALL AllocAry(m % DisturbedInflow, 3_IntKi, p % NumBlNds, p % numBlades, 'm%DisturbedInflow', ErrStat2, ErrMsg2)
   f.service(4);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(5);
   if (bool(v(bool((f.get(6))) && bool(((compare(f.get(7), f.get(8), Relation::eq))))))) {
     // CALL allocary(m % sectavginflow, 3_intki, p % numblnds, p % numblades, 'm%SectAvgInflow', errstat2, errmsg2)
     f.service(9);
     // IF (failed()) RETURN
     if (bool(f.get(10))) {
       // RETURN
       return;
     }
   }
   // CALL AllocAry(m % orientationAnnulus, 3_IntKi, 3_IntKi, p % NumBlNds, p % numBlades, 'm%orientationAnnulus', ErrStat2, ErrMsg2)
   f.service(11);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(12);
   // CALL AllocAry(m % R_li, 3_IntKi, 3_IntKi, p % NumBlNds, p % numBlades, 'm%R_li', ErrStat2, ErrMsg2)
   f.service(13);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(14);
   // CALL allocary(m % sigmacavit, p % numblnds, p % numblades, 'm%SigmaCavit', errstat2, errmsg2)
   f.service(15);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(16);
   // CALL allocary(m % sigmacavitcrit, p % numblnds, p % numblades, 'm%SigmaCavitCrit', errstat2, errmsg2)
   f.service(17);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(18);
   // CALL allocary(m % cavitwarnset, p % numblnds, p % numblades, 'm%CavitWarnSet', errstat2, errmsg2)
   f.service(19);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(20);
   // m % SigmaCavit = 0.0_ReKi
   f.set(21, v(0.0));
   // m % SigmaCavitCrit = 0.0_ReKi
   f.set(22, v(0.0));
   // m % CavitWarnSet = .FALSE.
   f.set(23, v(false));
   // ALLOCATE(m % AllOuts(0 : MaxOutPts), STAT = ErrStat2)
   f.service(24);
   if (bool(compare(f.get(25), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, "Error allocating AllOuts.", errStat, errMsg, RoutineName)
     f.service(26);
     // RETURN
     return;
   }
   // m % AllOuts = 0.0_ReKi
   f.set(27, v(0.0));
   // CALL AllocAry(m % W_Twr, p % NumTwrNds, 'm%W_Twr', ErrStat2, ErrMsg2)
   f.service(28);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(29);
   // CALL AllocAry(m % X_Twr, p % NumTwrNds, 'm%X_Twr', ErrStat2, ErrMsg2)
   f.service(30);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(31);
   // CALL AllocAry(m % Y_Twr, p % NumTwrNds, 'm%Y_Twr', ErrStat2, ErrMsg2)
   f.service(32);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(33);
   if (bool(v(bool(compare(f.get(34), f.get(35), Relation::ne)) || bool(compare(f.get(36), f.get(37), Relation::ne))))) {
     // CALL AllocAry(m % TwrClrnc, p % NumBlNds, p % NumBlades, 'm%TwrClrnc', ErrStat2, ErrMsg2)
     f.service(38);
     // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
     f.service(39);
   }
   if (bool(v(bool(compare(f.get(149), f.get(150), Relation::ne)) || bool(compare(f.get(151), f.get(152), Relation::ne))))) {
     // CALL AllocAry(m % GSClrnc, p % NumBlNds, p % NumBlades, 'm%GSClrnc', ErrStat2, ErrMsg2)
     f.service(153);
     // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
     f.service(39);
   }
   // CALL AllocAry(m % Cant, p % NumBlNds, p % NumBlades, 'm%Cant', ErrStat2, ErrMsg2)
   f.service(40);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(41);
   // CALL AllocAry(m % Toe, p % NumBlNds, p % NumBlades, 'm%Toe', ErrStat2, ErrMsg2)
   f.service(42);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(43);
   // CALL AllocAry(m % X, p % NumBlNds, p % NumBlades, 'm%X', ErrStat2, ErrMsg2)
   f.service(44);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(45);
   // CALL AllocAry(m % Y, p % NumBlNds, p % NumBlades, 'm%Y', ErrStat2, ErrMsg2)
   f.service(46);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(47);
   // CALL AllocAry(m % Z, p % NumBlNds, p % NumBlades, 'm%Z', ErrStat2, ErrMsg2)
   f.service(48);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(49);
   // CALL AllocAry(m % hub_theta_x_root, p % NumBlades, 'm%hub_theta_x_root', ErrStat2, ErrMsg2)
   f.service(50);
   // CALL AllocAry(m % M, p % NumBlNds, p % NumBlades, 'm%M', ErrStat2, ErrMsg2)
   f.service(51);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(52);
   // CALL AllocAry(m % Mx, p % NumBlNds, p % NumBlades, 'm%Mx', ErrStat2, ErrMsg2)
   f.service(53);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(54);
   // CALL AllocAry(m % My, p % NumBlNds, p % NumBlades, 'm%My', ErrStat2, ErrMsg2)
   f.service(55);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(56);
   // CALL AllocAry(m % Mz, p % NumBlNds, p % NumBlades, 'm%Mz', ErrStat2, ErrMsg2)
   f.service(57);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(58);
   // CALL AllocAry(m % Vind_i, 3, p % NumBlNds, p % NumBlades, 'm%Vind_i', ErrStat2, ErrMsg2)
   f.service(59);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(60);
   // ALLOCATE(m % B_L_2_H_P(p % NumBlades), STAT = ErrStat2)
   f.service(61);
   if (bool(compare(f.get(25), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, "Error allocating B_L_2_H_P mapping structure.", errStat, errMsg, RoutineName)
     f.service(62);
     // RETURN
     return;
   }
   // CALL MeshCopy(y % HubLoad, m % HubLoad, MESH_NEWCOPY, ErrStat2, ErrMsg2)
   f.service(63);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(64);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
     // RETURN
     return;
   }
   {
     const auto loop_1_end = f.get(67).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(68, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // CALL MeshMapCreate(y % BladeLoad(k), m % HubLoad, m % B_L_2_H_P(k), ErrStat2, ErrMsg2)
       f.service(69);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName // ':B_L_2_H_P(' // TRIM(Num2LStr(K)) // ')')
       f.service(70);
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
     // RETURN
     return;
   }
   // ALLOCATE(m % B_L_2_R_P(p % NumBlades), STAT = ErrStat2)
   f.service(71);
   if (bool(compare(f.get(25), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, "Error allocating B_L_2_R_P mapping structure.", errStat, errMsg, RoutineName)
     f.service(72);
     // RETURN
     return;
   }
   // ALLOCATE(m % BladeRootLoad(p % NumBlades), STAT = ErrStat2)
   f.service(73);
   if (bool(compare(f.get(25), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, "Error allocating BladeRootLoad mesh array.", errStat, errMsg, RoutineName)
     f.service(74);
     // RETURN
     return;
   }
   {
     const auto loop_2_end = f.get(67).integer();
     const auto loop_2_step = std::int64_t(1);
     for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
       f.set(68, v(loop_2_i));
       if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
       // CALL MeshCopy(SrcMesh = u % BladeRootMotion(k), DestMesh = m % BladeRootLoad(k), CtrlCode = MESH_SIBLING, IOS = COMPONENT_OUTPUT, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
       f.service(75);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
       f.service(76);
       loop_2_continue:;
     }
     loop_2_exit:;
   }
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
     // RETURN
     return;
   }
   {
     const auto loop_3_end = f.get(67).integer();
     const auto loop_3_step = std::int64_t(1);
     for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
       f.set(68, v(loop_3_i));
       if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
       // CALL MeshMapCreate(y % BladeLoad(k), m % BladeRootLoad(k), m % B_L_2_R_P(k), ErrStat2, ErrMsg2)
       f.service(77);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName // ':B_L_2_R_P(' // TRIM(Num2LStr(K)) // ')')
       f.service(78);
       loop_3_continue:;
     }
     loop_3_exit:;
   }
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
     // RETURN
     return;
   }
   if (bool(compare(f.get(79), f.get(80), Relation::ne))) {
     // ALLOCATE(m % BladeBuoyLoadPoint(p % NumBlades), STAT = ErrStat2)
     f.service(81);
     if (bool(compare(f.get(25), v(std::int64_t(0)), Relation::ne))) {
       // CALL SetErrStat(ErrID_Fatal, "Error allocating BladeBuoyLoadPoint mesh array.", errStat, errMsg, RoutineName)
       f.service(82);
       // RETURN
       return;
     }
     // ALLOCATE(m % BladeBuoyLoad(p % NumBlades), STAT = ErrStat2)
     f.service(83);
     if (bool(compare(f.get(25), v(std::int64_t(0)), Relation::ne))) {
       // CALL SetErrStat(ErrID_Fatal, "Error allocating BladeBuoyLoad mesh array.", errStat, errMsg, RoutineName)
       f.service(84);
       // RETURN
       return;
     }
     // ALLOCATE(m % B_P_2_B_L(p % NumBlades), STAT = ErrStat2)
     f.service(85);
     if (bool(compare(f.get(25), v(std::int64_t(0)), Relation::ne))) {
       // CALL SetErrStat(ErrID_Fatal, "Error allocating B_P_2_B_L mapping structure.", errStat, errMsg, RoutineName)
       f.service(86);
       // RETURN
       return;
     }
     {
       const auto loop_4_end = f.get(67).integer();
       const auto loop_4_step = std::int64_t(1);
       for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
         f.set(68, v(loop_4_i));
         if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
         // CALL MeshCreate(BlankMesh = m % BladeBuoyLoadPoint(k), IOS = COMPONENT_OUTPUT, Nnodes = p % NumBlNds, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
         f.service(87);
         // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
         f.service(88);
         // IF (ErrStat >= AbortErrLev) RETURN
         if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
           // RETURN
           return;
         }
         {
           const auto loop_5_end = f.get(89).integer();
           const auto loop_5_step = std::int64_t(1);
           for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
             f.set(90, v(loop_5_i));
             if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
             // CALL MeshPositionNode(m % BladeBuoyLoadPoint(k), j, u % BladeMotion(k) % Position(:, j), errStat2, errMsg2, u % BladeMotion(k) % RefOrientation(:, :, j))
             f.service(91);
             // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
             f.service(92);
             // CALL MeshConstructElement(m % BladeBuoyLoadPoint(k), ELEMENT_POINT, errStat2, errMsg2, p1 = j)
             f.service(93);
             // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
             f.service(94);
             loop_5_continue:;
           }
           loop_5_exit:;
         }
         // CALL MeshCommit(m % BladeBuoyLoadPoint(k), errStat2, errMsg2)
         f.service(95);
         // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName // ':BladeBuoyLoadPoint' // TRIM(num2lstr(k)))
         f.service(96);
         // IF (errStat >= AbortErrLev) RETURN
         if (bool(compare(f.get(97), f.get(66), Relation::ge))) {
           // RETURN
           return;
         }
         // m % BladeBuoyLoadPoint(k) % Force = 0.0_ReKi
         f.set(98, v(0.0));
         // m % BladeBuoyLoadPoint(k) % Moment = 0.0_ReKi
         f.set(99, v(0.0));
         loop_4_continue:;
       }
       loop_4_exit:;
     }
     {
       const auto loop_6_end = f.get(67).integer();
       const auto loop_6_step = std::int64_t(1);
       for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
         f.set(68, v(loop_6_i));
         if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
         // CALL MeshCreate(BlankMesh = m % BladeBuoyLoad(k), IOS = COMPONENT_OUTPUT, Nnodes = p % NumBlNds, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
         f.service(100);
         // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
         f.service(101);
         // IF (ErrStat >= AbortErrLev) RETURN
         if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
           // RETURN
           return;
         }
         {
           const auto loop_7_end = f.get(89).integer();
           const auto loop_7_step = std::int64_t(1);
           for (auto loop_7_i = v(std::int64_t(1)).integer(); ; loop_7_i += loop_7_step) {
             f.set(90, v(loop_7_i));
             if (loop_7_step > 0 ? loop_7_i > loop_7_end : loop_7_i < loop_7_end) break;
             // CALL MeshPositionNode(m % BladeBuoyLoad(k), j, u % BladeMotion(k) % Position(:, j), errStat2, errMsg2, u % BladeMotion(k) % RefOrientation(:, :, j))
             f.service(102);
             // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
             f.service(103);
             loop_7_continue:;
           }
           loop_7_exit:;
         }
         {
           const auto loop_8_end = (f.get(89) - v(std::int64_t(1))).integer();
           const auto loop_8_step = std::int64_t(1);
           for (auto loop_8_i = v(std::int64_t(1)).integer(); ; loop_8_i += loop_8_step) {
             f.set(90, v(loop_8_i));
             if (loop_8_step > 0 ? loop_8_i > loop_8_end : loop_8_i < loop_8_end) break;
             // CALL MeshConstructElement(m % BladeBuoyLoad(k), ELEMENT_LINE2, errStat2, errMsg2, p1 = j, p2 = j + 1)
             f.service(104);
             // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
             f.service(105);
             loop_8_continue:;
           }
           loop_8_exit:;
         }
         // CALL MeshCommit(m % BladeBuoyLoad(k), errStat2, errMsg2)
         f.service(106);
         // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName // ':BladeBuoyLoad' // TRIM(num2lstr(k)))
         f.service(107);
         // IF (errStat >= AbortErrLev) RETURN
         if (bool(compare(f.get(97), f.get(66), Relation::ge))) {
           // RETURN
           return;
         }
         // m % BladeBuoyLoad(k) % Force = 0.0_ReKi
         f.set(108, v(0.0));
         // m % BladeBuoyLoad(k) % Moment = 0.0_ReKi
         f.set(109, v(0.0));
         loop_6_continue:;
       }
       loop_6_exit:;
     }
     {
       const auto loop_9_end = f.get(67).integer();
       const auto loop_9_step = std::int64_t(1);
       for (auto loop_9_i = v(std::int64_t(1)).integer(); ; loop_9_i += loop_9_step) {
         f.set(68, v(loop_9_i));
         if (loop_9_step > 0 ? loop_9_i > loop_9_end : loop_9_i < loop_9_end) break;
         // CALL MeshMapCreate(m % BladeBuoyLoadPoint(k), m % BladeBuoyLoad(k), m % B_P_2_B_L(k), ErrStat2, ErrMsg2)
         f.service(110);
         // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName // ':B_P_2_B_L(' // TRIM(Num2LStr(K)) // ')')
         f.service(111);
         loop_9_continue:;
       }
       loop_9_exit:;
     }
     // IF (ErrStat >= AbortErrLev) RETURN
     if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
       // RETURN
       return;
     }
     if (bool(compare(f.get(112), v(std::int64_t(0)), Relation::gt))) {
       // CALL MeshCreate(BlankMesh = m % TwrBuoyLoadPoint, IOS = COMPONENT_OUTPUT, Nnodes = p % NumTwrNds, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
       f.service(113);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
       f.service(114);
       // IF (ErrStat >= AbortErrLev) RETURN
       if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
         // RETURN
         return;
       }
       {
         const auto loop_10_end = f.get(112).integer();
         const auto loop_10_step = std::int64_t(1);
         for (auto loop_10_i = v(std::int64_t(1)).integer(); ; loop_10_i += loop_10_step) {
           f.set(90, v(loop_10_i));
           if (loop_10_step > 0 ? loop_10_i > loop_10_end : loop_10_i < loop_10_end) break;
           // CALL MeshPositionNode(m % TwrBuoyLoadPoint, j, u % TowerMotion % Position(:, j), errStat2, errMsg2, u % TowerMotion % RefOrientation(:, :, j))
           f.service(115);
           // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
           f.service(116);
           // CALL MeshConstructElement(m % TwrBuoyLoadPoint, ELEMENT_POINT, errStat2, errMsg2, p1 = j)
           f.service(117);
           // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
           f.service(118);
           loop_10_continue:;
         }
         loop_10_exit:;
       }
       // CALL MeshCommit(m % TwrBuoyLoadPoint, errStat2, errMsg2)
       f.service(119);
       // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName // ':TwrBuoyLoadPoint')
       f.service(120);
       // IF (errStat >= AbortErrLev) RETURN
       if (bool(compare(f.get(97), f.get(66), Relation::ge))) {
         // RETURN
         return;
       }
       // m % TwrBuoyLoadPoint % Force = 0.0_ReKi
       f.set(121, v(0.0));
       // m % TwrBuoyLoadPoint % Moment = 0.0_ReKi
       f.set(122, v(0.0));
       // CALL MeshCreate(BlankMesh = m % TwrBuoyLoad, IOS = COMPONENT_OUTPUT, Nnodes = p % NumTwrNds, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
       f.service(123);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
       f.service(124);
       // IF (ErrStat >= AbortErrLev) RETURN
       if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
         // RETURN
         return;
       }
       {
         const auto loop_11_end = f.get(112).integer();
         const auto loop_11_step = std::int64_t(1);
         for (auto loop_11_i = v(std::int64_t(1)).integer(); ; loop_11_i += loop_11_step) {
           f.set(90, v(loop_11_i));
           if (loop_11_step > 0 ? loop_11_i > loop_11_end : loop_11_i < loop_11_end) break;
           // CALL MeshPositionNode(m % TwrBuoyLoad, j, u % TowerMotion % Position(:, j), errStat2, errMsg2, u % TowerMotion % RefOrientation(:, :, j))
           f.service(125);
           // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
           f.service(126);
           loop_11_continue:;
         }
         loop_11_exit:;
       }
       {
         const auto loop_12_end = (f.get(112) - v(std::int64_t(1))).integer();
         const auto loop_12_step = std::int64_t(1);
         for (auto loop_12_i = v(std::int64_t(1)).integer(); ; loop_12_i += loop_12_step) {
           f.set(90, v(loop_12_i));
           if (loop_12_step > 0 ? loop_12_i > loop_12_end : loop_12_i < loop_12_end) break;
           // CALL MeshConstructElement(m % TwrBuoyLoad, ELEMENT_LINE2, errStat2, errMsg2, p1 = j, p2 = j + 1)
           f.service(127);
           // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
           f.service(128);
           loop_12_continue:;
         }
         loop_12_exit:;
       }
       // CALL MeshCommit(m % TwrBuoyLoad, errStat2, errMsg2)
       f.service(129);
       // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName // ':TwrBuoyLoad')
       f.service(130);
       // IF (errStat >= AbortErrLev) RETURN
       if (bool(compare(f.get(97), f.get(66), Relation::ge))) {
         // RETURN
         return;
       }
       // m % TwrBuoyLoad % Force = 0.0_ReKi
       f.set(131, v(0.0));
       // m % TwrBuoyLoad % Moment = 0.0_ReKi
       f.set(132, v(0.0));
       // CALL MeshMapCreate(m % TwrBuoyLoadPoint, m % TwrBuoyLoad, m % T_P_2_T_L, ErrStat2, ErrMsg2)
       f.service(133);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName // ':T_P_2_T_L')
       f.service(134);
       // IF (ErrStat >= AbortErrLev) RETURN
       if (bool(compare(f.get(65), f.get(66), Relation::ge))) {
         // RETURN
         return;
       }
       // CALL AllocAry(m % TwrFI, 3_IntKi, p % NumTwrNds, 'm%TwrFI', ErrStat2, ErrMsg2)
       f.service(135);
       // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
       f.service(136);
       // CALL AllocAry(m % TwrFA, 3_IntKi, p % NumTwrNds, 'm%TwrFA', ErrStat2, ErrMsg2)
       f.service(137);
       // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
       f.service(138);
     }
     // CALL AllocAry(m % BlFI, 3_IntKi, p % NumBlNds, p % numBlades, 'm%BlFI', ErrStat2, ErrMsg2)
     f.service(139);
     // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
     f.service(140);
     // CALL AllocAry(m % BlFA, 3_IntKi, p % NumBlNds, p % numBlades, 'm%BlFA', ErrStat2, ErrMsg2)
     f.service(141);
     // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
     f.service(142);
     // CALL AllocAry(m % BlMA, 3_IntKi, p % NumBlNds, p % numBlades, 'm%BlMA', ErrStat2, ErrMsg2)
     f.service(143);
     // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
     f.service(144);
   }
   if (bool(compare(f.get(112), v(std::int64_t(0)), Relation::gt))) {
     // m % W_Twr = 0.0_ReKi
     f.set(145, v(0.0));
     // m % X_Twr = 0.0_ReKi
     f.set(146, v(0.0));
     // m % Y_Twr = 0.0_ReKi
     f.set(147, v(0.0));
   }
   // m % FirstWarn_TowerStrike = .TRUE.
   f.set(148, v(true));
}
void AeroDyn_Init_MiscVars_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
}
void AeroDyn_Init_States(Frame& f) {
   // errStat = ErrID_None
   f.set(2, f.get(1));
   // errMsg = ""
   f.set(3, text(""));
   if (bool(f.get(4))) {
     // CALL AllocAry(OtherState % WakeLocationPoints, 3_IntKi, SIZE(m % FVW % r_wind, DIM = 2), ' OtherState%WakeLocationPoints', ErrStat2, ErrMsg2)
     f.service(5);
     // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
     f.service(6);
     // OtherState % WakeLocationPoints = m % FVW % r_wind
     f.set(8, f.get(7));
   }
}
void AeroDyn_Init_y(Frame& f) {
   // errStat = ErrID_None
   f.set(2, f.get(1));
   // errMsg = ""
   f.set(3, text(""));
   if (bool(compare(f.get(31), f.get(32), Relation::ne))) {
     // CALL MeshCopy(SrcMesh = u % GSMotion, DestMesh = y % GSLoad, CtrlCode = MESH_SIBLING, IOS = COMPONENT_OUTPUT, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
     f.service(33);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(10);
     // IF (ErrStat >= AbortErrLev) RETURN
     if (bool(compare(f.get(11), f.get(12), Relation::ge))) {
       // RETURN
       return;
     }
   }
   if (bool(v(bool(compare(f.get(4), v(std::int64_t(0)), Relation::gt)) && bool((v(bool(compare(f.get(5), f.get(6), Relation::ne)) || bool(compare(f.get(7), f.get(8), Relation::ne)))))))) {
     // CALL MeshCopy(SrcMesh = u % TowerMotion, DestMesh = y % TowerLoad, CtrlCode = MESH_SIBLING, IOS = COMPONENT_OUTPUT, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
     f.service(9);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(10);
     // IF (ErrStat >= AbortErrLev) RETURN
     if (bool(compare(f.get(11), f.get(12), Relation::ge))) {
       // RETURN
       return;
     }
   } else {
     // y % TowerLoad % nnodes = 0
     f.set(13, v(std::int64_t(0)));
   }
   // CALL MeshCopy(SrcMesh = u % NacelleMotion, DestMesh = y % NacelleLoad, CtrlCode = MESH_SIBLING, IOS = COMPONENT_OUTPUT, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
   f.service(14);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(15);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(11), f.get(12), Relation::ge))) {
     // RETURN
     return;
   }
   if (bool(f.get(16))) {
     // CALL MeshCopy(SrcMesh = u % TFinMotion, DestMesh = y % TFinLoad, CtrlCode = MESH_SIBLING, IOS = COMPONENT_OUTPUT, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
     f.service(17);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(18);
     // IF (ErrStat >= AbortErrLev) RETURN
     if (bool(compare(f.get(11), f.get(12), Relation::ge))) {
       // RETURN
       return;
     }
   } else {
     // y % TFinLoad % NNodes = 0
     f.set(19, v(std::int64_t(0)));
   }
   // CALL MeshCopy(SrcMesh = u % HubMotion, DestMesh = y % HubLoad, CtrlCode = MESH_SIBLING, IOS = COMPONENT_OUTPUT, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
   f.service(20);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(21);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(11), f.get(12), Relation::ge))) {
     // RETURN
     return;
   }
   // ALLOCATE(y % BladeLoad(p % numBlades), STAT = ErrStat2)
   f.service(22);
   if (bool(compare(f.get(23), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Error allocating y%BladeLoad.', ErrStat, ErrMsg, RoutineName)
     f.service(24);
     // RETURN
     return;
   }
   {
     const auto loop_1_end = f.get(25).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(26, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // CALL MeshCopy(SrcMesh = u % BladeMotion(k), DestMesh = y % BladeLoad(k), CtrlCode = MESH_SIBLING, IOS = COMPONENT_OUTPUT, force = .TRUE., moment = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
       f.service(27);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
       f.service(28);
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // CALL AllocAry(y % WriteOutput, p % NumOuts + p % AA % numOuts + p % BldNd_TotNumOuts, 'WriteOutput', errStat2, errMsg2)
   f.service(29);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(30);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(11), f.get(12), Relation::ge))) {
     // RETURN
     return;
   }
}
void AeroDyn_Init_u(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // CALL AllocAry(u % UserProp, p % NumBlNds, p % numBlades, 'u%UserProp', ErrStat2, ErrMsg2)
   f.service(4);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(5);
   // IF (errStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(6), f.get(7), Relation::ge))) {
     // RETURN
     return;
   }
   // u % UserProp = 0.0_ReKi
   f.set(8, v(0.0));
   if (bool(f.get(89))) {
     // CALL MeshCreate(BlankMesh = u % GSMotion, IOS = COMPONENT_INPUT, Nnodes = p_AD % GS % NNodes, ErrStat = ErrStat2, ErrMess = ErrMsg2, TranslationDisp = .TRUE., TranslationVel = .TRUE.)
     f.service(90);
     // IF (failed()) RETURN
     if (bool(f.get(31))) {
       return;
     }
     // nodeCntr = 0_IntKi
     f.set(91, v(std::int64_t(0)));
     {
       const auto loop_gs1_end = f.get(93).integer();
       for (auto loop_gs1_i = std::int64_t(1); ; loop_gs1_i += 1) {
         f.set(94, v(loop_gs1_i));
         if (loop_gs1_i > loop_gs1_end) break;
         // position = p_AD % GS % Joints(j) % position
         f.set(96, f.get(95));
         // nodeCntr = nodeCntr + 1_IntKi
         f.set(91, (f.get(92) + v(std::int64_t(1))));
         // CALL MeshPositionNode(u % GSMotion, nodeCntr, position, errStat2, errMsg2)
         f.service(97);
         // IF (failed()) RETURN
         if (bool(f.get(31))) {
           return;
         }
       }
     }
     {
       const auto loop_gs2_end = f.get(98).integer();
       for (auto loop_gs2_i = std::int64_t(1); ; loop_gs2_i += 1) {
         f.set(94, v(loop_gs2_i));
         if (loop_gs2_i > loop_gs2_end) break;
         // nnodes = p_AD % GS % Members(j) % NElements + 1_IntKi
         f.set(100, (f.get(99) + v(std::int64_t(1))));
         // p1 = p_AD % GS % Joints(p_AD % GS % Members(j) % NodeIndx(1)) % position
         f.set(103, f.get(102));
         // p2 = p_AD % GS % Joints(p_AD % GS % Members(j) % NodeIndx(nnodes)) % position
         f.set(105, f.get(104));
         {
           const auto loop_gs3_end = (f.get(101) - v(std::int64_t(1))).integer();
           for (auto loop_gs3_i = std::int64_t(2); ; loop_gs3_i += 1) {
             f.set(106, v(loop_gs3_i));
             if (loop_gs3_i > loop_gs3_end) break;
             // s = real(k - 1_IntKi, ReKi) / real(nnodes - 1_IntKi, ReKi)
             f.set(108, (intrinsic("real", {(f.get(107) - v(std::int64_t(1))), f.get(87)}) / intrinsic("real", {(f.get(101) - v(std::int64_t(1))), f.get(87)})));
             // position = p1 * (1.0_ReKi - s) + p2 * s
             f.set(96, ((f.get(110) * (v(1.0) - f.get(109))) + (f.get(111) * f.get(109))));
             // nodeCntr = nodeCntr + 1_IntKi
             f.set(91, (f.get(92) + v(std::int64_t(1))));
             // CALL MeshPositionNode(u % GSMotion, nodeCntr, position, errStat2, errMsg2)
             f.service(97);
             // IF (failed()) RETURN
             if (bool(f.get(31))) {
               return;
             }
           }
         }
       }
     }
     {
       const auto loop_gs4_end = f.get(92).integer();
       for (auto loop_gs4_i = std::int64_t(1); ; loop_gs4_i += 1) {
         f.set(94, v(loop_gs4_i));
         if (loop_gs4_i > loop_gs4_end) break;
         // CALL MeshConstructElement(u % GSMotion, ELEMENT_POINT, errStat2, errMsg2, j)
         f.service(112);
         // IF (failed()) RETURN
         if (bool(f.get(31))) {
           return;
         }
       }
     }
     // CALL MeshCommit(u % GSMotion, errStat2, errMsg2); IF (failed()) RETURN
     f.service(113);
     if (bool(f.get(31))) {
       return;
     }
     // u % GSMotion % TranslationDisp = 0.0_R8Ki
     f.set(114, v(0.0));
     // u % GSMotion % TranslationVel = 0.0_ReKi
     f.set(115, v(0.0));
   }
   if (bool(compare(f.get(9), v(std::int64_t(0)), Relation::gt))) {
     // CALL MeshCreate(BlankMesh = u % TowerMotion, IOS = COMPONENT_INPUT, Nnodes = p % NumTwrNds, ErrStat = ErrStat2, ErrMess = ErrMsg2, Orientation = .TRUE., TranslationDisp = .TRUE., TranslationVel = .TRUE., TranslationAcc = .TRUE.)
     f.service(10);
     // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
     f.service(11);
     // IF (errStat >= AbortErrLev) RETURN
     if (bool(compare(f.get(6), f.get(7), Relation::ge))) {
       // RETURN
       return;
     }
     // position = InitInp % originInit
     f.set(13, f.get(12));
     {
       const auto loop_1_end = f.get(9).integer();
       const auto loop_1_step = std::int64_t(1);
       for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
         f.set(14, v(loop_1_i));
         if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
         if (bool(compare(f.get(15), f.get(16), Relation::eq))) {
           // position(3) = InputFileData % TwrElev(j) - WtrDpth
           f.set(19, (f.get(17) - f.get(18)));
         } else {
           // position(3) = InputFileData % TwrElev(j)
           f.set(19, f.get(17));
         }
         // CALL MeshPositionNode(u % TowerMotion, j, position, errStat2, errMsg2)
         f.service(20);
         // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
         f.service(21);
         loop_1_continue:;
       }
       loop_1_exit:;
     }
     {
       const auto loop_2_end = (f.get(9) - v(std::int64_t(1))).integer();
       const auto loop_2_step = std::int64_t(1);
       for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
         f.set(14, v(loop_2_i));
         if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
         // CALL MeshConstructElement(u % TowerMotion, ELEMENT_LINE2, errStat2, errMsg2, p1 = j, p2 = j + 1)
         f.service(22);
         // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
         f.service(23);
         loop_2_continue:;
       }
       loop_2_exit:;
     }
     // CALL MeshCommit(u % TowerMotion, errStat2, errMsg2)
     f.service(24);
     // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
     f.service(25);
     // IF (errStat >= AbortErrLev) RETURN
     if (bool(compare(f.get(6), f.get(7), Relation::ge))) {
       // RETURN
       return;
     }
     // u % TowerMotion % Orientation = u % TowerMotion % RefOrientation
     f.set(27, f.get(26));
     // u % TowerMotion % TranslationDisp = 0.0_R8Ki
     f.set(28, v(0.0));
     // u % TowerMotion % TranslationVel = 0.0_ReKi
     f.set(29, v(0.0));
   }
   // CALL CreateInputPointMesh(u % HubMotion, InitInp % HubPosition, InitInp % HubOrientation, errStat2, errMsg2, hasMotion = .TRUE., hasLoads = .FALSE., hasAcc = .FALSE.)
   f.service(30);
   // IF (Failed()) RETURN
   if (bool(f.get(31))) {
     // RETURN
     return;
   }
   if (bool(f.get(32))) {
     // position = InitInp % NacellePosition + MATMUL(TRANSPOSE(InitInp % NacelleOrientation), InputFileData % TFin % TFinRefP_n)
     f.set(13, (f.get(33) + intrinsic("matmul", {intrinsic("transpose", {f.get(34)}), f.get(35)})));
     // theta(1) = InputFileData % TFin % TFinAngles(1)
     f.set(37, f.get(36));
     // theta(2) = InputFileData % TFin % TFinAngles(2)
     f.set(39, f.get(38));
     // theta(3) = InputFileData % TFin % TFinAngles(3)
     f.set(41, f.get(40));
     // orientationL = EulerConstructZYX(theta)
     f.set(43, f.get(42));
     // orientation = MATMUL(orientationL, InitInp % NacelleOrientation)
     f.set(45, intrinsic("matmul", {f.get(44), f.get(34)}));
     // CALL CreateInputPointMesh(u % TFinMotion, position, orientation, errStat2, errMsg2, hasMotion = .TRUE., hasLoads = .FALSE., hasAcc = .FALSE.)
     f.service(46);
     // IF (Failed()) RETURN
     if (bool(f.get(31))) {
       // RETURN
       return;
     }
   } else {
     // u % TFinMotion % NNodes = 0
     f.set(47, v(std::int64_t(0)));
   }
   // ALLOCATE(u % BladeRootMotion(p % NumBlades), STAT = ErrStat2)
   f.service(48);
   if (bool(compare(f.get(49), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Error allocating u%BladeRootMotion array.', ErrStat, ErrMsg, RoutineName)
     f.service(50);
     // RETURN
     return;
   }
   {
     const auto loop_3_end = f.get(51).integer();
     const auto loop_3_step = std::int64_t(1);
     for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
       f.set(52, v(loop_3_i));
       if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
       // CALL CreateInputPointMesh(u % BladeRootMotion(k), InitInp % BladeRootPosition(:, k), InitInp % BladeRootOrientation(:, :, k), errStat2, errMsg2, hasMotion = .TRUE., hasLoads = .FALSE.)
       f.service(53);
       // IF (Failed()) RETURN
       if (bool(f.get(31))) {
         // RETURN
         return;
       }
       loop_3_continue:;
     }
     loop_3_exit:;
   }
   // ALLOCATE(u % BladeMotion(p % NumBlades), STAT = ErrStat2)
   f.service(54);
   if (bool(compare(f.get(49), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Error allocating u%BladeMotion array.', ErrStat, ErrMsg, RoutineName)
     f.service(55);
     // RETURN
     return;
   }
   {
     const auto loop_4_end = f.get(51).integer();
     const auto loop_4_step = std::int64_t(1);
     for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
       f.set(52, v(loop_4_i));
       if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
       // CALL MeshCreate(BlankMesh = u % BladeMotion(k), IOS = COMPONENT_INPUT, Nnodes = InputFileData % BladeProps(k) % NumBlNds, ErrStat = ErrStat2, ErrMess = ErrMsg2, Orientation = .TRUE., TranslationDisp = .TRUE., TranslationVel = .TRUE., RotationVel = .TRUE., TranslationAcc = .TRUE., RotationAcc = .TRUE.)
       f.service(56);
       // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
       f.service(57);
       // IF (errStat >= AbortErrLev) RETURN
       if (bool(compare(f.get(6), f.get(7), Relation::ge))) {
         // RETURN
         return;
       }
       {
         const auto loop_5_end = f.get(58).integer();
         const auto loop_5_step = std::int64_t(1);
         for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
           f.set(14, v(loop_5_i));
           if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
           // positionL(1) = InputFileData % BladeProps(k) % BlCrvAC(j)
           f.set(60, f.get(59));
           // positionL(2) = InputFileData % BladeProps(k) % BlSwpAC(j)
           f.set(62, f.get(61));
           // positionL(3) = InputFileData % BladeProps(k) % BlSpn(j)
           f.set(64, f.get(63));
           // position = u % BladeRootMotion(k) % Position(:, 1) + MATMUL(positionL, u % BladeRootMotion(k) % RefOrientation(:, :, 1))
           f.set(13, (f.get(65) + intrinsic("matmul", {f.get(66), f.get(67)})));
           // theta(1) = 0.0_R8Ki
           f.set(37, v(0.0));
           // theta(2) = InputFileData % BladeProps(k) % BlCrvAng(j)
           f.set(39, f.get(68));
           // theta(3) = - InputFileData % BladeProps(k) % BlTwist(j)
           f.set(41, unary(f.get(69), "-"));
           // orientationL = EulerConstruct(theta)
           f.set(43, f.get(70));
           // orientation = MATMUL(orientationL, u % BladeRootMotion(k) % RefOrientation(:, :, 1))
           f.set(45, intrinsic("matmul", {f.get(44), f.get(67)}));
           // CALL MeshPositionNode(u % BladeMotion(k), j, position, errStat2, errMsg2, orientation)
           f.service(71);
           // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
           f.service(72);
           loop_5_continue:;
         }
         loop_5_exit:;
       }
       {
         const auto loop_6_end = (f.get(58) - v(std::int64_t(1))).integer();
         const auto loop_6_step = std::int64_t(1);
         for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
           f.set(14, v(loop_6_i));
           if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
           // CALL MeshConstructElement(u % BladeMotion(k), ELEMENT_LINE2, errStat2, errMsg2, p1 = j, p2 = j + 1)
           f.service(73);
           // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
           f.service(74);
           loop_6_continue:;
         }
         loop_6_exit:;
       }
       // CALL MeshCommit(u % BladeMotion(k), errStat2, errMsg2)
       f.service(75);
       // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName // ':BladeMotion' // TRIM(num2lstr(k)))
       f.service(76);
       // IF (errStat >= AbortErrLev) RETURN
       if (bool(compare(f.get(6), f.get(7), Relation::ge))) {
         // RETURN
         return;
       }
       // u % BladeMotion(k) % Orientation = u % BladeMotion(k) % RefOrientation
       f.set(78, f.get(77));
       // u % BladeMotion(k) % TranslationDisp = 0.0_R8Ki
       f.set(79, v(0.0));
       // u % BladeMotion(k) % TranslationVel = 0.0_ReKi
       f.set(80, v(0.0));
       // u % BladeMotion(k) % RotationVel = 0.0_ReKi
       f.set(81, v(0.0));
       // u % BladeMotion(k) % TranslationAcc = 0.0_ReKi
       f.set(82, v(0.0));
       // u % BladeMotion(k) % RotationAcc = 0.0_ReKi
       f.set(83, v(0.0));
       if (bool(f.get(84))) {
         {
           const auto loop_7_end = f.get(58).integer();
           const auto loop_7_step = std::int64_t(1);
           for (auto loop_7_i = v(std::int64_t(1)).integer(); ; loop_7_i += loop_7_step) {
             f.set(14, v(loop_7_i));
             if (loop_7_step > 0 ? loop_7_i > loop_7_end : loop_7_i < loop_7_end) break;
             // u % BladeMotion(k) % TranslationVel(:, j) = cross_product(u % HubMotion % RefOrientation(1, :, 1) * InitInp % RotSpeed, u % BladeMotion(k) % Position(:, j) - u % HubMotion % Position(:, 1))
             f.set(86, f.get(85));
             loop_7_continue:;
           }
           loop_7_exit:;
         }
       }
       loop_4_continue:;
     }
     loop_4_exit:;
   }
   // position = REAL(InitInp % NacellePosition, ReKi)
   f.set(13, intrinsic("real", {f.get(33), f.get(87)}));
   // CALL CreateInputPointMesh(u % NacelleMotion, position, InitInp % NacelleOrientation, errStat2, errMsg2, hasMotion = .TRUE., hasLoads = .FALSE., hasAcc = .FALSE.)
   f.service(88);
   // IF (Failed()) RETURN
   if (bool(f.get(31))) {
     // RETURN
     return;
   }
}
void AeroDyn_Init_u_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
}
void AeroDyn_Init_RotInflow(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // ALLOCATE(RotInflow % Blade(p % numBlades), STAT = ErrStat2)
   f.service(4);
   if (bool(compare(f.get(5), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Error allocating RotInflow%Blade', errStat, errMsg, RoutineName)
     f.service(6);
     // IF (Failed()) RETURN
     if (bool(f.get(7))) {
       // RETURN
       return;
     }
   }
   {
     const auto loop_1_end = f.get(8).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(9, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // CALL AllocAry(RotInflow % Blade(k) % InflowVel, 3_IntKi, p % NumBlNds, 'RotInflow%Blade(k)%InflowVel', ErrStat2, ErrMsg2)
       f.service(10);
       // IF (Failed()) RETURN
       if (bool(f.get(7))) {
         // RETURN
         return;
       }
       // RotInflow % Blade(k) % InflowVel = 0.0_ReKi
       f.set(11, v(0.0));
       if (bool(compare(f.get(12), f.get(22), Relation::ne))) {  // pin: p%MHK /= MHK_None
         // CALL AllocAry(RotInflow % Blade(k) % InflowAcc, 3_IntKi, p % NumBlNds, 'RotInflow%Blade(k)%InflowAcc', ErrStat2, ErrMsg2)
         f.service(13);
         // IF (Failed()) RETURN
         if (bool(f.get(7))) {
           // RETURN
           return;
         }
         // RotInflow % Blade(k) % InflowAcc = 0.0_ReKi
         f.set(14, v(0.0));
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // CALL AllocAry(RotInflow % Tower % InflowVel, 3_IntKi, p % NumTwrNds, 'RotInflow%Tower%InflowVel', ErrStat2, ErrMsg2)
   f.service(15);
   // IF (Failed()) RETURN
   if (bool(f.get(7))) {
     // RETURN
     return;
   }
   if (bool(compare(f.get(12), f.get(22), Relation::ne))) {  // pin: p%MHK /= MHK_None
     // CALL AllocAry(RotInflow % Tower % InflowAcc, 3_IntKi, p % NumTwrNds, 'RotInflow%Tower%InflowAcc', ErrStat2, ErrMsg2)
     f.service(16);
     // IF (Failed()) RETURN
     if (bool(f.get(7))) {
       // RETURN
       return;
     }
   }
   // RotInflow % InflowOnHub = 0.0_ReKi
   f.set(17, v(0.0));
   // RotInflow % InflowOnNacelle = 0.0_ReKi
   f.set(18, v(0.0));
   // RotInflow % InflowOnTailFin = 0.0_ReKi
   f.set(19, v(0.0));
   // RotInflow % AvgDiskVel = 0.0_ReKi
   f.set(20, v(0.0));
   // RotInflow % Tower % InflowVel = 0.0_ReKi
   f.set(21, v(0.0));
}
void AeroDyn_Init_RotInflow_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
}
void AeroDyn_SetParameters(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // p_AD % UA_Flag = InputFileData % UA_Init % UAMod > UA_None
   f.set(6, compare(f.get(4), f.get(5), Relation::gt));
   // p_AD % CompAeroMaps = InitInp % CompAeroMaps
   f.set(8, f.get(7));
   // p_AD % CompSeaSt = InitInp % CompSeaSt
   f.set(10, f.get(9));
   // p_AD % SectAvg = InputFileData % SectAvg
   f.set(12, f.get(11));
   // p_AD % SA_Weighting = InputFileData % SA_Weighting
   f.set(14, f.get(13));
   // p_AD % SA_PsiBwd = InputFileData % SA_PsiBwd * D2R
   f.set(17, (f.get(15) * f.get(16)));
   // p_AD % SA_PsiFwd = InputFileData % SA_PsiFwd * D2R
   f.set(19, (f.get(18) * f.get(16)));
   // p_AD % SA_nPerSec = InputFileData % SA_nPerSec
   f.set(21, f.get(20));
   // p % MHK = InitInp % MHK
   f.set(23, f.get(22));
   // p % DBEMT_Mod = InputFileData % DBEMT_Mod
   f.set(25, f.get(24));
   // p % TwrPotent = InputFileData % TwrPotent
   f.set(27, f.get(26));
   // p % TwrShadow = InputFileData % TwrShadow
   f.set(29, f.get(28));
   // p % TwrAero = InputFileData % TwrAero
   f.set(31, f.get(30));
   // p % GSPotent = InputFileData % GS % GSPotent
   f.set(122, f.get(121));
   // p % GSShadow = InputFileData % GS % GSShadow
   f.set(124, f.get(123));
   // p % GSAero = InputFileData % GS % GSAero
   f.set(126, f.get(125));
   // p % CavitCheck = InputFileData % CavitCheck
   f.set(33, f.get(32));
   // p % NacelleDrag = InputFileData % NacelleDrag
   f.set(35, f.get(34));
   // p % NacArea = RotData % NacArea
   f.set(37, f.get(36));
   // p % NacCd = RotData % NacCd
   f.set(39, f.get(38));
   // p % NacDragAC = RotData % NacDragAC
   f.set(41, f.get(40));
   // p % CompAA = InputFileData % CompAA
   f.set(43, f.get(42));
   if (bool(compare(f.get(44), v(std::int64_t(0)), Relation::gt))) {
     // p % NumBlNds = RotData % BladeProps(1) % NumBlNds
     f.set(46, f.get(45));
   } else {
     // p % NumBlNds = 0
     f.set(46, v(std::int64_t(0)));
   }
   if (bool(v(bool(compare(f.get(44), v(std::int64_t(0)), Relation::gt)) && bool(compare(f.get(47), f.get(48), Relation::ne))))) {
     // CALL AllocAry(p % BlCenBn, p % NumBlNds, p % NumBlades, 'BlCenBn', ErrStat2, ErrMsg2)
     f.service(49);
     // CALL AllocAry(p % BlCenBt, p % NumBlNds, p % NumBlades, 'BlCenBt', ErrStat2, ErrMsg2)
     f.service(50);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(51);
   }
   if (bool(v(bool(compare(f.get(52), v(std::int64_t(0)), Relation::gt)) && bool((v(bool(v(bool(v(bool(compare(f.get(53), f.get(54), Relation::ne)) || bool(compare(f.get(55), f.get(56), Relation::ne)))) || bool(compare(f.get(57), f.get(58), Relation::ne)))) || bool(compare(f.get(47), f.get(48), Relation::ne)))))))) {
     // p % NumTwrNds = RotData % NumTwrNds
     f.set(59, f.get(52));
     // CALL move_alloc(RotData % TwrDiam, p % TwrDiam)
     f.service(60);
     // CALL move_alloc(RotData % TwrCd, p % TwrCd)
     f.service(61);
     // CALL move_alloc(RotData % TwrTI, p % TwrTI)
     f.service(62);
     // CALL move_alloc(RotData % TwrCb, p % TwrCb)
     f.service(63);
     // CALL move_alloc(RotData % TwrCp, p % TwrCp)
     f.service(64);
     // CALL move_alloc(RotData % TwrCa, p % TwrCa)
     f.service(65);
   } else {
     // p % NumTwrNds = 0
     f.set(59, v(std::int64_t(0)));
   }
   if (bool(compare(f.get(47), f.get(48), Relation::ne))) {
     {
       const auto loop_1_end = f.get(44).integer();
       const auto loop_1_step = std::int64_t(1);
       for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
         f.set(66, v(loop_1_i));
         if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
         // p % BlCenBn(:, k) = RotData % BladeProps(k) % BlCenBn
         f.set(68, f.get(67));
         // p % BlCenBt(:, k) = RotData % BladeProps(k) % BlCenBt
         f.set(70, f.get(69));
         loop_1_continue:;
       }
       loop_1_exit:;
     }
   }
   // p % VolHub = RotData % VolHub
   f.set(72, f.get(71));
   // p % HubCenBx = RotData % HubCenBx
   f.set(74, f.get(73));
   // p % VolNac = RotData % VolNac
   f.set(76, f.get(75));
   // p % NacCenB = RotData % NacCenB
   f.set(78, f.get(77));
   // p % VolBl = 0.0_ReKi
   f.set(79, v(0.0));
   // p % VolTwr = 0.0_ReKi
   f.set(80, v(0.0));
   // p % Gravity = InitInp % Gravity
   f.set(82, f.get(81));
   // p % AirDens = InputFileData % AirDens
   f.set(84, f.get(83));
   // p % KinVisc = InputFileData % KinVisc
   f.set(86, f.get(85));
   // p % Patm = InputFileData % Patm
   f.set(88, f.get(87));
   // p % Pvap = InputFileData % Pvap
   f.set(90, f.get(89));
   // p % SpdSound = InputFileData % SpdSound
   f.set(92, f.get(91));
   // p % WtrDpth = InitInp % WtrDpth
   f.set(94, f.get(93));
   // p % MSL2SWL = InitInp % MSL2SWL
   f.set(96, f.get(95));
   // CALL AllocAry(p % BlTwist, p % NumBlNds, p % numBlades, 'p%BlTwist', ErrStat2, ErrMsg2)
   f.service(97);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(98);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(99), f.get(100), Relation::ge))) {
     // RETURN
     return;
   }
   {
     const auto loop_2_end = f.get(101).integer();
     const auto loop_2_step = std::int64_t(1);
     for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
       f.set(66, v(loop_2_i));
       if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
       {
         const auto loop_3_end = f.get(102).integer();
         const auto loop_3_step = std::int64_t(1);
         for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
           f.set(103, v(loop_3_i));
           if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
           // p % BlTwist(j, k) = RotData % BladeProps(k) % BlTwist(j)
           f.set(105, f.get(104));
           loop_3_continue:;
         }
         loop_3_exit:;
       }
       loop_2_continue:;
     }
     loop_2_exit:;
   }
   // p % numOuts = InputFileData % NumOuts
   f.set(107, f.get(106));
   // p % NBlOuts = InputFileData % NBlOuts
   f.set(109, f.get(108));
   // p % BlOutNd = InputFileData % BlOutNd
   f.set(111, f.get(110));
   if (bool(compare(f.get(112), v(std::int64_t(0)), Relation::gt))) {
     // p % NTwOuts = InputFileData % NTwOuts
     f.set(114, f.get(113));
     // p % TwOutNd = InputFileData % TwOutNd
     f.set(116, f.get(115));
   } else {
     // p % NTwOuts = 0
     f.set(114, v(std::int64_t(0)));
   }
   // CALL SetOutParam(InputFileData % OutList, p, p_AD, ErrStat2, ErrMsg2)
   f.service(117);
   // CALL setErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(118);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(99), f.get(100), Relation::ge))) {
     // RETURN
     return;
   }
   // CALL AllBldNdOuts_SetParameters(InputFileData, p, p_AD, ErrStat2, ErrMsg2)
   f.service(119);
   // CALL setErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(120);
}
void AeroDyn_SetBuoyancyParameters(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // tempVolBl = 0.0_ReKi
   f.set(4, v(0.0));
   // CALL AllocAry(p % BlRad, p % NumBlNds, p % NumBlades, 'BlRad', ErrStat2, ErrMsg2)
   f.service(5);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(6);
   // CALL AllocAry(p % BlDL, p % NumBlNds - 1, p % NumBlades, 'BlDL', ErrStat2, ErrMsg2)
   f.service(7);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(8);
   // CALL AllocAry(p % BlTaper, p % NumBlNds - 1, p % NumBlades, 'BlTaper', ErrStat2, ErrMsg2)
   f.service(9);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(10);
   // CALL AllocAry(p % BlAxCent, p % NumBlNds - 1, p % NumBlades, 'BlAxCent', ErrStat2, ErrMsg2)
   f.service(11);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(12);
   if (bool(compare(f.get(13), v(std::int64_t(0)), Relation::gt))) {
     // CALL AllocAry(p % TwrRad, p % NumTwrNds, 'TwrRad', ErrStat2, ErrMsg2)
     f.service(14);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(15);
     // CALL AllocAry(p % TwrDL, p % NumTwrNds - 1, 'TwrDL', ErrStat2, ErrMsg2)
     f.service(16);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(17);
     // CALL AllocAry(p % TwrTaper, p % NumTwrNds - 1, 'TwrTaper', ErrStat2, ErrMsg2)
     f.service(18);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(19);
     // CALL AllocAry(p % TwrAxCent, p % NumTwrNds - 1, 'TwrAxCent', ErrStat2, ErrMsg2)
     f.service(20);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(21);
   }
   {
     const auto loop_1_end = f.get(22).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(23, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       {
         const auto loop_2_end = f.get(24).integer();
         const auto loop_2_step = std::int64_t(1);
         for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
           f.set(25, v(loop_2_i));
           if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
           // p % BlRad(j, k) = InputFileData % BladeProps(k) % BlChord(j) * SQRT(InputFileData % BladeProps(k) % BlCb(j)) / 2
           f.set(28, ((f.get(26) * intrinsic("sqrt", {f.get(27)})) / v(std::int64_t(2))));
           loop_2_continue:;
         }
         loop_2_exit:;
       }
       {
         const auto loop_3_end = (f.get(24) - v(std::int64_t(1))).integer();
         const auto loop_3_step = std::int64_t(1);
         for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
           f.set(25, v(loop_3_i));
           if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
           // posCBu = MATMUL([InputFileData % BladeProps(k) % BlCenBn(j), InputFileData % BladeProps(k) % BlCenBt(j), 0.0_ReKi], u % BladeMotion(k) % RefOrientation(:, :, j)) + u % BladeMotion(k) % Position(:, j)
           f.set(33, (intrinsic("matmul", {concatenate({f.get(29), f.get(30), v(0.0)}), f.get(31)}) + f.get(32)));
           // posCBuplus = MATMUL([InputFileData % BladeProps(k) % BlCenBn(j + 1), InputFileData % BladeProps(k) % BlCenBt(j + 1), 0.0_ReKi], u % BladeMotion(k) % RefOrientation(:, :, j + 1)) + u % BladeMotion(k) % Position(:, j + 1)
           f.set(38, (intrinsic("matmul", {concatenate({f.get(34), f.get(35), v(0.0)}), f.get(36)}) + f.get(37)));
           // p % BlDL(j, k) = SQRT((posCBuplus(1) - posCBu(1)) ** 2 + (posCBuplus(2) - posCBu(2)) ** 2 + (posCBuplus(3) - posCBu(3)) ** 2)
           f.set(45, intrinsic("sqrt", {((binary(((f.get(39) - f.get(40))), v(std::int64_t(2)), "**") + binary(((f.get(41) - f.get(42))), v(std::int64_t(2)), "**")) + binary(((f.get(43) - f.get(44))), v(std::int64_t(2)), "**"))}));
           // p % BlTaper(j, k) = (p % BlRad(j + 1, k) - p % BlRad(j, k)) / p % BlDL(j, k)
           f.set(49, (((f.get(46) - f.get(47))) / f.get(48)));
           if (bool(v(bool(compare(f.get(47), v(0.0), Relation::eq)) && bool(compare(f.get(46), v(0.0), Relation::eq))))) {
             // p % BlAxCent(j, k) = 0.0_ReKi
             f.set(50, v(0.0));
           } else {
             // p % BlAxCent(j, k) = (p % BlRad(j, k) ** 2 + 2.0_ReKi * p % BlRad(j, k) * p % BlRad(j + 1, k) + 3.0_ReKi * p % BlRad(j + 1, k) ** 2) / (4.0_ReKi * (p % BlRad(j, k) ** 2 + p % BlRad(j, k) * p % BlRad(j + 1, k) + p % BlRad(j + 1, k) ** 2))
             f.set(50, ((((binary(f.get(47), v(std::int64_t(2)), "**") + ((v(2.0) * f.get(47)) * f.get(46))) + (v(3.0) * binary(f.get(46), v(std::int64_t(2)), "**")))) / ((v(4.0) * (((binary(f.get(47), v(std::int64_t(2)), "**") + (f.get(47) * f.get(46))) + binary(f.get(46), v(std::int64_t(2)), "**")))))));
           }
           // tempVolBl(k) = tempVolBl(k) + pi / 3.0_ReKi * (p % BlRad(j, k) ** 2 + p % BlRad(j, k) * p % BlRad(j + 1, k) + p % BlRad(j + 1, k) ** 2) * p % BlDL(j, k)
           f.set(53, (f.get(51) + (((f.get(52) / v(3.0)) * (((binary(f.get(47), v(std::int64_t(2)), "**") + (f.get(47) * f.get(46))) + binary(f.get(46), v(std::int64_t(2)), "**")))) * f.get(48))));
           loop_3_continue:;
         }
         loop_3_exit:;
       }
       // p % VolBl = p % VolBl + tempVolBl(k)
       f.set(55, (f.get(54) + f.get(51)));
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   if (bool(compare(f.get(13), v(std::int64_t(0)), Relation::gt))) {
     {
       const auto loop_4_end = f.get(13).integer();
       const auto loop_4_step = std::int64_t(1);
       for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
         f.set(25, v(loop_4_i));
         if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
         // p % TwrRad(j) = p % TwrDiam(j) * SQRT(p % TwrCb(j)) / 2
         f.set(58, ((f.get(56) * intrinsic("sqrt", {f.get(57)})) / v(std::int64_t(2))));
         loop_4_continue:;
       }
       loop_4_exit:;
     }
     {
       const auto loop_5_end = (f.get(13) - v(std::int64_t(1))).integer();
       const auto loop_5_step = std::int64_t(1);
       for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
         f.set(25, v(loop_5_i));
         if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
         // p % TwrDL(j) = ABS(InputFileData % TwrElev(j + 1) - InputFileData % TwrElev(j))
         f.set(61, intrinsic("abs", {(f.get(59) - f.get(60))}));
         // p % TwrTaper(j) = (p % TwrRad(j + 1) - p % TwrRad(j)) / p % TwrDL(j)
         f.set(65, (((f.get(62) - f.get(63))) / f.get(64)));
         if (bool(v(bool(compare(f.get(63), v(0.0), Relation::eq)) && bool(compare(f.get(62), v(0.0), Relation::eq))))) {
           // p % TwrAxCent(j) = 0.0_ReKi
           f.set(66, v(0.0));
         } else {
           // p % TwrAxCent(j) = (p % TwrRad(j) ** 2 + 2.0_ReKi * p % TwrRad(j) * p % TwrRad(j + 1) + 3.0_ReKi * p % TwrRad(j + 1) ** 2) / (4.0_ReKi * (p % TwrRad(j) ** 2 + p % TwrRad(j) * p % TwrRad(j + 1) + p % TwrRad(j + 1) ** 2))
           f.set(66, ((((binary(f.get(63), v(std::int64_t(2)), "**") + ((v(2.0) * f.get(63)) * f.get(62))) + (v(3.0) * binary(f.get(62), v(std::int64_t(2)), "**")))) / ((v(4.0) * (((binary(f.get(63), v(std::int64_t(2)), "**") + (f.get(63) * f.get(62))) + binary(f.get(62), v(std::int64_t(2)), "**")))))));
         }
         // p % VolTwr = p % VolTwr + pi / 3.0_ReKi * (p % TwrRad(j) ** 2 + p % TwrRad(j) * p % TwrRad(j + 1) + p % TwrRad(j + 1) ** 2) * p % TwrDL(j)
         f.set(68, (f.get(67) + (((f.get(52) / v(3.0)) * (((binary(f.get(63), v(std::int64_t(2)), "**") + (f.get(63) * f.get(62))) + binary(f.get(62), v(std::int64_t(2)), "**")))) * f.get(64))));
         loop_5_continue:;
       }
       loop_5_exit:;
     }
   }
}
void AeroDyn_SetAddedMassInertiaParameters(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // CALL AllocAry(p % BlIN, p % NumBlNds, p % NumBlades, 'BlIN', ErrStat2, ErrMsg2)
   f.service(4);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(5);
   // CALL AllocAry(p % BlIT, p % NumBlNds, p % NumBlades, 'BlIT', ErrStat2, ErrMsg2)
   f.service(6);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(7);
   // CALL AllocAry(p % BlAN, p % NumBlNds, p % NumBlades, 'BlAN', ErrStat2, ErrMsg2)
   f.service(8);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(9);
   // CALL AllocAry(p % BlAT, p % NumBlNds, p % NumBlades, 'BlAT', ErrStat2, ErrMsg2)
   f.service(10);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(11);
   // CALL AllocAry(p % BlAM, p % NumBlNds, p % NumBlades, 'BlAM', ErrStat2, ErrMsg2)
   f.service(12);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(13);
   if (bool(compare(f.get(14), v(std::int64_t(0)), Relation::gt))) {
     // CALL AllocAry(p % TwrIT, p % NumTwrNds, 'TwrIT', ErrStat2, ErrMsg2)
     f.service(15);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(16);
     // CALL AllocAry(p % TwrAT, p % NumTwrNds, 'TwrAT', ErrStat2, ErrMsg2)
     f.service(17);
     // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
     f.service(18);
   }
   {
     const auto loop_1_end = f.get(19).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(20, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       {
         const auto loop_2_end = f.get(21).integer();
         const auto loop_2_step = std::int64_t(1);
         for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
           f.set(22, v(loop_2_i));
           if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
           // p % BlIN(j, k) = (InputFileData % BladeProps(k) % BlCpn(j) + InputFileData % BladeProps(k) % BlCan(j)) * p % airDens * InputFileData % BladeProps(k) % BlChord(j) ** 2 * InputFileData % BladeProps(k) % t_c(j)
           f.set(28, (((((f.get(23) + f.get(24))) * f.get(25)) * binary(f.get(26), v(std::int64_t(2)), "**")) * f.get(27)));
           // p % BlIT(j, k) = (InputFileData % BladeProps(k) % BlCpt(j) + InputFileData % BladeProps(k) % BlCat(j)) * p % airDens * InputFileData % BladeProps(k) % BlChord(j) ** 2 * InputFileData % BladeProps(k) % t_c(j)
           f.set(31, (((((f.get(29) + f.get(30))) * f.get(25)) * binary(f.get(26), v(std::int64_t(2)), "**")) * f.get(27)));
           // p % BlAN(j, k) = - InputFileData % BladeProps(k) % BlCan(j) * p % airDens * InputFileData % BladeProps(k) % BlChord(j) ** 2 * InputFileData % BladeProps(k) % t_c(j)
           f.set(32, unary((((f.get(24) * f.get(25)) * binary(f.get(26), v(std::int64_t(2)), "**")) * f.get(27)), "-"));
           // p % BlAT(j, k) = - InputFileData % BladeProps(k) % BlCat(j) * p % airDens * InputFileData % BladeProps(k) % BlChord(j) ** 2 * InputFileData % BladeProps(k) % t_c(j)
           f.set(33, unary((((f.get(30) * f.get(25)) * binary(f.get(26), v(std::int64_t(2)), "**")) * f.get(27)), "-"));
           // p % BlAM(j, k) = - InputFileData % BladeProps(k) % BlCam(j) / 12.0_ReKi * p % airDens * InputFileData % BladeProps(k) % BlChord(j) ** 2 * InputFileData % BladeProps(k) % t_c(j) * (InputFileData % BladeProps(k) % BlChord(j) ** 2 + InputFileData % BladeProps(k) % BlChord(j) ** 2 * InputFileData % BladeProps(k) % t_c(j) ** 2)
           f.set(35, unary((((((f.get(34) / v(12.0)) * f.get(25)) * binary(f.get(26), v(std::int64_t(2)), "**")) * f.get(27)) * ((binary(f.get(26), v(std::int64_t(2)), "**") + (binary(f.get(26), v(std::int64_t(2)), "**") * binary(f.get(27), v(std::int64_t(2)), "**"))))), "-"));
           loop_2_continue:;
         }
         loop_2_exit:;
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   if (bool(compare(f.get(14), v(std::int64_t(0)), Relation::gt))) {
     {
       const auto loop_3_end = f.get(14).integer();
       const auto loop_3_step = std::int64_t(1);
       for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
         f.set(22, v(loop_3_i));
         if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
         // p % TwrIT(j) = (p % TwrCp(j) + p % TwrCa(j)) * p % airDens * pi * (p % TwrDiam(j) / 2.0_ReKi) ** 2
         f.set(40, (((((f.get(36) + f.get(37))) * f.get(25)) * f.get(38)) * binary(((f.get(39) / v(2.0))), v(std::int64_t(2)), "**")));
         // p % TwrAT(j) = - p % TwrCa(j) * p % airDens * pi * (p % TwrDiam(j) / 2.0_ReKi) ** 2
         f.set(41, unary((((f.get(37) * f.get(25)) * f.get(38)) * binary(((f.get(39) / v(2.0))), v(std::int64_t(2)), "**")), "-"));
         loop_3_continue:;
       }
       loop_3_exit:;
     }
   }
}
void AeroDyn_AD_End(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   if (bool(compare(f.get(4), f.get(5), Relation::eq))) {
     if (bool(f.get(6))) {
       if (bool(f.get(7))) {
         {
           const auto loop_1_end = f.get(8).integer();
           const auto loop_1_step = std::int64_t(1);
           for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
             f.set(9, v(loop_1_i));
             if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
             // CALL UA_End(m % FVW % W(iW) % p_UA)
             f.service(10);
             loop_1_continue:;
           }
           loop_1_exit:;
         }
       }
     }
     // CALL FVW_End(m % FVW_u, p % FVW, x % FVW, xd % FVW, z % FVW, OtherState % FVW, m % FVW_y, m % FVW, ErrStat, ErrMsg)
     f.service(11);
   } else {
     if (bool(f.get(12))) {
       {
         const auto loop_2_end = f.get(13).integer();
         const auto loop_2_step = std::int64_t(1);
         for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
           f.set(14, v(loop_2_i));
           if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
           if (bool(f.get(15))) {
             // CALL AA_End(m % rotors(iR) % AA_u, p % rotors(iR) % AA, xd % rotors(iR) % AA, OtherState % rotors(iR) % AA, m % rotors(iR) % AA_y, m % rotors(iR) % AA, ErrStat, ErrMsg)
             f.service(16);
           }
           loop_2_continue:;
         }
         loop_2_exit:;
       }
     }
   }
   // CALL AD_DestroyInput(u, ErrStat, ErrMsg)
   f.service(17);
   // CALL AD_DestroyParam(p, ErrStat, ErrMsg)
   f.service(18);
   // CALL AD_DestroyContState(x, ErrStat, ErrMsg)
   f.service(19);
   // CALL AD_DestroyDiscState(xd, ErrStat, ErrMsg)
   f.service(20);
   // CALL AD_DestroyConstrState(z, ErrStat, ErrMsg)
   f.service(21);
   // CALL AD_DestroyOtherState(OtherState, ErrStat, ErrMsg)
   f.service(22);
   // CALL AD_DestroyMisc(m, ErrStat, ErrMsg)
   f.service(23);
   // CALL AD_DestroyOutput(y, ErrStat, ErrMsg)
   f.service(24);
}
void AeroDyn_ValidateNumBlades(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ''
   f.set(3, text(""));
}
void AeroDyn_ValidateInputData(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // IF (InputFileData % DTAero <= 0.0) CALL SetErrStat(ErrID_Fatal, 'DTAero must be greater than zero.', ErrStat, ErrMsg, RoutineName)
   if (bool(compare(f.get(4), v(0.0), Relation::le))) {
     // CALL SetErrStat(ErrID_Fatal, 'DTAero must be greater than zero.', ErrStat, ErrMsg, RoutineName)
     f.service(5);
   }
   if (bool(v(bool(v(bool(compare(f.get(6), f.get(7), Relation::ne)) && bool(compare(f.get(6), f.get(8), Relation::ne)))) && bool(compare(f.get(6), f.get(9), Relation::ne))))) {
     // CALL SetErrStat(ErrID_Fatal, 'Wake_Mod must be ' // TRIM(num2lstr(WakeMod_None)) // ' (none), ' // TRIM(num2lstr(WakeMod_BEMT)) // ' (BEMT), ' // ' or ' // TRIM(num2lstr(WakeMod_FVW)) // ' (FVW).', ErrStat, ErrMsg, RoutineName)
     f.service(10);
   }
   if (bool(v(bool(v(bool(compare(f.get(11), f.get(12), Relation::ne)) && bool(compare(f.get(11), f.get(13), Relation::ne)))) && bool(compare(f.get(11), f.get(14), Relation::ne))))) {
     // CALL SetErrStat(ErrID_Fatal, 'TwrPotent must be 0 (none), 1 (baseline potential flow), or 2 (potential flow with Bak correction).', ErrStat, ErrMsg, RoutineName)
     f.service(15);
   }
   if (bool(v(bool(v(bool(compare(f.get(16), f.get(17), Relation::ne)) && bool(compare(f.get(16), f.get(18), Relation::ne)))) && bool(compare(f.get(16), f.get(19), Relation::ne))))) {
     // CALL SetErrStat(ErrID_Fatal, 'TwrShadow must be 0 (none), 1 (Powles tower shadow modle), or 2 (Eames tower shadow model).', ErrStat, ErrMsg, RoutineName)
     f.service(20);
   }
   if (bool(compare(f.get(16), f.get(19), Relation::eq))) {
     {
       const auto loop_1_end = f.get(21).integer();
       const auto loop_1_step = std::int64_t(1);
       for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
         f.set(22, v(loop_1_i));
         if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
         // IF (MINVAL(InputFileData % rotors(iR) % TwrTI) <= 0.05 .OR. MAXVAL(InputFileData % rotors(iR) % TwrTI) >= 1.0) CALL SetErrStat(ErrID_Fatal, 'The turbulence intensity for the Eames tower shadow model must be greater than 0.05 and less than 1.', ErrStat, ErrMsg, RoutineName)
         if (bool(v(bool(compare(intrinsic("minval", {f.get(23)}), v(0.05), Relation::le)) || bool(compare(intrinsic("maxval", {f.get(23)}), v(1.0), Relation::ge))))) {
           // CALL SetErrStat(ErrID_Fatal, 'The turbulence intensity for the Eames tower shadow model must be greater than 0.05 and less than 1.', ErrStat, ErrMsg, RoutineName)
           f.service(24);
         }
         // IF (MAXVAL(InputFileData % rotors(iR) % TwrTI) > 0.4 .AND. MAXVAL(InputFileData % rotors(iR) % TwrTI) < 1.0) CALL SetErrStat(ErrID_Warn, 'The turbulence intensity for the Eames tower shadow model above 0.4 may return unphysical results.  Interpret with caution.', ErrStat, ErrMsg, RoutineName)
         if (bool(v(bool(compare(intrinsic("maxval", {f.get(23)}), v(0.4), Relation::gt)) && bool(compare(intrinsic("maxval", {f.get(23)}), v(1.0), Relation::lt))))) {
           // CALL SetErrStat(ErrID_Warn, 'The turbulence intensity for the Eames tower shadow model above 0.4 may return unphysical results.  Interpret with caution.', ErrStat, ErrMsg, RoutineName)
           f.service(25);
         }
         loop_1_continue:;
       }
       loop_1_exit:;
     }
   }
   if (bool(v(bool(compare(f.get(26), f.get(27), Relation::ne)) && bool(compare(f.get(26), f.get(28), Relation::ne))))) {
     // CALL SetErrStat(ErrID_Fatal, 'TwrAero must be 0 (none) or 1 (Tower aero on).', ErrStat, ErrMsg, RoutineName)
     f.service(29);
   }
   // IF (Failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   if (bool(v(bool(compare(f.get(170), f.get(171), Relation::ne)) && bool(compare(f.get(170), f.get(172), Relation::ne))))) {
     // CALL SetErrStat(ErrID_Fatal, 'GSAero must be 0 (none) or 1 (multi-member generalized tower aero/hydro on).', ErrStat, ErrMsg, RoutineName)
     f.service(173);
   }
   if (bool(v(bool(v(bool(compare(f.get(174), f.get(175), Relation::ne)) && bool(compare(f.get(174), f.get(176), Relation::ne)))) && bool(compare(f.get(174), f.get(177), Relation::ne))))) {
     // CALL SetErrStat(ErrID_Fatal, 'GSPotent must be 0 (none), 1 (baseline potential flow), or 2 (potential flow with Bak correction).', ErrStat, ErrMsg, RoutineName)
     f.service(178);
   }
   if (bool(v(bool(v(bool(compare(f.get(179), f.get(180), Relation::ne)) && bool(compare(f.get(179), f.get(181), Relation::ne)))) && bool(compare(f.get(179), f.get(182), Relation::ne))))) {
     // CALL SetErrStat(ErrID_Fatal, 'GSShadow must be 0 (none), 1 (Powles model), or 2 (Eames model).', ErrStat, ErrMsg, RoutineName)
     f.service(183);
   }
   // IF (Failed()) RETURN
   if (bool(f.get(30))) {
     return;
   }
   // IF (InitInp % MHK == MHK_None .AND. InputFileData % CavitCheck) CALL SetErrStat(ErrID_Fatal, 'A cavitation check can only be performed for an MHK turbine.', ErrStat, ErrMsg, RoutineName)
   if (bool(v(bool(compare(f.get(31), f.get(32), Relation::eq)) && bool(f.get(33))))) {
     // CALL SetErrStat(ErrID_Fatal, 'A cavitation check can only be performed for an MHK turbine.', ErrStat, ErrMsg, RoutineName)
     f.service(34);
   }
   // IF (InitInp % MHK /= MHK_None .AND. InputFileData % CompAA) CALL SetErrStat(ErrID_Fatal, 'The aeroacoustics module cannot be used with an MHK turbine.', ErrStat, ErrMsg, RoutineName)
   if (bool(v(bool(compare(f.get(31), f.get(32), Relation::ne)) && bool(f.get(35))))) {
     // CALL SetErrStat(ErrID_Fatal, 'The aeroacoustics module cannot be used with an MHK turbine.', ErrStat, ErrMsg, RoutineName)
     f.service(36);
   }
   {
     const auto loop_2_end = f.get(21).integer();
     const auto loop_2_step = std::int64_t(1);
     for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
       f.set(22, v(loop_2_i));
       if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
       // IF (InitInp % MHK /= MHK_None .AND. InputFileData % rotors(iR) % TFinAero) CALL SetErrStat(ErrID_Fatal, 'A tail fin cannot be modeled for an MHK turbine.', ErrStat, ErrMsg, RoutineName)
       if (bool(v(bool(compare(f.get(31), f.get(32), Relation::ne)) && bool(f.get(37))))) {
         // CALL SetErrStat(ErrID_Fatal, 'A tail fin cannot be modeled for an MHK turbine.', ErrStat, ErrMsg, RoutineName)
         f.service(38);
       }
       loop_2_continue:;
     }
     loop_2_exit:;
   }
   // IF (InputFileData % AirDens <= 0.0) CALL SetErrStat(ErrID_Fatal, 'The density of the working fluid must be greater than zero.', ErrStat, ErrMsg, RoutineName)
   if (bool(compare(f.get(39), v(0.0), Relation::le))) {
     // CALL SetErrStat(ErrID_Fatal, 'The density of the working fluid must be greater than zero.', ErrStat, ErrMsg, RoutineName)
     f.service(40);
   }
   // IF (InputFileData % KinVisc <= 0.0) CALL SetErrStat(ErrID_Fatal, 'The kinesmatic viscosity (KinVisc) must be greater than zero.', ErrStat, ErrMsg, RoutineName)
   if (bool(compare(f.get(41), v(0.0), Relation::le))) {
     // CALL SetErrStat(ErrID_Fatal, 'The kinesmatic viscosity (KinVisc) must be greater than zero.', ErrStat, ErrMsg, RoutineName)
     f.service(42);
   }
   // IF (InputFileData % SpdSound <= 0.0) CALL SetErrStat(ErrID_Fatal, 'The speed of sound (SpdSound) must be greater than zero.', ErrStat, ErrMsg, RoutineName)
   if (bool(compare(f.get(43), v(0.0), Relation::le))) {
     // CALL SetErrStat(ErrID_Fatal, 'The speed of sound (SpdSound) must be greater than zero.', ErrStat, ErrMsg, RoutineName)
     f.service(44);
   }
   // IF (InputFileData % CavitCheck .AND. InputFileData % Pvap <= 0.0) CALL SetErrStat(ErrID_Fatal, 'The vapour pressure (Pvap) must be greater than zero.', ErrStat, ErrMsg, RoutineName)
   if (bool(v(bool(f.get(33)) && bool(compare(f.get(45), v(0.0), Relation::le))))) {
     // CALL SetErrStat(ErrID_Fatal, 'The vapour pressure (Pvap) must be greater than zero.', ErrStat, ErrMsg, RoutineName)
     f.service(46);
   }
   // IF (InputFileData % CavitCheck .AND. InputFileData % Patm <= 0.0) CALL SetErrStat(ErrID_Fatal, 'The atmospheric pressure (Patm)  must be greater than zero.', ErrStat, ErrMsg, RoutineName)
   if (bool(v(bool(f.get(33)) && bool(compare(f.get(47), v(0.0), Relation::le))))) {
     // CALL SetErrStat(ErrID_Fatal, 'The atmospheric pressure (Patm)  must be greater than zero.', ErrStat, ErrMsg, RoutineName)
     f.service(48);
   }
   // IF (.NOT. ANY(InputFileData % BEM_Mod == (/BEMMod_2D, BEMMod_3D/))) CALL Fatal('BEM_Mod must be 1 or 2.')
   if (bool(unary(intrinsic("any", {compare(f.get(49), concatenate({f.get(50), f.get(51)}), Relation::eq)}), "not"))) {
     // CALL Fatal('BEM_Mod must be 1 or 2.')
     f.service(52);
   }
   if (bool(compare(f.get(6), f.get(8), Relation::eq))) {
     // IF (InputFileData % MaxIter < 1) CALL SetErrStat(ErrID_Fatal, 'MaxIter must be greater than 0.', ErrStat, ErrMsg, RoutineName)
     if (bool(compare(f.get(53), v(std::int64_t(1)), Relation::lt))) {
       // CALL SetErrStat(ErrID_Fatal, 'MaxIter must be greater than 0.', ErrStat, ErrMsg, RoutineName)
       f.service(54);
     }
     // IF (InputFileData % IndToler < 0.0 .OR. EqualRealNos(InputFileData % IndToler, 0.0_ReKi)) CALL SetErrStat(ErrID_Fatal, 'IndToler must be greater than 0.', ErrStat, ErrMsg, RoutineName)
     if (bool(v(bool(compare(f.get(55), v(0.0), Relation::lt)) || bool(f.get(56))))) {
       // CALL SetErrStat(ErrID_Fatal, 'IndToler must be greater than 0.', ErrStat, ErrMsg, RoutineName)
       f.service(57);
     }
     // IF (.NOT. ANY(InputFileData % Skew_Mod == (/Skew_Mod_Orthogonal, Skew_Mod_None, Skew_Mod_Active/))) CALL Fatal('Skew_Mod must be -1, 0, or 1.')
     if (bool(unary(intrinsic("any", {compare(f.get(58), concatenate({f.get(59), f.get(60), f.get(61)}), Relation::eq)}), "not"))) {
       // CALL Fatal('Skew_Mod must be -1, 0, or 1.')
       f.service(62);
     }
     // IF (.NOT. ANY(InputFileData % SkewRedistr_Mod == (/SkewRedistrMod_None, SkewRedistrMod_PittPeters/))) CALL Fatal('SkewRedistr_Mod should be 0 or 1')
     if (bool(unary(intrinsic("any", {compare(f.get(63), concatenate({f.get(64), f.get(65)}), Relation::eq)}), "not"))) {
       // CALL Fatal('SkewRedistr_Mod should be 0 or 1')
       f.service(66);
     }
     if (bool(f.get(67))) {
       // IF (InputFileData % SA_Weighting /= SA_Wgt_Uniform) CALL Fatal('SectAvgWeighting should be Uniform (=1) for now.')
       if (bool(compare(f.get(68), f.get(69), Relation::ne))) {
         // CALL Fatal('SectAvgWeighting should be Uniform (=1) for now.')
         f.service(70);
       }
       // IF (InputFileData % SA_nPerSec <= 1) CALL Fatal('SectAvgNPoints must be >=1')
       if (bool(compare(f.get(71), v(std::int64_t(1)), Relation::le))) {
         // CALL Fatal('SectAvgNPoints must be >=1')
         f.service(72);
       }
       // IF (InputFileData % SA_PsiBwd > 0) CALL Fatal('SectAvgPsiBwd must be negative')
       if (bool(compare(f.get(73), v(std::int64_t(0)), Relation::gt))) {
         // CALL Fatal('SectAvgPsiBwd must be negative')
         f.service(74);
       }
       // IF (InputFileData % SA_PsiFwd < 0) CALL Fatal('SectAvgPsiFwd must be positive')
       if (bool(compare(f.get(75), v(std::int64_t(0)), Relation::lt))) {
         // CALL Fatal('SectAvgPsiFwd must be positive')
         f.service(76);
       }
       // IF (InputFileData % SA_PsiFwd <= InputFileData % SA_PsiBwd) CALL Fatal('SectAvgPsiFwd must be strictly higher than SA_PsiBwd')
       if (bool(compare(f.get(75), f.get(73), Relation::le))) {
         // CALL Fatal('SectAvgPsiFwd must be strictly higher than SA_PsiBwd')
         f.service(77);
       }
     }
     // IF (Failed()) RETURN
     if (bool(f.get(30))) {
       // RETURN
       return;
     }
   }
   if (bool(v(bool(f.get(33)) && bool(compare(f.get(78), v(std::int64_t(0)), Relation::gt))))) {
     // CALL SetErrStat(ErrID_Fatal, 'Cannot use unsteady aerodynamics module with a cavitation check', ErrStat, ErrMsg, RoutineName)
     f.service(79);
   }
   // IF (InputFileData % InCol_Cpmin == 0 .AND. InputFileData % CavitCheck) CALL SetErrStat(ErrID_Fatal, 'InCol_Cpmin must not be 0 to do a cavitation check.', ErrStat, ErrMsg, RoutineName)
   if (bool(v(bool(compare(f.get(80), v(std::int64_t(0)), Relation::eq)) && bool(f.get(33))))) {
     // CALL SetErrStat(ErrID_Fatal, 'InCol_Cpmin must not be 0 to do a cavitation check.', ErrStat, ErrMsg, RoutineName)
     f.service(81);
   }
   // IF (InputFileData % NumAFfiles < 1) CALL SetErrStat(ErrID_Fatal, 'The number of unique airfoil tables (NumAFfiles) must be greater than zero.', ErrStat, ErrMsg, RoutineName)
   if (bool(compare(f.get(82), v(std::int64_t(1)), Relation::lt))) {
     // CALL SetErrStat(ErrID_Fatal, 'The number of unique airfoil tables (NumAFfiles) must be greater than zero.', ErrStat, ErrMsg, RoutineName)
     f.service(83);
   }
   // iBld = 1
   f.set(84, v(std::int64_t(1)));
   {
     const auto loop_3_end = f.get(21).integer();
     const auto loop_3_step = std::int64_t(1);
     for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
       f.set(22, v(loop_3_i));
       if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
       if (bool(compare(f.get(85), v(std::int64_t(0)), Relation::gt))) {
         if (bool(intrinsic("any", {f.get(86)}))) {
           // IF (InputFileData % rotors(iR) % BladeProps(1) % NumBlNds < 3) CALL SetErrStat(ErrID_Fatal, 'There must be at least three nodes per blade to calculate BlCrvAng.', ErrStat, ErrMsg, RoutineName)
           if (bool(compare(f.get(87), v(std::int64_t(3)), Relation::lt))) {
             // CALL SetErrStat(ErrID_Fatal, 'There must be at least three nodes per blade to calculate BlCrvAng.', ErrStat, ErrMsg, RoutineName)
             f.service(88);
           }
         } else {
           // IF (InputFileData % rotors(iR) % BladeProps(1) % NumBlNds < 2) CALL SetErrStat(ErrID_Fatal, 'There must be at least two nodes per blade.', ErrStat, ErrMsg, RoutineName)
           if (bool(compare(f.get(87), v(std::int64_t(2)), Relation::lt))) {
             // CALL SetErrStat(ErrID_Fatal, 'There must be at least two nodes per blade.', ErrStat, ErrMsg, RoutineName)
             f.service(89);
           }
         }
         // iBld = iBld + NumBl(iR)
         f.set(84, (f.get(90) + f.get(85)));
       }
       {
         const auto loop_4_end = f.get(85).integer();
         const auto loop_4_step = std::int64_t(1);
         for (auto loop_4_i = v(std::int64_t(2)).integer(); ; loop_4_i += loop_4_step) {
           f.set(91, v(loop_4_i));
           if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
           if (bool(compare(f.get(92), f.get(93), Relation::ne))) {
             // CALL SetErrStat(ErrID_Fatal, 'All blade property files must have the same number of blade nodes.', ErrStat, ErrMsg, RoutineName)
             f.service(94);
             // EXIT
             goto loop_4_exit;
           }
           loop_4_continue:;
         }
         loop_4_exit:;
       }
       {
         const auto loop_5_end = f.get(85).integer();
         const auto loop_5_step = std::int64_t(1);
         for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
           f.set(91, v(loop_5_i));
           if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
           {
             const auto loop_6_end = f.get(92).integer();
             const auto loop_6_step = std::int64_t(1);
             for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
               f.set(95, v(loop_6_i));
               if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
               if (bool(v(bool((compare(f.get(96), v(std::int64_t(1)), Relation::lt))) || bool((compare(f.get(96), f.get(82), Relation::gt)))))) {
                 // CALL SetErrStat(ErrID_Fatal, 'Blade ' // TRIM(Num2LStr(k)) // ' node ' // TRIM(Num2LStr(j)) // ' must be a number between 1 and NumAFfiles (' // TRIM(Num2LStr(InputFileData % NumAFfiles)) // ').', ErrStat, ErrMsg, RoutineName)
                 f.service(97);
               }
               loop_6_continue:;
             }
             loop_6_exit:;
           }
           loop_5_continue:;
         }
         loop_5_exit:;
       }
       {
         const auto loop_7_end = f.get(85).integer();
         const auto loop_7_step = std::int64_t(1);
         for (auto loop_7_i = v(std::int64_t(1)).integer(); ; loop_7_i += loop_7_step) {
           f.set(91, v(loop_7_i));
           if (loop_7_step > 0 ? loop_7_i > loop_7_end : loop_7_i < loop_7_end) break;
           {
             const auto loop_8_end = f.get(92).integer();
             const auto loop_8_step = std::int64_t(1);
             for (auto loop_8_i = v(std::int64_t(1)).integer(); ; loop_8_i += loop_8_step) {
               f.set(95, v(loop_8_i));
               if (loop_8_step > 0 ? loop_8_i > loop_8_end : loop_8_i < loop_8_end) break;
               if (bool(compare(f.get(98), v(0.0), Relation::le))) {
                 // CALL SetErrStat(ErrID_Fatal, 'The chord for blade ' // TRIM(Num2LStr(k)) // ' node ' // TRIM(Num2LStr(j)) // ' must be greater than 0.', ErrStat, ErrMsg, RoutineName)
                 f.service(99);
               }
               loop_8_continue:;
             }
             loop_8_exit:;
           }
           loop_7_continue:;
         }
         loop_7_exit:;
       }
       {
         const auto loop_9_end = f.get(85).integer();
         const auto loop_9_step = std::int64_t(1);
         for (auto loop_9_i = v(std::int64_t(1)).integer(); ; loop_9_i += loop_9_step) {
           f.set(91, v(loop_9_i));
           if (loop_9_step > 0 ? loop_9_i > loop_9_end : loop_9_i < loop_9_end) break;
           // IF (.NOT. EqualRealNos(InputFileData % rotors(iR) % BladeProps(k) % BlSpn(1), 0.0_ReKi)) CALL SetErrStat(ErrID_Fatal, 'Blade ' // TRIM(Num2LStr(k)) // ' span location must start at 0.0 m', ErrStat, ErrMsg, RoutineName)
           if (bool(unary(f.get(100), "not"))) {
             // CALL SetErrStat(ErrID_Fatal, 'Blade ' // TRIM(Num2LStr(k)) // ' span location must start at 0.0 m', ErrStat, ErrMsg, RoutineName)
             f.service(101);
           }
           {
             const auto loop_10_end = f.get(92).integer();
             const auto loop_10_step = std::int64_t(1);
             for (auto loop_10_i = v(std::int64_t(2)).integer(); ; loop_10_i += loop_10_step) {
               f.set(95, v(loop_10_i));
               if (loop_10_step > 0 ? loop_10_i > loop_10_end : loop_10_i < loop_10_end) break;
               if (bool(compare(f.get(102), f.get(103), Relation::le))) {
                 // CALL SetErrStat(ErrID_Fatal, 'Blade ' // TRIM(Num2LStr(k)) // ' nodes must be entered in increasing elevation.', ErrStat, ErrMsg, RoutineName)
                 f.service(104);
                 // EXIT
                 goto loop_10_exit;
               }
               loop_10_continue:;
             }
             loop_10_exit:;
           }
           loop_9_continue:;
         }
         loop_9_exit:;
       }
       if (bool(compare(f.get(31), f.get(32), Relation::ne))) {
         {
           const auto loop_11_end = f.get(85).integer();
           const auto loop_11_step = std::int64_t(1);
           for (auto loop_11_i = v(std::int64_t(1)).integer(); ; loop_11_i += loop_11_step) {
             f.set(91, v(loop_11_i));
             if (loop_11_step > 0 ? loop_11_i > loop_11_end : loop_11_i < loop_11_end) break;
             // BlCbSum = 0.0_ReKi
             f.set(105, v(0.0));
             {
               const auto loop_12_end = f.get(92).integer();
               const auto loop_12_step = std::int64_t(1);
               for (auto loop_12_i = v(std::int64_t(1)).integer(); ; loop_12_i += loop_12_step) {
                 f.set(95, v(loop_12_i));
                 if (loop_12_step > 0 ? loop_12_i > loop_12_end : loop_12_i < loop_12_end) break;
                 if (bool(compare(f.get(106), v(0.0), Relation::lt))) {
                   // CALL SetErrStat(ErrID_Fatal, 'The buoyancy coefficient for blade ' // TRIM(Num2LStr(k)) // ' node ' // TRIM(Num2LStr(j)) // ' must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
                   f.service(107);
                 }
                 if (bool(compare(f.get(108), v(0.0), Relation::lt))) {
                   // CALL SetErrStat(ErrID_Fatal, 'The thickness to chord ratio for blade ' // TRIM(Num2LStr(k)) // ' node ' // TRIM(Num2LStr(j)) // ' must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
                   f.service(109);
                 }
                 if (bool(compare(f.get(110), v(0.0), Relation::lt))) {
                   // CALL SetErrStat(ErrID_Fatal, 'The chordwise added mass coefficient for blade ' // TRIM(Num2LStr(k)) // ' node ' // TRIM(Num2LStr(j)) // ' must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
                   f.service(111);
                 }
                 if (bool(compare(f.get(112), v(0.0), Relation::lt))) {
                   // CALL SetErrStat(ErrID_Fatal, 'The edgewise added mass coefficient for blade ' // TRIM(Num2LStr(k)) // ' node ' // TRIM(Num2LStr(j)) // ' must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
                   f.service(113);
                 }
                 if (bool(compare(f.get(114), v(0.0), Relation::lt))) {
                   // CALL SetErrStat(ErrID_Fatal, 'The pitch added mass coefficient for blade ' // TRIM(Num2LStr(k)) // ' node ' // TRIM(Num2LStr(j)) // ' must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
                   f.service(115);
                 }
                 // BlCbSum = BlCbSum + InputFileData % rotors(iR) % BladeProps(k) % BlCb(j)
                 f.set(105, (f.get(116) + f.get(106)));
                 loop_12_continue:;
               }
               loop_12_exit:;
             }
             if (bool(v(bool(v(bool(compare(f.get(116), v(0.0), Relation::le)) && bool(compare(f.get(117), v(0.0), Relation::gt)))) || bool(v(bool(compare(f.get(117), v(0.0), Relation::le)) && bool(compare(f.get(116), v(0.0), Relation::gt))))))) {
               // CALL SetErrStat(ErrID_Fatal, 'If blade buoyancy is calculated, hub buoyancy must be calculated, and vice versa.', ErrStat, ErrMsg, RoutineName)
               f.service(118);
             }
             loop_11_continue:;
           }
           loop_11_exit:;
         }
       }
       loop_3_continue:;
     }
     loop_3_exit:;
   }
   // IF (Failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   if (bool(v(bool(v(bool(v(bool(compare(f.get(11), f.get(12), Relation::ne)) || bool(compare(f.get(16), f.get(17), Relation::ne)))) || bool(compare(f.get(26), f.get(27), Relation::ne)))) || bool(compare(f.get(31), f.get(32), Relation::ne))))) {  // pin: InitInp%MHK /= MHK_None
     {
       const auto loop_13_end = f.get(21).integer();
       const auto loop_13_step = std::int64_t(1);
       for (auto loop_13_i = v(std::int64_t(1)).integer(); ; loop_13_i += loop_13_step) {
         f.set(22, v(loop_13_i));
         if (loop_13_step > 0 ? loop_13_i > loop_13_end : loop_13_i < loop_13_end) break;
         // IF (InputFileData % rotors(iR) % NumTwrNds <= 0) CYCLE
         if (bool(compare(f.get(119), v(std::int64_t(0)), Relation::le))) {
           // CYCLE
           goto loop_13_continue;
         }
         // IF (InputFileData % rotors(iR) % NumTwrNds < 2) CALL SetErrStat(ErrID_Fatal, 'There must be at least two nodes on the tower.', ErrStat, ErrMsg, RoutineName)
         if (bool(compare(f.get(119), v(std::int64_t(2)), Relation::lt))) {
           // CALL SetErrStat(ErrID_Fatal, 'There must be at least two nodes on the tower.', ErrStat, ErrMsg, RoutineName)
           f.service(120);
         }
         {
           const auto loop_14_end = f.get(119).integer();
           const auto loop_14_step = std::int64_t(1);
           for (auto loop_14_i = v(std::int64_t(1)).integer(); ; loop_14_i += loop_14_step) {
             f.set(95, v(loop_14_i));
             if (loop_14_step > 0 ? loop_14_i > loop_14_end : loop_14_i < loop_14_end) break;
             if (bool(compare(f.get(121), v(0.0), Relation::le))) {
               // CALL SetErrStat(ErrID_Fatal, 'The diameter for tower node ' // TRIM(Num2LStr(j)) // ' must be greater than 0.', ErrStat, ErrMsg, RoutineName)
               f.service(122);
             }
             loop_14_continue:;
           }
           loop_14_exit:;
         }
         if (bool(compare(f.get(31), f.get(123), Relation::eq))) {
           {
             const auto loop_15_end = f.get(119).integer();
             const auto loop_15_step = std::int64_t(1);
             for (auto loop_15_i = v(std::int64_t(2)).integer(); ; loop_15_i += loop_15_step) {
               f.set(95, v(loop_15_i));
               if (loop_15_step > 0 ? loop_15_i > loop_15_end : loop_15_i < loop_15_end) break;
               if (bool(compare(f.get(124), f.get(125), Relation::ge))) {
                 // CALL SetErrStat(ErrID_Fatal, 'The tower nodes must be entered in decreasing elevation for a floating MHK turbine.', ErrStat, ErrMsg, RoutineName)
                 f.service(126);
                 // EXIT
                 goto loop_15_exit;
               }
               loop_15_continue:;
             }
             loop_15_exit:;
           }
         } else {
           {
             const auto loop_16_end = f.get(119).integer();
             const auto loop_16_step = std::int64_t(1);
             for (auto loop_16_i = v(std::int64_t(2)).integer(); ; loop_16_i += loop_16_step) {
               f.set(95, v(loop_16_i));
               if (loop_16_step > 0 ? loop_16_i > loop_16_end : loop_16_i < loop_16_end) break;
               if (bool(compare(f.get(124), f.get(125), Relation::le))) {
                 // CALL SetErrStat(ErrID_Fatal, 'The tower nodes must be entered in increasing elevation.', ErrStat, ErrMsg, RoutineName)
                 f.service(127);
                 // EXIT
                 goto loop_16_exit;
               }
               loop_16_continue:;
             }
             loop_16_exit:;
           }
         }
         if (bool(v(bool(compare(f.get(31), f.get(32), Relation::ne)) && bool(compare(f.get(119), v(std::int64_t(0)), Relation::gt))))) {
           // TwrCbSum = 0.0_ReKi
           f.set(128, v(0.0));
           {
             const auto loop_17_end = f.get(119).integer();
             const auto loop_17_step = std::int64_t(1);
             for (auto loop_17_i = v(std::int64_t(1)).integer(); ; loop_17_i += loop_17_step) {
               f.set(95, v(loop_17_i));
               if (loop_17_step > 0 ? loop_17_i > loop_17_end : loop_17_i < loop_17_end) break;
               if (bool(compare(f.get(129), v(0.0), Relation::lt))) {
                 // CALL SetErrStat(ErrID_Fatal, 'The buoyancy coefficient for tower node ' // TRIM(Num2LStr(j)) // ' must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
                 f.service(130);
               }
               if (bool(compare(f.get(131), v(0.0), Relation::lt))) {
                 // CALL SetErrStat(ErrID_Fatal, 'The added mass coefficient for tower node ' // TRIM(Num2LStr(j)) // ' must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
                 f.service(132);
               }
               // TwrCbSum = TwrCbSum + InputFileData % rotors(iR) % TwrCb(j)
               f.set(128, (f.get(133) + f.get(129)));
               loop_17_continue:;
             }
             loop_17_exit:;
           }
           if (bool(v(bool(v(bool(compare(f.get(133), v(0.0), Relation::le)) && bool(compare(f.get(134), v(0.0), Relation::gt)))) || bool(v(bool(compare(f.get(134), v(0.0), Relation::le)) && bool(compare(f.get(133), v(0.0), Relation::gt))))))) {
             // CALL SetErrStat(ErrID_Fatal, 'If tower buoyancy is calculated, nacelle buoyancy must be calculated, and vice versa.', ErrStat, ErrMsg, RoutineName)
             f.service(135);
           }
         }
         loop_13_continue:;
       }
       loop_13_exit:;
     }
   }
   // IF (Failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   if (bool(compare(f.get(31), f.get(32), Relation::ne))) {
     {
       const auto loop_18_end = f.get(21).integer();
       const auto loop_18_step = std::int64_t(1);
       for (auto loop_18_i = v(std::int64_t(1)).integer(); ; loop_18_i += loop_18_step) {
         f.set(22, v(loop_18_i));
         if (loop_18_step > 0 ? loop_18_i > loop_18_end : loop_18_i < loop_18_end) break;
         if (bool(compare(f.get(117), v(0.0), Relation::lt))) {
           // CALL SetErrStat(ErrID_Fatal, 'The hub volume must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
           f.service(136);
         }
         loop_18_continue:;
       }
       loop_18_exit:;
     }
   }
   if (bool(compare(f.get(31), f.get(32), Relation::ne))) {
     {
       const auto loop_19_end = f.get(21).integer();
       const auto loop_19_step = std::int64_t(1);
       for (auto loop_19_i = v(std::int64_t(1)).integer(); ; loop_19_i += loop_19_step) {
         f.set(22, v(loop_19_i));
         if (loop_19_step > 0 ? loop_19_i > loop_19_end : loop_19_i < loop_19_end) break;
         if (bool(compare(f.get(134), v(0.0), Relation::lt))) {
           // CALL SetErrStat(ErrID_Fatal, 'The nacelle volume must be greater than or equal to 0.', ErrStat, ErrMsg, RoutineName)
           f.service(137);
         }
         loop_19_continue:;
       }
       loop_19_exit:;
     }
   }
   if (bool(v(bool((compare(f.get(138), v(std::int64_t(0)), Relation::lt))) || bool((compare(f.get(138), v(std::int64_t(9)), Relation::gt)))))) {
     // CALL SetErrStat(ErrID_Fatal, 'NTwOuts must be between 0 and 9 (inclusive).', ErrStat, ErrMsg, RoutineName)
     f.service(139);
   } else {
     {
       const auto loop_20_end = f.get(21).integer();
       const auto loop_20_step = std::int64_t(1);
       for (auto loop_20_i = v(std::int64_t(1)).integer(); ; loop_20_i += loop_20_step) {
         f.set(22, v(loop_20_i));
         if (loop_20_step > 0 ? loop_20_i > loop_20_end : loop_20_i < loop_20_end) break;
         {
           const auto loop_21_end = f.get(138).integer();
           const auto loop_21_step = std::int64_t(1);
           for (auto loop_21_i = v(std::int64_t(1)).integer(); ; loop_21_i += loop_21_step) {
             f.set(95, v(loop_21_i));
             if (loop_21_step > 0 ? loop_21_i > loop_21_end : loop_21_i < loop_21_end) break;
             if (bool(v(bool(compare(f.get(140), v(std::int64_t(1)), Relation::lt)) || bool(compare(f.get(140), f.get(119), Relation::gt))))) {
               // CALL SetErrStat(ErrID_Fatal, ' All TwOutNd values must be between 1 and ' // TRIM(Num2LStr(InputFileData % rotors(iR) % NumTwrNds)) // ' (inclusive).', ErrStat, ErrMsg, RoutineName)
               f.service(141);
               // EXIT
               goto loop_21_exit;
             }
             loop_21_continue:;
           }
           loop_21_exit:;
         }
         loop_20_continue:;
       }
       loop_20_exit:;
     }
   }
   // IF (Failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   if (bool(v(bool((compare(f.get(142), v(std::int64_t(0)), Relation::lt))) || bool((compare(f.get(142), v(std::int64_t(9)), Relation::gt)))))) {
     // CALL SetErrStat(ErrID_Fatal, 'NBlOuts must be between 0 and 9 (inclusive).', ErrStat, ErrMsg, RoutineName)
     f.service(143);
   } else {
     {
       const auto loop_22_end = f.get(21).integer();
       const auto loop_22_step = std::int64_t(1);
       for (auto loop_22_i = v(std::int64_t(1)).integer(); ; loop_22_i += loop_22_step) {
         f.set(22, v(loop_22_i));
         if (loop_22_step > 0 ? loop_22_i > loop_22_end : loop_22_i < loop_22_end) break;
         {
           const auto loop_23_end = f.get(142).integer();
           const auto loop_23_step = std::int64_t(1);
           for (auto loop_23_i = v(std::int64_t(1)).integer(); ; loop_23_i += loop_23_step) {
             f.set(95, v(loop_23_i));
             if (loop_23_step > 0 ? loop_23_i > loop_23_end : loop_23_i < loop_23_end) break;
             if (bool(v(bool(compare(f.get(144), v(std::int64_t(1)), Relation::lt)) || bool(compare(f.get(144), f.get(87), Relation::gt))))) {
               // CALL SetErrStat(ErrID_Fatal, ' All BlOutNd values must be between 1 and ' // TRIM(Num2LStr(InputFileData % rotors(iR) % BladeProps(1) % NumBlNds)) // ' (inclusive).', ErrStat, ErrMsg, RoutineName)
               f.service(145);
               // EXIT
               goto loop_23_exit;
             }
             loop_23_continue:;
           }
           loop_23_exit:;
         }
         loop_22_continue:;
       }
       loop_22_exit:;
     }
   }
   // IF (Failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   {
     const auto loop_24_end = f.get(21).integer();
     const auto loop_24_step = std::int64_t(1);
     for (auto loop_24_i = v(std::int64_t(1)).integer(); ; loop_24_i += loop_24_step) {
       f.set(22, v(loop_24_i));
       if (loop_24_step > 0 ? loop_24_i > loop_24_end : loop_24_i < loop_24_end) break;
       if (bool(f.get(37))) {
         if (bool(compare(f.get(146), f.get(147), Relation::eq))) {
           // k = InputFileData % rotors(iR) % TFin % TFinAFID
           f.set(91, f.get(148));
           // j = InputFileData % NumAFfiles
           f.set(95, f.get(82));
           // IF (k < 1 .OR. k > j) CALL Fatal('The variable TFinAFID (in AeroDyn TailFin file) needs to be between 1 and NumAFfiles (' // TRIM(num2lstr(j)) // '), currently: ' // TRIM(num2lstr(k)))
           if (bool(v(bool(compare(f.get(149), v(std::int64_t(1)), Relation::lt)) || bool(compare(f.get(149), f.get(150), Relation::gt))))) {
             // CALL Fatal('The variable TFinAFID (in AeroDyn TailFin file) needs to be between 1 and NumAFfiles (' // TRIM(num2lstr(j)) // '), currently: ' // TRIM(num2lstr(k)))
             f.service(151);
           }
         }
       }
       loop_24_continue:;
     }
     loop_24_exit:;
   }
   // IF (Failed()) RETURN
   if (bool(f.get(30))) {
     // RETURN
     return;
   }
   if (bool(f.get(152))) {
     if (bool(v(bool(compare(f.get(6), f.get(7), Relation::ne)) && bool(compare(f.get(6), f.get(8), Relation::ne))))) {
       // CALL SetErrStat(ErrID_Fatal, 'Wake_Mod must be 0 or 1 for linearization.', ErrStat, ErrMsg, RoutineName)
       f.service(153);
     }
     if (bool(v(bool(v(bool(v(bool(compare(f.get(78), f.get(154), Relation::ne)) && bool(compare(f.get(78), f.get(155), Relation::ne)))) && bool(compare(f.get(78), f.get(156), Relation::ne)))) && bool(compare(f.get(78), f.get(157), Relation::ne))))) {
       // CALL SetErrStat(ErrID_Fatal, 'UA_Mod must be 0, 4, 5, or 6 for linearization.', ErrStat, ErrMsg, RoutineName)
       f.service(158);
     }
     { const auto select_25 = f.get(159);
       if (bool(binary(select_25, f.get(160), "==")) || bool(binary(select_25, f.get(161), "==")) || bool(binary(select_25, f.get(162), "=="))) {
       } else {
         // CALL SetErrStat(ErrID_Fatal, 'DBEMT_Mod must be -1 (frozen), 0 (none), or 3 (continuous formulation with constant tau1) for linearization. Set DBEMT_Mod=-1,0,3.', ErrStat, ErrMsg, RoutineName)
         f.service(163);
       }
     }
     if (bool(f.get(164))) {
       // CALL SetErrStat(ErrID_Fatal, 'Nacelle drag cannot currently be used for linearization. Set NacelleDrag = false.', ErrStat, ErrMsg, RoutineName)
       f.service(165);
     }
   }
   if (bool(f.get(164))) {
     {
       const auto loop_26_end = f.get(21).integer();
       const auto loop_26_step = std::int64_t(1);
       for (auto loop_26_i = v(std::int64_t(1)).integer(); ; loop_26_i += loop_26_step) {
         f.set(22, v(loop_26_i));
         if (loop_26_step > 0 ? loop_26_i > loop_26_end : loop_26_i < loop_26_end) break;
         if (bool(intrinsic("any", {compare(f.get(166), v(0.0), Relation::lt)}))) {
           // CALL SetErrStat(ErrID_Fatal, 'Nacelle projected area should not be negative for drag model.', ErrStat, ErrMsg, RoutineName)
           f.service(167);
         }
         if (bool(intrinsic("any", {compare(f.get(168), v(0.0), Relation::lt)}))) {
           // CALL SetErrStat(ErrID_Fatal, 'Nacelle drag coefficient should not be negative for drag model.', ErrStat, ErrMsg, RoutineName)
           f.service(169);
         }
         loop_26_continue:;
       }
       loop_26_exit:;
     }
   }
   // ... check for generalized support structure (pin AeroDyn.f90:4927-5005)
   if (bool(compare(f.get(184), v(std::int64_t(0)), Relation::lt))) {
     // CALL SetErrStat(ErrID_Fatal, 'NumGSJoints cannot be negative.', ...); IF (Failed()) RETURN
     f.service(185);
     if (bool(f.get(30))) {
       return;
     }
   }
   if (bool(compare(f.get(184), v(std::int64_t(1)), Relation::eq))) {
     // CALL SetErrStat(ErrID_Fatal, 'Generalized support structure requires at least two joints (NumGSJoints>=2).', ...); IF (Failed()) RETURN
     f.service(186);
     if (bool(f.get(30))) {
       return;
     }
   }
   {
     const auto loop_gs1_end = f.get(184).integer();
     for (auto loop_gs1_i = std::int64_t(1); ; loop_gs1_i += 1) {
       f.set(95, v(loop_gs1_i));
       if (loop_gs1_i > loop_gs1_end) break;
     if (bool(compare(f.get(187), v(std::int64_t(0)), Relation::lt))) {
       // GSJointID cannot be negative; check row j
       f.service(188);
       if (bool(f.get(30))) {
         return;
       }
     }
       {
         const auto loop_gs2_end = f.get(184).integer();
         for (auto loop_gs2_i = std::int64_t(1); ; loop_gs2_i += 1) {
           f.set(91, v(loop_gs2_i));
           if (loop_gs2_i > loop_gs2_end) break;
           // IF (j == k) CYCLE
           if (bool(compare(f.get(150), f.get(149), Relation::eq))) continue;
     if (bool(compare(f.get(187), f.get(189), Relation::eq))) {
       // GSJointID must be unique for each joint
       f.service(190);
       if (bool(f.get(30))) {
         return;
       }
     }
         }
       }
     }
   }
   if (bool(compare(f.get(191), v(std::int64_t(0)), Relation::lt))) {
     // CALL SetErrStat(ErrID_Fatal, 'NumGSMembers cannot be negative.', ...); IF (Failed()) RETURN
     f.service(192);
     if (bool(f.get(30))) {
       return;
     }
   }
   if (bool(v(bool(compare(f.get(191), v(std::int64_t(0)), Relation::eq)) && bool(v(bool(v(bool(compare(f.get(174), f.get(175), Relation::ne)) || bool(compare(f.get(179), f.get(180), Relation::ne)))) || bool(compare(f.get(170), f.get(171), Relation::ne))))))) {
     // CALL SetErrStat(ErrID_Warn, 'A generalized support (GS) model is enabled ...', ErrStat, ErrMsg, RoutineName)
     f.service(193);
   }
   {
     const auto loop_gs3_end = f.get(191).integer();
     for (auto loop_gs3_i = std::int64_t(1); ; loop_gs3_i += 1) {
       f.set(95, v(loop_gs3_i));
       if (loop_gs3_i > loop_gs3_end) break;
     if (bool(compare(f.get(194), v(std::int64_t(0)), Relation::lt))) {
       // GSMemberID cannot be negative
       f.service(195);
       if (bool(f.get(30))) {
         return;
       }
     }
       {
         const auto loop_gs4_end = f.get(191).integer();
         for (auto loop_gs4_i = std::int64_t(1); ; loop_gs4_i += 1) {
           f.set(91, v(loop_gs4_i));
           if (loop_gs4_i > loop_gs4_end) break;
           // IF (j == k) CYCLE
           if (bool(compare(f.get(150), f.get(149), Relation::eq))) continue;
     if (bool(compare(f.get(194), f.get(196), Relation::eq))) {
       // GSMemberID must be unique for each member
       f.service(197);
       if (bool(f.get(30))) {
         return;
       }
     }
         }
       }
     if (bool(compare(f.get(198), v(std::int64_t(0)), Relation::lt))) {
       // GSMJointID1 cannot be negative
       f.service(199);
       if (bool(f.get(30))) {
         return;
       }
     }
     if (bool(compare(f.get(200), v(std::int64_t(0)), Relation::lt))) {
       // GSMJointID2 cannot be negative
       f.service(201);
       if (bool(f.get(30))) {
         return;
       }
     }
     if (bool(compare(f.get(198), f.get(200), Relation::eq))) {
       // GSMJointID1 and GSMJointID2 must be distinct
       f.service(202);
       if (bool(f.get(30))) {
         return;
       }
     }
       if (bool(compare(f.get(203), v(0.0), Relation::lt))) {
         // GSMDia1 cannot be negative
         f.service(204);
         if (bool(f.get(30))) {
           return;
         }
       } else if (bool(v(bool(v(bool(compare(f.get(174), f.get(175), Relation::ne)) || bool(compare(f.get(179), f.get(180), Relation::ne)))) && bool(f.get(205))))) {
         // GSMDia1 must be greater than zero when GSPotent or GSShadow is enabled
         f.service(206);
         if (bool(f.get(30))) {
           return;
         }
       }
       if (bool(compare(f.get(207), v(0.0), Relation::lt))) {
         // GSMDia2 cannot be negative
         f.service(208);
         if (bool(f.get(30))) {
           return;
         }
       } else if (bool(v(bool(v(bool(compare(f.get(174), f.get(175), Relation::ne)) || bool(compare(f.get(179), f.get(180), Relation::ne)))) && bool(f.get(209))))) {
         // GSMDia2 must be greater than zero when GSPotent or GSShadow is enabled
         f.service(210);
         if (bool(f.get(30))) {
           return;
         }
       }
     if (bool(compare(f.get(211), v(0.0), Relation::lt))) {
       // GSMCd1 cannot be negative
       f.service(212);
       if (bool(f.get(30))) {
         return;
       }
     }
     if (bool(compare(f.get(213), v(0.0), Relation::lt))) {
       // GSMCd2 cannot be negative
       f.service(214);
       if (bool(f.get(30))) {
         return;
       }
     }
     if (bool(compare(f.get(215), v(0.0), Relation::lt))) {
       // GSMTI1 cannot be negative
       f.service(216);
       if (bool(f.get(30))) {
         return;
       }
     }
     if (bool(compare(f.get(217), v(0.0), Relation::lt))) {
       // GSMTI2 cannot be negative
       f.service(218);
       if (bool(f.get(30))) {
         return;
       }
     }
       if (bool(compare(f.get(179), f.get(182), Relation::eq))) {
         if (bool(v(bool(v(bool(v(bool(compare(f.get(215), v(0.05), Relation::le)) || bool(compare(f.get(215), v(1.0), Relation::ge)))) || bool(compare(f.get(217), v(0.05), Relation::le)))) || bool(compare(f.get(217), v(1.0), Relation::ge))))) {
           // The turbulence intensity (GSMTI1/GSMTI2) for the Eames GS shadow model must be greater than 0.05 and less than 1
           f.service(219);
           if (bool(f.get(30))) {
             return;
           }
         }
         if (bool(v(bool(v(bool(compare(f.get(215), v(0.4), Relation::gt)) && bool(compare(f.get(215), v(1.0), Relation::lt)))) || bool(v(bool(compare(f.get(217), v(0.4), Relation::gt)) && bool(compare(f.get(217), v(1.0), Relation::lt))))))) {
           // CALL SetErrStat(ErrID_Warn, 'The turbulence intensity (GSMTI1/GSMTI2) for the Eames GS shadow model above 0.4 may return unphysical results. ...')
           f.service(220);
         }
       }
     }
   }
}
void AeroDyn_ValidateInputData_Fatal(Frame& f) {
   // CALL SetErrStat(ErrID_Fatal, ErrMsg_in, ErrStat, ErrMsg, RoutineName)
   f.service(1);
}
void AeroDyn_ValidateInputData_Failed(Frame& f) {
   // Failed = ErrStat >= AbortErrLev
   f.set(3, compare(f.get(1), f.get(2), Relation::ge));
}
void AeroDyn_Init_AFIparams(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // ALLOCATE(p_AFI(InputFileData % NumAFfiles), STAT = ErrStat2)
   f.service(4);
   if (bool(compare(f.get(5), v(std::int64_t(0)), Relation::ne))) {
     // CALL SetErrStat(ErrID_Fatal, 'Error allocating p_AFI.', ErrStat, ErrMsg, RoutineName)
     f.service(6);
     // RETURN
     return;
   }
   // AFI_InitInputs % InCol_Alfa = InputFileData % InCol_Alfa
   f.set(8, f.get(7));
   // AFI_InitInputs % InCol_Cl = InputFileData % InCol_Cl
   f.set(10, f.get(9));
   // AFI_InitInputs % InCol_Cd = InputFileData % InCol_Cd
   f.set(12, f.get(11));
   // AFI_InitInputs % InCol_Cm = InputFileData % InCol_Cm
   f.set(14, f.get(13));
   // IF (.NOT. InputFileData % UseBlCm) AFI_InitInputs % InCol_Cm = 0
   if (bool(unary(f.get(15), "not"))) {
     // AFI_InitInputs % InCol_Cm = 0
     f.set(14, v(std::int64_t(0)));
   }
   // AFI_InitInputs % InCol_Cpmin = InputFileData % InCol_Cpmin
   f.set(17, f.get(16));
   // AFI_InitInputs % AFTabMod = InputFileData % AFTabMod
   f.set(19, f.get(18));
   // AFI_InitInputs % UAMod = InputFileData % UA_Init % UAMod
   f.set(21, f.get(20));
   {
     const auto loop_1_end = f.get(22).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(23, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // AFI_InitInputs % FileName = InputFileData % AFNames(File)
       f.set(25, f.get(24));
       // CALL AFI_Init(AFI_InitInputs, p_AFI(File), ErrStat2, ErrMsg2, UnEc)
       f.service(26);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
       f.service(27);
       // IF (ErrStat >= AbortErrLev) EXIT
       if (bool(compare(f.get(28), f.get(29), Relation::ge))) {
         // EXIT
         goto loop_1_exit;
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // CALL AFI_DestroyInitInput(AFI_InitInputs, ErrStat2, ErrMsg2)
   f.service(30);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(28), f.get(29), Relation::ge))) {
     // RETURN
     return;
   }
}
void AeroDyn_Init_AAmodule(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // Interval = p_AD % DT
   f.set(5, f.get(4));
   // InitInp % NumBlades = p % NumBlades
   f.set(7, f.get(6));
   // InitInp % NumBlNds = p % NumBlNds
   f.set(9, f.get(8));
   // InitInp % airDens = AD_InputFileData % AirDens
   f.set(11, f.get(10));
   // InitInp % kinVisc = AD_InputFileData % KinVisc
   f.set(13, f.get(12));
   // InitInp % InputFile = AD_InputFileData % AA_InputFile
   f.set(15, f.get(14));
   // InitInp % RootName = p_AD % RootName
   f.set(17, f.get(16));
   // InitInp % SpdSound = AD_InputFileData % SpdSound
   f.set(19, f.get(18));
   // InitInp % HubHeight = DrvInitInp % HubPosition(3)
   f.set(21, f.get(20));
   // CALL AllocAry(InitInp % BlAFID, p % NumBlNds, p % NumBlades, 'InitInp%BlAFID', errStat2, ErrMsg2)
   f.service(22);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(23);
   // CALL AllocAry(InitInp % BlChord, p % NumBlNds, p % NumBlades, 'BlChord', errStat2, ErrMsg2)
   f.service(24);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(25);
   // CALL AllocAry(InitInp % BlSpn, p % NumBlNds, p % NumBlades, 'BlSpn', errStat2, ErrMsg2)
   f.service(26);
   // CALL SetErrStat(errStat2, errMsg2, errStat, errMsg, RoutineName)
   f.service(27);
   if (bool(compare(f.get(28), f.get(29), Relation::ge))) {
     // CALL cleanup
     f.service(30);
     // RETURN
     return;
   }
   {
     const auto loop_1_end = f.get(6).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(31, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       {
         const auto loop_2_end = f.get(32).integer();
         const auto loop_2_step = std::int64_t(1);
         for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
           f.set(33, v(loop_2_i));
           if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
           // InitInp % BlChord(j, k) = RotInputFileData % BladeProps(k) % BlChord(j)
           f.set(35, f.get(34));
           // InitInp % BlSpn(j, k) = RotInputFileData % BladeProps(k) % BlSpn(j)
           f.set(37, f.get(36));
           // InitInp % BlAFID(j, k) = RotInputFileData % BladeProps(k) % BlAFID(j)
           f.set(39, f.get(38));
           loop_2_continue:;
         }
         loop_2_exit:;
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // CALL AA_Init(InitInp, u, p % AA, xd, OtherState, y, m, Interval, p_AD % AFI, InitOut, ErrStat2, ErrMsg2)
   f.service(40);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(41);
   // CALL Cleanup
   f.service(42);
}
void AeroDyn_Init_AAmodule_Cleanup(Frame& f) {
   // CALL AA_DestroyInitInput(InitInp, ErrStat2, ErrMsg2)
   f.service(1);
}
void AeroDyn_Init_BEMTmodule(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // Interval = p_AD % DT
   f.set(5, f.get(4));
   // InitInp % numBlades = p % NumBlades
   f.set(7, f.get(6));
   // InitInp % airDens = InputFileData % AirDens
   f.set(9, f.get(8));
   // InitInp % kinVisc = InputFileData % KinVisc
   f.set(11, f.get(10));
   // InitInp % skewWakeMod = InputFileData % Skew_Mod
   f.set(13, f.get(12));
   // InitInp % skewRedistrMod = InputFileData % SkewRedistr_Mod
   f.set(15, f.get(14));
   // InitInp % yawCorrFactor = InputFileData % SkewModFactor
   f.set(17, f.get(16));
   // InitInp % MomentumCorr = InputFileData % SkewMomCorr
   f.set(19, f.get(18));
   if (bool(compare(f.get(12), f.get(20), Relation::ne))) {
     // InitInp % skewRedistrMod = SkewRedistrMod_None
     f.set(15, f.get(21));
     // InitInp % MomentumCorr = .FALSE.
     f.set(19, v(false));
   }
   // InitInp % aTol = InputFileData % IndToler
   f.set(23, f.get(22));
   // InitInp % useTipLoss = InputFileData % TipLoss
   f.set(25, f.get(24));
   // InitInp % useHubLoss = InputFileData % HubLoss
   f.set(27, f.get(26));
   // InitInp % useInduction = InputFileData % Wake_Mod == WakeMod_BEMT
   f.set(30, compare(f.get(28), f.get(29), Relation::eq));
   // InitInp % useTanInd = InputFileData % TanInd
   f.set(32, f.get(31));
   // InitInp % useAIDrag = InputFileData % AIDrag
   f.set(34, f.get(33));
   // InitInp % useTIDrag = InputFileData % TIDrag
   f.set(36, f.get(35));
   // InitInp % numBladeNodes = p % NumBlNds
   f.set(38, f.get(37));
   // InitInp % numReIterations = 1
   f.set(39, v(std::int64_t(1)));
   // InitInp % maxIndIterations = InputFileData % MaxIter
   f.set(41, f.get(40));
   // CALL ua_copyinitinput(inputfiledata % ua_init, initinp % ua_init, mesh_newcopy, errstat2, errmsg2)
   f.service(42);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(43);
   // CALL allocary(initinp % chord, initinp % numbladenodes, initinp % numblades, 'chord', errstat2, errmsg2)
   f.service(44);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(45);
   // CALL allocary(initinp % afindx, initinp % numbladenodes, initinp % numblades, 'AFindx', errstat2, errmsg2)
   f.service(46);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(47);
   // CALL allocary(initinp % zhub, initinp % numblades, 'zHub', errstat2, errmsg2)
   f.service(48);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(49);
   // CALL allocary(initinp % zlocal, initinp % numbladenodes, initinp % numblades, 'zLocal', errstat2, errmsg2)
   f.service(50);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(51);
   // CALL allocary(initinp % rlocal, initinp % numbladenodes, initinp % numblades, 'rLocal', errstat2, errmsg2)
   f.service(52);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(53);
   // CALL allocary(initinp % ztip, initinp % numblades, 'zTip', errstat2, errmsg2)
   f.service(54);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(55);
   // CALL allocary(initinp % rtipfix, initinp % numblades, 'rTipFix', errstat2, errmsg2)
   f.service(56);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(57);
   // CALL allocary(initinp % ua_init % uaoff_innernode, initinp % numblades, 'UAOff_innerNode', errstat2, errmsg2)
   f.service(58);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(59);
   // CALL allocary(initinp % ua_init % uaoff_outernode, initinp % numblades, 'UAOff_outerNode', errstat2, errmsg2)
   f.service(60);
   // CALL seterrstat(errstat2, errmsg2, errstat, errmsg, routinename)
   f.service(61);
   if (bool(compare(f.get(62), f.get(63), Relation::ge))) {
     // CALL Cleanup
     f.service(64);
     // RETURN
     return;
   }
   // rMax = 0.0_ReKi
   f.set(65, v(0.0));
   {
     const auto loop_1_end = f.get(66).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(67, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // InitInp % zHub(k) = TwoNorm(u_AD % BladeRootMotion(k) % Position(:, 1) - u_AD % HubMotion % Position(:, 1))
       f.set(69, f.get(68));
       // InitInp % zLocal(1, k) = InitInp % zHub(k) + TwoNorm(u_AD % BladeMotion(k) % Position(:, 1) - u_AD % BladeRootMotion(k) % Position(:, 1))
       f.set(72, (f.get(70) + f.get(71)));
       {
         const auto loop_2_end = f.get(37).integer();
         const auto loop_2_step = std::int64_t(1);
         for (auto loop_2_i = v(std::int64_t(2)).integer(); ; loop_2_i += loop_2_step) {
           f.set(73, v(loop_2_i));
           if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
           // InitInp % zLocal(j, k) = InitInp % zLocal(j - 1, k) + TwoNorm(u_AD % BladeMotion(k) % Position(:, j) - u_AD % BladeMotion(k) % Position(:, j - 1))
           f.set(76, (f.get(74) + f.get(75)));
           loop_2_continue:;
         }
         loop_2_exit:;
       }
       // InitInp % zTip(k) = InitInp % zLocal(p % NumBlNds, k)
       f.set(78, f.get(77));
       // y_hat_disk = u_AD % HubMotion % Orientation(2, :, 1)
       f.set(80, f.get(79));
       // z_hat_disk = u_AD % HubMotion % Orientation(3, :, 1)
       f.set(82, f.get(81));
       {
         const auto loop_3_end = f.get(37).integer();
         const auto loop_3_step = std::int64_t(1);
         for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
           f.set(73, v(loop_3_i));
           if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
           // tmp = u_AD % BladeMotion(k) % Position(:, j) - u_AD % HubMotion % Position(:, 1)
           f.set(85, (f.get(83) - f.get(84)));
           // tmp_sz_y = DOT_PRODUCT(tmp, y_hat_disk) ** 2
           f.set(88, binary(intrinsic("dot_product", {f.get(86), f.get(87)}), v(std::int64_t(2)), "**"));
           // tmp_sz = DOT_PRODUCT(tmp, z_hat_disk) ** 2
           f.set(90, binary(intrinsic("dot_product", {f.get(86), f.get(89)}), v(std::int64_t(2)), "**"));
           // InitInp % rLocal(j, k) = SQRT(tmp_sz + tmp_sz_y)
           f.set(93, intrinsic("sqrt", {(f.get(91) + f.get(92))}));
           // rMax = MAX(rMax, InitInp % rLocal(j, k))
           f.set(65, intrinsic("max", {f.get(94), f.get(95)}));
           loop_3_continue:;
         }
         loop_3_exit:;
       }
       // tmp(1) = 0.0_ReKi
       f.set(96, v(0.0));
       // tmp(2) = 0.0_ReKi
       f.set(97, v(0.0));
       // tmp(3) = RotInputFileData % BladeProps(k) % BlSpn(p % NumBlNds)
       f.set(99, f.get(98));
       // position = u_AD % BladeRootMotion(k) % Position(:, 1) + MATMUL(tmp, u_AD % BladeRootMotion(k) % RefOrientation(:, :, 1))
       f.set(102, (f.get(100) + intrinsic("matmul", {f.get(86), f.get(101)})));
       // tmp = position - u_AD % HubMotion % Position(:, 1)
       f.set(85, (f.get(103) - f.get(84)));
       // tmp_sz_y = DOT_PRODUCT(tmp, y_hat_disk) ** 2
       f.set(88, binary(intrinsic("dot_product", {f.get(86), f.get(87)}), v(std::int64_t(2)), "**"));
       // tmp_sz = DOT_PRODUCT(tmp, z_hat_disk) ** 2
       f.set(90, binary(intrinsic("dot_product", {f.get(86), f.get(89)}), v(std::int64_t(2)), "**"));
       // InitInp % rTipFix(k) = SQRT(tmp_sz + tmp_sz_y)
       f.set(104, intrinsic("sqrt", {(f.get(91) + f.get(92))}));
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // InitInp % UA_Init % UAOff_innerNode = 0
   f.set(105, v(std::int64_t(0)));
   // InitInp % UA_Init % UAOff_outerNode = p % NumBlNds + 1
   f.set(106, (f.get(37) + v(std::int64_t(1))));
   {
     const auto loop_4_end = f.get(66).integer();
     const auto loop_4_step = std::int64_t(1);
     for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
       f.set(67, v(loop_4_i));
       if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
       {
         const auto loop_5_end = f.get(37).integer();
         const auto loop_5_step = std::int64_t(1);
         for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
           f.set(73, v(loop_5_i));
           if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
           // frac = InitInp % rLocal(j, k) / rMax
           f.set(107, (f.get(95) / f.get(94)));
           if (bool(compare(f.get(108), f.get(109), Relation::lt))) {
             // InitInp % UA_Init % UAOff_innerNode(k) = MAX(InitInp % UA_Init % UAOff_innerNode(k), j)
             f.set(112, intrinsic("max", {f.get(110), f.get(111)}));
           } else if (bool(compare(f.get(108), f.get(113), Relation::gt))) {
             // InitInp % UA_Init % UAOff_outerNode(k) = MIN(InitInp % UA_Init % UAOff_outerNode(k), j)
             f.set(115, intrinsic("min", {f.get(114), f.get(111)}));
           }
           loop_5_continue:;
         }
         loop_5_exit:;
       }
       loop_4_continue:;
     }
     loop_4_exit:;
   }
   {
     const auto loop_6_end = f.get(66).integer();
     const auto loop_6_step = std::int64_t(1);
     for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
       f.set(67, v(loop_6_i));
       if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
       {
         const auto loop_7_end = f.get(37).integer();
         const auto loop_7_step = std::int64_t(1);
         for (auto loop_7_i = v(std::int64_t(1)).integer(); ; loop_7_i += loop_7_step) {
           f.set(73, v(loop_7_i));
           if (loop_7_step > 0 ? loop_7_i > loop_7_end : loop_7_i < loop_7_end) break;
           // InitInp % chord(j, k) = RotInputFileData % BladeProps(k) % BlChord(j)
           f.set(117, f.get(116));
           // InitInp % AFindx(j, k) = RotInputFileData % BladeProps(k) % BlAFID(j)
           f.set(119, f.get(118));
           loop_7_continue:;
         }
         loop_7_exit:;
       }
       loop_6_continue:;
     }
     loop_6_exit:;
   }
   // InitInp % UA_Flag = p_AD % UA_Flag
   f.set(121, f.get(120));
   // InitInp % SumPrint = InputFileData % SumPrint
   f.set(123, f.get(122));
   // InitInp % RootName = p % RootName
   f.set(125, f.get(124));
   // InitInp % BEM_Mod = InputFileData % BEM_Mod
   f.set(127, f.get(126));
   // p % BEM_Mod = InputFileData % BEM_Mod
   f.set(128, f.get(126));
   // Label = ''
   f.set(129, text(""));
   if (bool(compare(f.get(130), f.get(131), Relation::eq))) {
     // Label = 'Projection: legacy (NoSweepPitchTwist)'
     f.set(129, text("Projection: legacy (NoSweepPitchTwist)"));
   } else if (bool(compare(f.get(130), f.get(132), Relation::eq))) {
     // Label = 'Projection: Polar'
     f.set(129, text("Projection: Polar"));
   } else if (bool(compare(f.get(130), f.get(133), Relation::eq))) {
     // Label = 'Projection: Lifting Line'
     f.set(129, text("Projection: Lifting Line"));
   } else {
     // PRINT *, 'Invalid projection method'
     f.service(134);
     // STOP
     f.service(135);
   }
   if (bool(compare(f.get(136), f.get(137), Relation::eq))) {
     // Label = TRIM(Label) // ', BEM: legacy (2D)'
     f.set(129, binary(intrinsic("trim", {f.get(138)}), text(", BEM: legacy (2D)"), "//"));
   } else if (bool(compare(f.get(136), f.get(139), Relation::eq))) {
     // Label = TRIM(Label) // ', BEM: polar (3D)'
     f.set(129, binary(intrinsic("trim", {f.get(138)}), text(", BEM: polar (3D)"), "//"));
   } else {
     // PRINT *, 'Invalid BEM method'
     f.service(140);
     // STOP
     f.service(141);
   }
   if (bool(f.get(142))) {
     // Label = TRIM(Label) // ', MomentumCorrection'
     f.set(129, binary(intrinsic("trim", {f.get(138)}), text(", MomentumCorrection"), "//"));
   }
   if (bool(f.get(143))) {
     // Label = TRIM(Label) // ', Sector Average'
     f.set(129, binary(intrinsic("trim", {f.get(138)}), text(", Sector Average"), "//"));
   }
   // CALL WrScr('   ' // TRIM(Label))
   f.service(144);
   // k = LEN_TRIM(InitInp % RootName)
   f.set(67, intrinsic("len_trim", {f.get(145)}));
   if (bool(compare(f.get(146), v(std::int64_t(3)), Relation::gt))) {
     // InitInp % RootName = InitInp % RootName(1 : k - 3)
     f.set(125, f.get(147));
   }
   // InitInp % DBEMT_Mod = InputFileData % DBEMT_Mod
   f.set(149, f.get(148));
   // InitInp % tau1_const = InputFileData % tau1_const
   f.set(151, f.get(150));
   if (bool(compare(f.get(62), f.get(63), Relation::ge))) {
     // CALL cleanup
     f.service(152);
     // RETURN
     return;
   }
   // CALL BEMT_Init(InitInp, u, p % BEMT, x, xd, z, OtherState, p_AD % AFI, y, m, Interval, InitOut, ErrStat2, ErrMsg2)
   f.service(153);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(154);
   // IF (.NOT. equalRealNos(Interval, p_AD % DT)) CALL SetErrStat(ErrID_Fatal, "DTAero was changed in Init_BEMTmodule(); this is not allowed.", ErrStat2, ErrMsg2, RoutineName)
   if (bool(unary(f.get(155), "not"))) {
     // CALL SetErrStat(ErrID_Fatal, "DTAero was changed in Init_BEMTmodule(); this is not allowed.", ErrStat2, ErrMsg2, RoutineName)
     f.service(156);
   }
   // IF (p_AD % CompAeroMaps) p % BEMT % lin_nx = 0
   if (bool(f.get(157))) {
     // p % BEMT % lin_nx = 0
     f.set(158, v(std::int64_t(0)));
   }
   // CALL Cleanup
   f.service(159);
   // RETURN
   return;
}
void AeroDyn_Init_BEMTmodule_Cleanup(Frame& f) {
   // CALL BEMT_DestroyInitInput(InitInp, ErrStat2, ErrMsg2)
   f.service(1);
   // CALL BEMT_DestroyInitOutput(InitOut, ErrStat2, ErrMsg2)
   f.service(2);
}
void AeroDyn_Init_OLAF(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // InitInp % FVWFileName = InputFileData % FVWFileName
   f.set(5, f.get(4));
   // InitInp % DTaero = p % DT
   f.set(7, f.get(6));
   // nWings = 0
   f.set(8, v(std::int64_t(0)));
   {
     const auto loop_1_end = f.get(9).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(10, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // nWings = nWings + p % rotors(iR) % numBlades
       f.set(8, (f.get(11) + f.get(12)));
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // ALLOCATE(initinp % w(nwings), STAT = errstat2)
   f.service(13);
   // errmsg2 = 'Allocate W'
   f.set(14, text("Allocate W"));
   // IF (failed()) RETURN
   if (bool(f.get(15))) {
     // RETURN
     return;
   }
   // ALLOCATE(initinp % wingsmesh(nwings), STAT = errstat2)
   f.service(16);
   // errmsg2 = 'Allocate Wings Mesh'
   f.set(14, text("Allocate Wings Mesh"));
   // IF (failed()) RETURN
   if (bool(f.get(15))) {
     // RETURN
     return;
   }
   // InitInp % UA_Flag = p % UA_Flag
   f.set(18, f.get(17));
   if (bool(compare(f.get(9), v(std::int64_t(0)), Relation::eq))) {
     // InitInp % numBladeNodes = 0
     f.set(19, v(std::int64_t(0)));
     // InitInp % AirDens = InputFileData % AirDens
     f.set(21, f.get(20));
     // InitInp % KinVisc = InputFileData % KinVisc
     f.set(23, f.get(22));
     // InitInp % MHK = 0
     f.set(24, v(std::int64_t(0)));
     // InitInp % WtrDpth = 0.0_ReKi
     f.set(25, v(0.0));
     // InitInp % RootName = p % RootName(1 : LEN_TRIM(p % RootName) - 2)
     f.set(27, f.get(26));
   }
   // iW_incr = 0
   f.set(28, v(std::int64_t(0)));
   {
     const auto loop_2_end = f.get(9).integer();
     const auto loop_2_step = std::int64_t(1);
     for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
       f.set(10, v(loop_2_i));
       if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
       // InitInp % numBladeNodes = p % rotors(iR) % numBlNds
       f.set(19, f.get(29));
       // InitInp % AirDens = p % rotors(iR) % AirDens
       f.set(21, f.get(30));
       // InitInp % KinVisc = p % rotors(iR) % KinVisc
       f.set(23, f.get(31));
       // InitInp % MHK = p % rotors(iR) % MHK
       f.set(24, f.get(32));
       // InitInp % WtrDpth = p % rotors(iR) % WtrDpth
       f.set(25, f.get(33));
       // InitInp % RootName = p % RootName(1 : LEN_TRIM(p % RootName) - 2)
       f.set(27, f.get(26));
       {
         const auto loop_3_end = f.get(12).integer();
         const auto loop_3_step = std::int64_t(1);
         for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
           f.set(34, v(loop_3_i));
           if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
           // iW = iW_incr + iB
           f.set(37, (f.get(35) + f.get(36)));
           // InitInp % W(iW) % iRotor = iR
           f.set(39, f.get(38));
           // CALL allocary(initinp % w(iw) % chord, initinp % numbladenodes, 'chord', errstat2, errmsg2)
           f.service(40);
           // IF (failed()) RETURN
           if (bool(f.get(15))) {
             // RETURN
             return;
           }
           // CALL allocary(initinp % w(iw) % afindx, initinp % numbladenodes, 1, 'AFindx', errstat2, errmsg2)
           f.service(41);
           // IF (failed()) RETURN
           if (bool(f.get(15))) {
             // RETURN
             return;
           }
           // CALL allocary(rlocal, initinp % numbladenodes, 'rLocal', errstat2, errmsg2)
           f.service(42);
           // IF (failed()) RETURN
           if (bool(f.get(15))) {
             // RETURN
             return;
           }
           // rMax = 0.0_ReKi
           f.set(43, v(0.0));
           // y_hat_disk = u_AD % rotors(iR) % HubMotion % Orientation(2, :, 1)
           f.set(45, f.get(44));
           // z_hat_disk = u_AD % rotors(iR) % HubMotion % Orientation(3, :, 1)
           f.set(47, f.get(46));
           {
             const auto loop_4_end = f.get(48).integer();
             const auto loop_4_step = std::int64_t(1);
             for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
               f.set(49, v(loop_4_i));
               if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
               // tmp = u_AD % rotors(iR) % BladeMotion(iB) % Position(:, j) - u_AD % rotors(iR) % HubMotion % Position(:, 1)
               f.set(52, (f.get(50) - f.get(51)));
               // tmp_sz_y = DOT_PRODUCT(tmp, y_hat_disk) ** 2
               f.set(55, binary(intrinsic("dot_product", {f.get(53), f.get(54)}), v(std::int64_t(2)), "**"));
               // tmp_sz = DOT_PRODUCT(tmp, z_hat_disk) ** 2
               f.set(57, binary(intrinsic("dot_product", {f.get(53), f.get(56)}), v(std::int64_t(2)), "**"));
               // rLocal(j) = SQRT(tmp_sz + tmp_sz_y)
               f.set(60, intrinsic("sqrt", {(f.get(58) + f.get(59))}));
               // rMax = MAX(rMax, rLocal(j))
               f.set(43, intrinsic("max", {f.get(61), f.get(62)}));
               loop_4_continue:;
             }
             loop_4_exit:;
           }
           // InitInp % W(iW) % UAOff_innerNode = 0
           f.set(63, v(std::int64_t(0)));
           // InitInp % W(iW) % UAOff_outerNode = p % rotors(iR) % NumBlNds + 1
           f.set(64, (f.get(48) + v(std::int64_t(1))));
           {
             const auto loop_5_end = f.get(48).integer();
             const auto loop_5_step = std::int64_t(1);
             for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
               f.set(49, v(loop_5_i));
               if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
               // frac = rLocal(j) / rMax
               f.set(65, (f.get(62) / f.get(61)));
               if (bool(compare(f.get(66), f.get(67), Relation::lt))) {
                 // InitInp % W(iW) % UAOff_innerNode = MAX(InitInp % W(iW) % UAOff_innerNode, j)
                 f.set(63, intrinsic("max", {f.get(68), f.get(69)}));
               } else if (bool(compare(f.get(66), f.get(70), Relation::gt))) {
                 // InitInp % W(iW) % UAOff_outerNode = MIN(InitInp % W(iW) % UAOff_outerNode, j)
                 f.set(64, intrinsic("min", {f.get(71), f.get(69)}));
               }
               loop_5_continue:;
             }
             loop_5_exit:;
           }
           // IF (ALLOCATED(rLocal)) DEALLOCATE(rLocal)
           if (bool(f.get(72))) {
             // DEALLOCATE(rLocal)
             f.service(73);
           }
           {
             const auto loop_6_end = f.get(48).integer();
             const auto loop_6_step = std::int64_t(1);
             for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
               f.set(49, v(loop_6_i));
               if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
               // InitInp % W(iW) % Chord(j) = InputFileData % rotors(iR) % BladeProps(iB) % BlChord(j)
               f.set(75, f.get(74));
               // InitInp % W(iW) % AFindx(j, 1) = InputFileData % rotors(iR) % BladeProps(iB) % BlAFID(j)
               f.set(77, f.get(76));
               loop_6_continue:;
             }
             loop_6_exit:;
           }
           // CALL MeshCopy(SrcMesh = u_AD % rotors(iR) % BladeMotion(iB), DestMesh = InitInp % WingsMesh(iW), CtrlCode = MESH_COUSIN, Orientation = .TRUE., TranslationVel = .TRUE., RotationVel = .TRUE., ErrStat = ErrStat2, ErrMess = ErrMsg2)
           f.service(78);
           // IF (Failed()) RETURN
           if (bool(f.get(79))) {
             // RETURN
             return;
           }
           loop_3_continue:;
         }
         loop_3_exit:;
       }
       // CALL UA_CopyInitInput(InputFileData % UA_Init, InitInp % UA_Init, MESH_NEWCOPY, ErrStat2, ErrMsg2)
       f.service(80);
       // iW_incr = iW_incr + p % rotors(iR) % numBlades
       f.set(28, (f.get(35) + f.get(12)));
       loop_2_continue:;
     }
     loop_2_exit:;
   }
   // CALL fvw_init(p % afi, initinp, u, p % fvw, x, xd, z, otherstate, m % fvw_y, m % fvw, interval, initout, errstat2, errmsg2)
   f.service(81);
   // IF (failed()) RETURN
   if (bool(f.get(15))) {
     // RETURN
     return;
   }
   // CALL allocary(m % inflow(1) % inflowwakevel, 3, SIZE(m % fvw % r_wind, dim = 2), 'InflowWakeVel', errstat2, errmsg2)
   f.service(82);
   // IF (failed()) RETURN
   if (bool(f.get(15))) {
     // RETURN
     return;
   }
   // m % Inflow(1) % InflowWakeVel = 0.0_ReKi
   f.set(83, v(0.0));
   if (bool(unary(f.get(84), "not"))) {
     // errstat2 = errid_fatal
     f.set(86, f.get(85));
     // errmsg2 = "DTAero was changed in Init_FVWmodule(); this is not allowed yet."
     f.set(14, text("DTAero was changed in Init_FVWmodule(); this is not allowed yet."));
     // IF (failed()) RETURN
     if (bool(f.get(15))) {
       // RETURN
       return;
     }
   }
   // CALL CleanUp
   f.service(87);
}
void AeroDyn_Init_OLAF_Cleanup(Frame& f) {
   // CALL FVW_DestroyInitInput(InitInp, ErrStat2, ErrMsg2)
   f.service(1);
   // CALL FVW_DestroyInitOutput(InitOut, ErrStat2, ErrMsg2)
   f.service(2);
   // IF (ALLOCATED(rLocal)) DEALLOCATE(rLocal)
   if (bool(f.get(3))) {
     // DEALLOCATE(rLocal)
     f.service(4);
   }
}
void AeroDyn_Init_OLAF_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, 'Init_OLAF')
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
   // IF (Failed) CALL CleanUp
   if (bool(f.get(5))) {
     // CALL CleanUp
     f.service(6);
   }
}
void AeroDyn_AD_InitVars(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // LinearizeLoc = Linearize .OR. CompAeroMaps .OR. (p % MHK /= MHK_None)
   f.set(8, v(bool(v(bool(f.get(4)) || bool(f.get(5)))) || bool((compare(f.get(6), f.get(7), Relation::ne)))));
   // RotorLabel = 'R' // TRIM(Num2LStr(iR))
   f.set(10, binary(text("R"), intrinsic("trim", {f.get(9)}), "//"));
   // Perturb = 2.0_R8Ki * D2R_D
   f.set(12, (v(2.0) * f.get(11)));
   {
     const auto loop_1_end = f.get(13).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(14, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // PerturbBlade(i) = 0.2_R8Ki * D2R_D * InputFileData % BladeProps(i) % BlSpn(InputFileData % BladeProps(i) % NumBlNds)
       f.set(16, ((v(0.2) * f.get(11)) * f.get(15)));
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   if (bool(compare(f.get(17), v(std::int64_t(0)), Relation::gt))) {
     // PerturbTower = 0.2_R8Ki * D2R_D * u % TowerMotion % Position(3, u % TowerMotion % NNodes)
     f.set(19, ((v(0.2) * f.get(11)) * f.get(18)));
   } else {
     // PerturbTower = 0.0_R8Ki
     f.set(19, v(0.0));
   }
   // ALLOCATE(InitOut % Vars % x(0))
   f.service(20);
   if (bool(compare((f.get(21) / v(std::int64_t(2))), v(std::int64_t(0)), Relation::gt))) {
     {
       const auto loop_2_end = f.get(13).integer();
       const auto loop_2_step = std::int64_t(1);
       for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
         f.set(22, v(loop_2_i));
         if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
         {
           const auto loop_3_end = f.get(23).integer();
           const auto loop_3_step = std::int64_t(1);
           for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
             f.set(14, v(loop_3_i));
             if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
             // CALL MV_AddVar(InitOut % Vars % x, "DBEMT%Element%vind", FieldScalar, DatLoc(AD_x_BEMT_DBEMT_element_vind, i, j), Num = 2, Flags = IOR(VF_DerivOrder2, VF_RotFrame), Perturb = Perturb, LinNames = [DBEMTLinName(j, i, "axial", .FALSE.), DBEMTLinName(j, i, "tangential", .FALSE.)])
             f.service(24);
             loop_3_continue:;
           }
           loop_3_exit:;
         }
         loop_2_continue:;
       }
       loop_2_exit:;
     }
     {
       const auto loop_4_end = f.get(13).integer();
       const auto loop_4_step = std::int64_t(1);
       for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
         f.set(22, v(loop_4_i));
         if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
         {
           const auto loop_5_end = f.get(23).integer();
           const auto loop_5_step = std::int64_t(1);
           for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
             f.set(14, v(loop_5_i));
             if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
             // CALL MV_AddVar(InitOut % Vars % x, "DBEMT%Element%vind_1", FieldScalar, DatLoc(AD_x_BEMT_DBEMT_element_vind_1, i, j), Num = 2, Flags = IOR(VF_DerivOrder2, VF_RotFrame), Perturb = Perturb, LinNames = [DBEMTLinName(j, i, "axial", .TRUE.), DBEMTLinName(j, i, "tangential", .TRUE.)])
             f.service(25);
             loop_5_continue:;
           }
           loop_5_exit:;
         }
         loop_4_continue:;
       }
       loop_4_exit:;
     }
   }
   {
     const auto loop_6_end = f.get(26).integer();
     const auto loop_6_step = std::int64_t(1);
     for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
       f.set(27, v(loop_6_i));
       if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
       // i = p % BEMT % UA % lin_xIndx(n, 1)
       f.set(14, f.get(28));
       // j = p % BEMT % UA % lin_xIndx(n, 2)
       f.set(22, f.get(29));
       // state = p % BEMT % UA % lin_xIndx(n, 3)
       f.set(31, f.get(30));
       { const auto select_7 = f.get(32);
         if (bool(binary(select_7, v(std::int64_t(1)), "==")) || bool(binary(select_7, v(std::int64_t(2)), "=="))) {
           // NodeLabel = 'x' // TRIM(Num2Lstr(state)) // ' blade ' // TRIM(Num2Lstr(j)) // ', node ' // TRIM(Num2Lstr(i)) // ', rad'
           f.set(36, binary(binary(binary(binary(binary(binary(text("x"), intrinsic("trim", {f.get(33)}), "//"), text(" blade "), "//"), intrinsic("trim", {f.get(34)}), "//"), text(", node "), "//"), intrinsic("trim", {f.get(35)}), "//"), text(", rad"), "//"));
         } else if (bool(binary(select_7, v(std::int64_t(3)), "==")) || bool(binary(select_7, v(std::int64_t(4)), "==")) || bool(binary(select_7, v(std::int64_t(5)), "=="))) {
           // NodeLabel = 'x' // TRIM(Num2Lstr(state)) // ' blade ' // TRIM(Num2Lstr(j)) // ', node ' // TRIM(Num2Lstr(i)) // ', -'
           f.set(36, binary(binary(binary(binary(binary(binary(text("x"), intrinsic("trim", {f.get(33)}), "//"), text(" blade "), "//"), intrinsic("trim", {f.get(34)}), "//"), text(", node "), "//"), intrinsic("trim", {f.get(35)}), "//"), text(", -"), "//"));
         }
       }
       // CALL MV_AddVar(InitOut % Vars % x, NodeLabel, FieldScalar, DatLoc(AD_x_BEMT_UA_element_x, i, j), iAry = state, Flags = IOR(VF_DerivOrder1, VF_RotFrame), Perturb = p % BEMT % UA % dx(state), LinNames = [NodeLabel])
       f.service(37);
       loop_6_continue:;
     }
     loop_6_exit:;
   }
   if (bool(compare(f.get(38), v(std::int64_t(0)), Relation::gt))) {
     // CALL SetErrStat(ErrID_Fatal, 'Number of lin states for bem should be zero', ErrStat, ErrMsg, RoutineName)
     f.service(39);
     // RETURN
     return;
   }
   // CALL MV_AddMeshVar(InitOut % Vars % u, "Nacelle", [FieldTransDisp, FieldOrientation], DatLoc(AD_u_NacelleMotion), Mesh = u % NacelleMotion, Perturbs = [PerturbBlade(1), Perturb])
   f.service(40);
   // CALL MV_AddMeshVar(InitOut % Vars % u, "Hub", [FieldTransDisp, FieldOrientation, FieldAngularVel], DatLoc(AD_u_HubMotion), Mesh = u % HubMotion, Perturbs = [PerturbBlade(1), Perturb, Perturb])
   f.service(41);
   // CALL MV_AddMeshVar(InitOut % Vars % u, "TFin", [FieldTransDisp, FieldOrientation, FieldTransVel], DatLoc(AD_u_TFinMotion), Mesh = u % TFinMotion, Perturbs = [Perturb, Perturb, Perturb])
   f.service(42);
   // CALL MV_AddMeshVar(InitOut % Vars % u, "Tower", [FieldTransDisp, FieldOrientation, FieldTransVel, FieldTransAcc], DatLoc(AD_u_TowerMotion), Mesh = u % TowerMotion, Perturbs = [PerturbTower, Perturb, PerturbTower, PerturbTower])
   f.service(43);
   // CALL MV_AddMeshVar(InitOut % Vars % u, "General Support", [FieldTransDisp, FieldTransVel], DatLoc(AD_u_GSMotion), Mesh = u % GSMotion, Perturbs = [PerturbTower, PerturbTower], Active = p % hasGSMod)
   f.service(81);
   {
     const auto loop_8_end = f.get(13).integer();
     const auto loop_8_step = std::int64_t(1);
     for (auto loop_8_i = v(std::int64_t(1)).integer(); ; loop_8_i += loop_8_step) {
       f.set(22, v(loop_8_i));
       if (loop_8_step > 0 ? loop_8_i > loop_8_end : loop_8_i < loop_8_end) break;
       // CALL MV_AddMeshVar(InitOut % Vars % u, "Blade root " // Num2LStr(j), [FieldOrientation], DatLoc(AD_u_BladeRootMotion, j), Mesh = u % BladeRootMotion(j), Perturbs = [Perturb])
       f.service(44);
       loop_8_continue:;
     }
     loop_8_exit:;
   }
   {
     const auto loop_9_end = f.get(13).integer();
     const auto loop_9_step = std::int64_t(1);
     for (auto loop_9_i = v(std::int64_t(1)).integer(); ; loop_9_i += loop_9_step) {
       f.set(22, v(loop_9_i));
       if (loop_9_step > 0 ? loop_9_i > loop_9_end : loop_9_i < loop_9_end) break;
       // Flags = VF_None
       f.set(46, f.get(45));
       // IF (j == 1) Flags = VF_AeroMap
       if (bool(compare(f.get(47), v(std::int64_t(1)), Relation::eq))) {
         // Flags = VF_AeroMap
         f.set(46, f.get(48));
       }
       // CALL MV_AddMeshVar(InitOut % Vars % u, "Blade " // Num2LStr(j), [FieldTransDisp, FieldOrientation, FieldTransVel], DatLoc(AD_u_BladeMotion, j), Flags = Flags, Mesh = u % BladeMotion(j), Perturbs = [PerturbBlade(j), Perturb, PerturbBlade(j)])
       f.service(49);
       // CALL MV_AddMeshVar(InitOut % Vars % u, "Blade " // Num2LStr(j), [FieldAngularVel, FieldTransAcc, FieldAngularAcc], DatLoc(AD_u_BladeMotion, j), Mesh = u % BladeMotion(j), Perturbs = [Perturb, PerturbBlade(j), Perturb])
       f.service(50);
       loop_9_continue:;
     }
     loop_9_exit:;
   }
   {
     const auto loop_10_end = f.get(13).integer();
     const auto loop_10_step = std::int64_t(1);
     for (auto loop_10_i = v(std::int64_t(1)).integer(); ; loop_10_i += loop_10_step) {
       f.set(22, v(loop_10_i));
       if (loop_10_step > 0 ? loop_10_i > loop_10_end : loop_10_i < loop_10_end) break;
       // CALL MV_AddVar(InitOut % Vars % u, "UserProp Blade" // IdxStr(j), FieldScalar, DatLoc(AD_u_UserProp), jAry = j, Flags = VF_Linearize + VF_RotFrame, Num = p % NumBlNds, Perturb = Perturb, LinNames = [(MV_LinName('User property on blade ' // TRIM(Num2LStr(j)) // ', node ' // TRIM(Num2LStr(i)) // ', -'), i = 1, p % NumBlNds)])
       f.service(51);
       loop_10_continue:;
     }
     loop_10_exit:;
   }
   // CALL MV_AddVar(InitOut % Vars % u, "HWindSpeed", FieldScalar, DatLoc(AD_u_HWindSpeed), Flags = VF_ExtLin + VF_Linearize, Perturb = Perturb, LinNames = ['Extended input: horizontal wind speed (steady/uniform wind), m/s'])
   f.service(52);
   // CALL MV_AddVar(InitOut % Vars % u, "PLExp", FieldScalar, DatLoc(AD_u_PLexp), Flags = VF_ExtLin + VF_Linearize, Perturb = Perturb, LinNames = ['Extended input: vertical power-law shear exponent, -'])
   f.service(53);
   // CALL MV_AddVar(InitOut % Vars % u, "PropagationDir", FieldScalar, DatLoc(AD_u_PropagationDir), Flags = VF_ExtLin + VF_Linearize, Perturb = Perturb, LinNames = ['Extended input: propagation direction, rad'])
   f.service(54);
   // CALL MV_AddMeshVar(InitOut % Vars % y, "Nacelle", LoadFields, DatLoc(AD_y_NacelleLoad), Mesh = y % NacelleLoad)
   f.service(55);
   // CALL MV_AddMeshVar(InitOut % Vars % y, "Hub", LoadFields, DatLoc(AD_y_HubLoad), Mesh = y % HubLoad)
   f.service(56);
   // CALL MV_AddMeshVar(InitOut % Vars % y, "TFin", LoadFields, DatLoc(AD_y_TFinLoad), Mesh = y % TFinLoad)
   f.service(57);
   // CALL MV_AddMeshVar(InitOut % Vars % y, "Tower", LoadFields, DatLoc(AD_y_TowerLoad), Mesh = y % TowerLoad)
   f.service(58);
   // CALL MV_AddMeshVar(InitOut % Vars % y, "General Support", LoadFields, DatLoc(AD_y_GSLoad), Mesh = y % GSLoad, Active = (p % GSAero /= GSAero_none))
   f.service(82);
   {
     const auto loop_11_end = f.get(13).integer();
     const auto loop_11_step = std::int64_t(1);
     for (auto loop_11_i = v(std::int64_t(1)).integer(); ; loop_11_i += loop_11_step) {
       f.set(22, v(loop_11_i));
       if (loop_11_step > 0 ? loop_11_i > loop_11_end : loop_11_i < loop_11_end) break;
       // Flags = VF_Line
       f.set(46, f.get(59));
       // IF (j == 1) Flags = IOR(Flags, VF_AeroMap)
       if (bool(compare(f.get(47), v(std::int64_t(1)), Relation::eq))) {
         // Flags = IOR(Flags, VF_AeroMap)
         f.set(46, intrinsic("ior", {f.get(60), f.get(48)}));
       }
       // CALL MV_AddMeshVar(InitOut % Vars % y, "Blade " // Num2LStr(j), LoadFields, DatLoc(AD_y_BladeLoad, j), Flags = Flags, Mesh = y % BladeLoad(j))
       f.service(61);
       loop_11_continue:;
     }
     loop_11_exit:;
   }
   {
     const auto loop_12_end = f.get(62).integer();
     const auto loop_12_step = std::int64_t(1);
     for (auto loop_12_i = v(std::int64_t(1)).integer(); ; loop_12_i += loop_12_step) {
       f.set(22, v(loop_12_i));
       if (loop_12_step > 0 ? loop_12_i > loop_12_end : loop_12_i < loop_12_end) break;
       // CALL MV_AddVar(InitOut % Vars % y, InitOut % WriteOutputHdr(j), FieldScalar, DatLoc(AD_y_WriteOutput), iAry = j, Flags = VF_WriteOut + OutParamFlags(p % OutParam(j) % Indx), LinNames = [TRIM(InitOut % WriteOutputHdr(j)) // ', ' // TRIM(InitOut % WriteOutputUnt(j))])
       f.service(63);
       loop_12_continue:;
     }
     loop_12_exit:;
   }
   {
     const auto loop_13_end = (f.get(62) + f.get(64)).integer();
     const auto loop_13_step = std::int64_t(1);
     for (auto loop_13_i = (f.get(62) + v(std::int64_t(1))).integer(); ; loop_13_i += loop_13_step) {
       f.set(22, v(loop_13_i));
       if (loop_13_step > 0 ? loop_13_i > loop_13_end : loop_13_i < loop_13_end) break;
       // CALL MV_AddVar(InitOut % Vars % y, InitOut % WriteOutputHdr(j), FieldScalar, DatLoc(AD_y_WriteOutput), iAry = j, Flags = VF_WriteOut + VF_RotFrame, LinNames = [TRIM(InitOut % WriteOutputHdr(j)) // ', ' // TRIM(InitOut % WriteOutputUnt(j))])
       f.service(65);
       loop_13_continue:;
     }
     loop_13_exit:;
   }
   // CALL mv_initvarsjac(initout % vars, m % jac, linearizeloc, errstat2, errmsg2)
   f.service(66);
   // IF (failed()) RETURN
   if (bool(f.get(67))) {
     // RETURN
     return;
   }
   if (bool(f.get(68))) {
     // CALL ad_copyrotcontinuousstatetype(x, m % x_init, mesh_newcopy, errstat2, errmsg2)
     f.service(69);
     // IF (failed()) RETURN
     if (bool(f.get(67))) {
       // RETURN
       return;
     }
     // CALL ad_copyrotcontinuousstatetype(x, m % x_perturb, mesh_newcopy, errstat2, errmsg2)
     f.service(70);
     // IF (failed()) RETURN
     if (bool(f.get(67))) {
       // RETURN
       return;
     }
     // CALL ad_copyrotcontinuousstatetype(x, m % dxdt_lin, mesh_newcopy, errstat2, errmsg2)
     f.service(71);
     // IF (failed()) RETURN
     if (bool(f.get(67))) {
       // RETURN
       return;
     }
     // CALL ad_copyrotinputtype(u, m % u_perturb, mesh_newcopy, errstat2, errmsg2)
     f.service(72);
     // IF (failed()) RETURN
     if (bool(f.get(67))) {
       // RETURN
       return;
     }
     // CALL ad_copyrotoutputtype(y, m % y_lin, mesh_newcopy, errstat2, errmsg2)
     f.service(73);
     // IF (failed()) RETURN
     if (bool(f.get(67))) {
       // RETURN
       return;
     }
     // CALL ad_copyrototherstatetype(otherstate, m % otherstate_init, mesh_newcopy, errstat2, errmsg2)
     f.service(74);
     // IF (failed()) RETURN
     if (bool(f.get(67))) {
       // RETURN
       return;
     }
     // CALL ad_copyrototherstatetype(otherstate, m % otherstate_jac, mesh_newcopy, errstat2, errmsg2)
     f.service(75);
     // IF (failed()) RETURN
     if (bool(f.get(67))) {
       // RETURN
       return;
     }
     // CALL ad_copyrotconstraintstatetype(z, m % z_lin, mesh_newcopy, errstat2, errmsg2)
     f.service(76);
     // IF (failed()) RETURN
     if (bool(f.get(67))) {
       // RETURN
       return;
     }
     if (bool(compare(f.get(77), f.get(78), Relation::eq))) {
       // CALL allocary(m % bemt % axind_op, p % numblnds, p % numblades, 'm%BEMT%AxInd_op', errstat2, errmsg2)
       f.service(79);
       // IF (failed()) RETURN
       if (bool(f.get(67))) {
         // RETURN
         return;
       }
       // CALL allocary(m % bemt % tnind_op, p % numblnds, p % numblades, 'm%BEMT%TnInd_op', errstat2, errmsg2)
       f.service(80);
       // IF (failed()) RETURN
       if (bool(f.get(67))) {
         // RETURN
         return;
       }
     }
   }
}
void AeroDyn_AD_InitVars_DBEMTLinName(Frame& f) {
   // DBEMTLinName = 'vind (' // TRIM(Direction) // ') at blade ' // TRIM(Num2LStr(BladeNum)) // ', node ' // TRIM(Num2LStr(NodeNum)) // ', m/s'
   f.set(4, binary(binary(binary(binary(binary(binary(text("vind ("), intrinsic("trim", {f.get(1)}), "//"), text(") at blade "), "//"), intrinsic("trim", {f.get(2)}), "//"), text(", node "), "//"), intrinsic("trim", {f.get(3)}), "//"), text(", m/s"), "//"));
   // IF (Deriv) DBEMTLinName = 'First time derivative of ' // TRIM(DBEMTLinName) // "/s"
   if (bool(f.get(5))) {
     // DBEMTLinName = 'First time derivative of ' // TRIM(DBEMTLinName) // "/s"
     f.set(4, binary(binary(text("First time derivative of "), intrinsic("trim", {f.get(6)}), "//"), text("/s"), "//"));
   }
}
void AeroDyn_AD_InitVars_OutParamFlags(Frame& f) {
   if (bool(intrinsic("any", {compare(f.get(1), f.get(2), Relation::eq)}))) {
     // OutParamFlags = VF_RotFrame
     f.set(4, f.get(3));
   } else {
     // OutParamFlags = VF_None
     f.set(4, f.get(5));
   }
}
void AeroDyn_AD_InitVars_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
}
void AeroDyn_AD_JacobianPInput(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ''
   f.set(3, text(""));
   // StartNode = 1
   f.set(4, v(std::int64_t(1)));
   {
     // iVarHWindSpeed = 0
     f.set(5, v(std::int64_t(0)));
     // iVarPLexp = 0
     f.set(6, v(std::int64_t(0)));
     // iVarPropagationDir = 0
     f.set(7, v(std::int64_t(0)));
     {
       const auto loop_1_end = f.get(8).integer();
       const auto loop_1_step = std::int64_t(1);
       for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
         f.set(9, v(loop_1_i));
         if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
         { const auto select_2 = f.get(10);
           if (bool(binary(select_2, f.get(11), "=="))) {
             // iVarHWindSpeed = i
             f.set(5, f.get(12));
           } else if (bool(binary(select_2, f.get(13), "=="))) {
             // iVarPLexp = i
             f.set(6, f.get(12));
           } else if (bool(binary(select_2, f.get(14), "=="))) {
             // iVarPropagationDir = i
             f.set(7, f.get(12));
           }
         }
         loop_1_continue:;
       }
       loop_1_exit:;
     }
     // CALL AD_CalcWind_Rotor(t, u, p_AD % FlowField, p, p_AD, m_AD, RotInflow, StartNode, ErrStat, ErrMsg)
     f.service(15);
     // IF (ErrStat >= AbortErrLev) RETURN
     if (bool(compare(f.get(16), f.get(17), Relation::ge))) {
       // RETURN
       return;
     }
     // CALL AD_CalcWind_GS(t, u, p_AD % FlowField, p_AD % GS, p_AD, m_AD, GSInflow, StartNode, ErrStat, ErrMsg)
     f.service(105);
     // IF (ErrStat >= AbortErrLev) RETURN
     if (bool(compare(f.get(16), f.get(17), Relation::ge))) {
       return;
     }
     if (bool(v(bool(v(bool(compare(f.get(18), v(std::int64_t(0)), Relation::gt)) || bool(compare(f.get(19), v(std::int64_t(0)), Relation::gt)))) || bool(compare(f.get(20), v(std::int64_t(0)), Relation::gt))))) {
       // CALL ifw_flowfield_copyflowfieldtype(p_ad % flowfield, ff_perturb, mesh_newcopy, errstat2, errmsg2)
       f.service(21);
       // IF (failed()) RETURN
       if (bool(f.get(22))) {
         // RETURN
         return;
       }
       // FF_ptr => FF_perturb
       f.service(23);
     } else {
       // FF_ptr => p_AD % FlowField
       f.service(24);
     }
     if (bool(compare(f.get(25), f.get(26), Relation::eq))) {
       // CALL setinputs(t, p, p_ad, u, rotinflow, gsinflow, m, indx, errstat2, errmsg2)
       f.service(27);
       // IF (failed()) RETURN
       if (bool(f.get(22))) {
         // RETURN
         return;
       }
       // CALL computeFrozenWake(m % BEMT_u(indx), p % BEMT, m % BEMT_y, m % BEMT)
       f.service(28);
       // m % BEMT % UseFrozenWake = .TRUE.
       f.set(29, v(true));
     }
     // CALL ad_copyrotcontinuousstatetype(x, m % x_init, mesh_updatecopy, errstat2, errmsg2)
     f.service(30);
     // IF (failed()) RETURN
     if (bool(f.get(22))) {
       // RETURN
       return;
     }
     // CALL ad_copyrototherstatetype(otherstate, m % otherstate_init, mesh_updatecopy, errstat2, errmsg2)
     f.service(31);
     // IF (failed()) RETURN
     if (bool(f.get(22))) {
       // RETURN
       return;
     }
     // CALL ad_copyinput(u_ad, m_ad % u_perturb, mesh_updatecopy, errstat2, errmsg2)
     f.service(32);
     // IF (failed()) RETURN
     if (bool(f.get(22))) {
       // RETURN
       return;
     }
     if (bool(v(bool((compare(f.get(33), f.get(34), Relation::ne))) && bool((unary(f.get(35), "not")))))) {
       // CALL setinputs(t, p, p_ad, u, rotinflow, gsinflow, m, indx, errstat2, errmsg2)
       f.service(36);
       // IF (failed()) RETURN
       if (bool(f.get(22))) {
         // RETURN
         return;
       }
       // CALL bemt_initstates(t, m % bemt_u(indx), p % bemt, m % x_init % bemt, xd % bemt, z % bemt, m % otherstate_init % bemt, m % bemt, p_ad % afi, errstat2, errmsg2)
       f.service(37);
       // IF (failed()) RETURN
       if (bool(f.get(22))) {
         // RETURN
         return;
       }
     }
     // CALL ad_copyrotinputtype(u, u_perturb, mesh_updatecopy, errstat2, errmsg2)
     f.service(38);
     // IF (failed()) RETURN
     if (bool(f.get(22))) {
       // RETURN
       return;
     }
     // CALL AD_VarsPackInput(Vars, u, m % Jac % u)
     f.service(39);
     // CALL ad_copyrotinflowtype(rotinflow, rotinflow_perturb, mesh_newcopy, errstat2, errmsg2); IF (failed()) RETURN
     f.service(43);
     if (bool(f.get(22))) {
       return;
     }
     // CALL AD_CopyElemInflowType(GSInflow, GSInflow_perturb, MESH_NEWCOPY, ErrStat2, ErrMsg2); IF (failed()) RETURN
     f.service(106);
     if (bool(f.get(22))) {
       return;
     }
     if (bool(f.get(40))) {
       if (bool(unary(f.get(41), "not"))) {
         // CALL allocary(dydu, vars % ny, vars % nu, 'dYdu', errstat2, errmsg2)
         f.service(42);
         // IF (failed()) RETURN
         if (bool(f.get(22))) {
           // RETURN
           return;
         }
       }
       {
         const auto loop_3_end = f.get(8).integer();
         const auto loop_3_step = std::int64_t(1);
         for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
           f.set(9, v(loop_3_i));
           if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
           {
             const auto loop_4_end = f.get(44).integer();
             const auto loop_4_step = std::int64_t(1);
             for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
               f.set(45, v(loop_4_i));
               if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
               // CALL ad_copyrotconstraintstatetype(z, m % z_lin, mesh_updatecopy, errstat2, errmsg2)
               f.service(46);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL ad_copyrototherstatetype(m % otherstate_init, m % otherstate_jac, mesh_updatecopy, errstat2, errmsg2)
               f.service(47);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL MV_Perturb(Vars % u(i), j, 1, m % Jac % u, m % Jac % u_perturb)
               f.service(48);
               // CALL AD_VarsUnpackInput(Vars, m % Jac % u_perturb, u_perturb)
               f.service(49);
               // IF (ASSOCIATED(FF_ptr, FF_perturb)) CALL PerturbFlowField(Vars % u(i), p_AD % FlowField, 1, FF_ptr)
               if (bool(f.get(50))) {
                 // CALL PerturbFlowField(Vars % u(i), p_AD % FlowField, 1, FF_ptr)
                 f.service(51);
               }
               // StartNode = 1
               f.set(4, v(std::int64_t(1)));
               // CALL ad_calcwind_rotor(t, u_perturb, ff_ptr, p, p_ad, m_ad, rotinflow_perturb, startnode, errstat2, errmsg2)
               f.service(52);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL AD_CalcWind_GS(t, u_perturb, FF_ptr, p_AD % GS, p_AD, m_AD, GSInflow_perturb, StartNode, ErrStat2, ErrMsg2); IF (failed()) RETURN
               f.service(107);
               if (bool(f.get(22))) {
                 return;
               }
               // CALL setinputs(t, p, p_ad, u_perturb, rotinflow_perturb, gsinflow_perturb, m, indx, errstat2, errmsg2)
               f.service(53);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL updatephi(m % bemt_u(indx), p % bemt, m % z_lin % bemt % phi, p_ad % afi, m % bemt, m % otherstate_jac % bemt % validphi, errstat2, errmsg2)
               f.service(54);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL rotcalcoutput(t, u_perturb, rotinflow_perturb, gsinflow_perturb, p, p_ad, m % x_init, xd, m % z_lin, m % otherstate_jac, y_lin, m, m_ad, irotor, errstat2, errmsg2)
               f.service(55);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               if (bool(compare(f.get(33), f.get(34), Relation::eq))) {
                 // CALL setinputsforfvw(p_ad, m_ad % u_perturb, 1, m_ad, errstat2, errmsg2)
                 f.service(56);
                 // IF (failed()) RETURN
                 if (bool(f.get(22))) {
                   // RETURN
                   return;
                 }
                 // CALL fvw_calcoutput(t, m_ad % fvw_u(1), p_ad % fvw, x_ad % fvw, xd_ad % fvw, z_ad % fvw, otherstate_ad % fvw, m_ad % fvw_y, m_ad % fvw, errstat2, errmsg2)
                 f.service(57);
                 // IF (failed()) RETURN
                 if (bool(f.get(22))) {
                   // RETURN
                   return;
                 }
                 // CALL setoutputsfromfvw(t, m_ad % u_perturb, p_ad, otherstate_ad, x_ad, xd_ad, m_ad, m_ad % y_lin, errstat2, errmsg2)
                 f.service(58);
                 // IF (failed()) RETURN
                 if (bool(f.get(22))) {
                   // RETURN
                   return;
                 }
               }
               // CALL AD_VarsPackOutput(Vars, y_lin, m % Jac % y_pos)
               f.service(59);
               // CALL ad_copyrotconstraintstatetype(z, m % z_lin, mesh_updatecopy, errstat2, errmsg2)
               f.service(60);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL ad_copyrototherstatetype(m % otherstate_init, m % otherstate_jac, mesh_updatecopy, errstat2, errmsg2)
               f.service(61);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL MV_Perturb(Vars % u(i), j, - 1, m % Jac % u, m % Jac % u_perturb)
               f.service(62);
               // CALL AD_VarsUnpackInput(Vars, m % Jac % u_perturb, u_perturb)
               f.service(63);
               // IF (ASSOCIATED(FF_ptr, FF_perturb)) CALL PerturbFlowField(Vars % u(i), p_AD % FlowField, - 1, FF_ptr)
               if (bool(f.get(50))) {
                 // CALL PerturbFlowField(Vars % u(i), p_AD % FlowField, - 1, FF_ptr)
                 f.service(64);
               }
               // StartNode = 1
               f.set(4, v(std::int64_t(1)));
               // CALL ad_calcwind_rotor(t, u_perturb, ff_ptr, p, p_ad, m_ad, rotinflow_perturb, startnode, errstat2, errmsg2)
               f.service(65);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL AD_CalcWind_GS(t, u_perturb, FF_ptr, p_AD % GS, p_AD, m_AD, GSInflow_perturb, StartNode, ErrStat2, ErrMsg2); IF (failed()) RETURN
               f.service(107);
               if (bool(f.get(22))) {
                 return;
               }
               // CALL setinputs(t, p, p_ad, u_perturb, rotinflow_perturb, gsinflow_perturb, m, indx, errstat2, errmsg2)
               f.service(66);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL updatephi(m % bemt_u(indx), p % bemt, m % z_lin % bemt % phi, p_ad % afi, m % bemt, m % otherstate_jac % bemt % validphi, errstat2, errmsg2)
               f.service(67);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL rotcalcoutput(t, u_perturb, rotinflow_perturb, gsinflow_perturb, p, p_ad, m % x_init, xd, m % z_lin, m % otherstate_jac, y_lin, m, m_ad, irotor, errstat2, errmsg2)
               f.service(68);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               if (bool(compare(f.get(33), f.get(34), Relation::eq))) {
                 // CALL setinputsforfvw(p_ad, m_ad % u_perturb, 1, m_ad, errstat2, errmsg2)
                 f.service(69);
                 // IF (failed()) RETURN
                 if (bool(f.get(22))) {
                   // RETURN
                   return;
                 }
                 // CALL fvw_calcoutput(t, m_ad % fvw_u(1), p_ad % fvw, x_ad % fvw, xd_ad % fvw, z_ad % fvw, otherstate_ad % fvw, m_ad % fvw_y, m_ad % fvw, errstat2, errmsg2)
                 f.service(70);
                 // IF (failed()) RETURN
                 if (bool(f.get(22))) {
                   // RETURN
                   return;
                 }
                 // CALL setoutputsfromfvw(t, m_ad % u_perturb, p_ad, otherstate_ad, x_ad, xd_ad, m_ad, m_ad % y_lin, errstat2, errmsg2)
                 f.service(71);
                 // IF (failed()) RETURN
                 if (bool(f.get(22))) {
                   // RETURN
                   return;
                 }
               }
               // CALL AD_VarsPackOutput(Vars, y_lin, m % Jac % y_neg)
               f.service(72);
               // col = Vars % u(i) % iLoc(1) + j - 1
               f.set(75, ((f.get(73) + f.get(74)) - v(std::int64_t(1))));
               // CALL MV_ComputeCentralDiff(Vars % y, Vars % u(i) % Perturb, m % Jac % y_pos, m % Jac % y_neg, dYdu(:, col))
               f.service(76);
               loop_4_continue:;
             }
             loop_4_exit:;
           }
           loop_3_continue:;
         }
         loop_3_exit:;
       }
     }
     if (bool(v(bool(f.get(77)) && bool((compare(f.get(78), v(std::int64_t(0)), Relation::gt)))))) {
       if (bool(unary(f.get(79), "not"))) {
         // CALL allocary(dxdu, m % jac % nx, m % jac % nu, 'dXdu', errstat2, errmsg2)
         f.service(80);
         // IF (failed()) RETURN
         if (bool(f.get(22))) {
           // RETURN
           return;
         }
       }
       if (bool(compare(f.get(33), f.get(34), Relation::eq))) {
         // CALL SetErrStat(ErrID_Fatal, "dXdu linearization is not supported for FVW model", ErrStat, ErrMsg, RoutineName)
         f.service(81);
         // RETURN
         return;
       }
       {
         const auto loop_5_end = f.get(8).integer();
         const auto loop_5_step = std::int64_t(1);
         for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
           f.set(9, v(loop_5_i));
           if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
           {
             const auto loop_6_end = f.get(44).integer();
             const auto loop_6_step = std::int64_t(1);
             for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
               f.set(45, v(loop_6_i));
               if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
               // CALL MV_Perturb(Vars % u(i), j, 1, m % Jac % u, m % Jac % u_perturb)
               f.service(82);
               // CALL AD_VarsUnpackInput(Vars, m % Jac % u_perturb, u_perturb)
               f.service(83);
               // IF (ASSOCIATED(FF_ptr, FF_perturb)) CALL PerturbFlowField(Vars % u(i), p_AD % FlowField, 1, FF_ptr)
               if (bool(f.get(50))) {
                 // CALL PerturbFlowField(Vars % u(i), p_AD % FlowField, 1, FF_ptr)
                 f.service(84);
               }
               // StartNode = 1
               f.set(4, v(std::int64_t(1)));
               // CALL ad_calcwind_rotor(t, u_perturb, ff_ptr, p, p_ad, m_ad, rotinflow_perturb, startnode, errstat2, errmsg2)
               f.service(85);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL AD_CalcWind_GS(t, u_perturb, FF_ptr, p_AD % GS, p_AD, m_AD, GSInflow_perturb, StartNode, ErrStat2, ErrMsg2); IF (failed()) RETURN
               f.service(107);
               if (bool(f.get(22))) {
                 return;
               }
               // CALL rotcalccontstatederiv(t, u_perturb, rotinflow_perturb, gsinflow_perturb, p, p_ad, m % x_init, xd, z, m % otherstate_init, m, m % dxdt_lin, errstat2, errmsg2)
               f.service(86);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL AD_VarsPackContState(Vars, m % dxdt_lin, m % Jac % x_pos)
               f.service(87);
               // CALL MV_Perturb(Vars % u(i), j, - 1, m % Jac % u, m % Jac % u_perturb)
               f.service(88);
               // CALL AD_VarsUnpackInput(Vars, m % Jac % u_perturb, u_perturb)
               f.service(89);
               // IF (ASSOCIATED(FF_ptr, FF_perturb)) CALL PerturbFlowField(Vars % u(i), p_AD % FlowField, - 1, FF_ptr)
               if (bool(f.get(50))) {
                 // CALL PerturbFlowField(Vars % u(i), p_AD % FlowField, - 1, FF_ptr)
                 f.service(90);
               }
               // StartNode = 1
               f.set(4, v(std::int64_t(1)));
               // CALL ad_calcwind_rotor(t, u_perturb, ff_ptr, p, p_ad, m_ad, rotinflow_perturb, startnode, errstat2, errmsg2)
               f.service(91);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL AD_CalcWind_GS(t, u_perturb, FF_ptr, p_AD % GS, p_AD, m_AD, GSInflow_perturb, StartNode, ErrStat2, ErrMsg2); IF (failed()) RETURN
               f.service(107);
               if (bool(f.get(22))) {
                 return;
               }
               // CALL rotcalccontstatederiv(t, u_perturb, rotinflow_perturb, gsinflow_perturb, p, p_ad, m % x_init, xd, z, m % otherstate_init, m, m % dxdt_lin, errstat2, errmsg2)
               f.service(92);
               // IF (failed()) RETURN
               if (bool(f.get(22))) {
                 // RETURN
                 return;
               }
               // CALL AD_VarsPackContState(Vars, m % dxdt_lin, m % Jac % x_neg)
               f.service(93);
               // col = Vars % u(i) % iLoc(1) + j - 1
               f.set(75, ((f.get(73) + f.get(74)) - v(std::int64_t(1))));
               // dXdu(:, col) = (m % Jac % x_pos - m % Jac % x_neg) / (2.0_R8Ki * Vars % u(i) % Perturb)
               f.set(97, (((f.get(94) - f.get(95))) / ((v(2.0) * f.get(96)))));
               loop_6_continue:;
             }
             loop_6_exit:;
           }
           loop_5_continue:;
         }
         loop_5_exit:;
       }
     }
     if (bool(f.get(98))) {
       // IF (ALLOCATED(dXddu)) DEALLOCATE(dXddu)
       if (bool(f.get(99))) {
         // DEALLOCATE(dXddu)
         f.service(100);
       }
     }
     if (bool(f.get(101))) {
       // IF (ALLOCATED(dZdu)) DEALLOCATE(dZdu)
       if (bool(f.get(102))) {
         // DEALLOCATE(dZdu)
         f.service(103);
       }
     }
     // CALL cleanup
     f.service(104);
   }
}
void AeroDyn_AD_JacobianPInput_PerturbFlowField(Frame& f) {
   // PerturbFF % Uniform % VelH = BaseFF % Uniform % VelH
   f.set(2, f.get(1));
   // PerturbFF % Uniform % ShrV = BaseFF % Uniform % ShrV
   f.set(4, f.get(3));
   // PerturbFF % PropagationDir = BaseFF % PropagationDir
   f.set(6, f.get(5));
   // PerturbFF % RotToWind = BaseFF % RotToWind
   f.set(14, f.get(13));
   // PerturbFF % RotFromWind = BaseFF % RotFromWind
   f.set(16, f.get(15));
   // PerturbFF % RotateWindBox = BaseFF % RotateWindBox
   f.set(18, f.get(17));
   { const auto select_1 = f.get(7);
     if (bool(binary(select_1, f.get(8), "=="))) {
       // PerturbFF % Uniform % VelH = BaseFF % Uniform % VelH + Var % Perturb * PerturbSign
       f.set(2, (f.get(1) + (f.get(9) * f.get(10))));
     } else if (bool(binary(select_1, f.get(11), "=="))) {
       // PerturbFF % Uniform % ShrV = BaseFF % Uniform % ShrV + Var % Perturb * PerturbSign
       f.set(4, (f.get(3) + (f.get(9) * f.get(10))));
     } else if (bool(binary(select_1, f.get(12), "=="))) {
       // PerturbFF % PropagationDir = BaseFF % PropagationDir + Var % Perturb * PerturbSign
       f.set(6, (f.get(5) + (f.get(9) * f.get(10))));
       // PerturbFF % RotToWind(1, :) = [cos(-VFlowAngle)*cos(-PropagationDir), cos(-VFlowAngle)*sin(-PropagationDir), -sin(-VFlowAngle)]  (row evaluated by Fortran)
       f.set(20, f.get(19));
       // PerturbFF % RotToWind(2, :) = [-sin(-PropagationDir), cos(-PropagationDir), 0.0_ReKi]
       f.set(22, f.get(21));
       // PerturbFF % RotToWind(3, :) = [sin(-VFlowAngle)*cos(-PropagationDir), sin(-VFlowAngle)*sin(-PropagationDir), cos(-VFlowAngle)]
       f.set(24, f.get(23));
       // PerturbFF % RotFromWind = TRANSPOSE(PerturbFF % RotToWind)
       f.set(16, intrinsic("transpose", {f.get(25)}));
       // PerturbFF % RotateWindBox = .TRUE.
       f.set(18, v(true));
     }
   }
}
void AeroDyn_AD_JacobianPInput_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
   // IF (Failed) CALL cleanup
   if (bool(f.get(5))) {
     // CALL cleanup
     f.service(6);
   }
}
void AeroDyn_AD_JacobianPInput_cleanup(Frame& f) {
   // CALL AD_DestroyRotInflowType(RotInflow_perturb, ErrStat2, ErrMsg2)
   f.service(2);
   // CALL AD_DestroyElemInflowType(GSInflow_perturb, ErrStat2, ErrMsg2)
   f.service(3);
   // m_AD % rotors(iRotor) % BEMT % UseFrozenWake = .FALSE.
   f.set(1, v(false));
}
void AeroDyn_AD_JacobianPContState(Frame& f) {
   // StartNode = 1
   f.set(1, v(std::int64_t(1)));
   // CALL AD_CalcWind_Rotor(t, u % rotors(iRotor), p % FlowField, p % rotors(iRotor), p, m, m % Inflow(1) % RotInflow(iRotor), StartNode, ErrStat, ErrMsg)
   f.service(2);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(3), f.get(4), Relation::ge))) {
     // RETURN
     return;
   }
   // CALL AD_CalcWind_GS(t, u % rotors(1), p % FlowField, p % GS, p, m, m % Inflow(1) % GSInflow, StartNode, ErrStat, ErrMsg)
   f.service(6);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(3), f.get(4), Relation::ge))) {
     return;
   }
   // CALL RotJacobianPContState(Vars, iRotor, t, u % rotors(iRotor), m % Inflow(1) % RotInflow(iRotor), m % Inflow(1) % GSInflow, p % rotors(iRotor), p, x % rotors(iRotor), xd % rotors(iRotor), z % rotors(iRotor), OtherState % rotors(iRotor), y % rotors(iRotor), m % rotors(iRotor), m, ErrStat, ErrMsg, dYdx, dXdx, dXddx, dZdx)
   f.service(5);
}
void AeroDyn_RotJacobianPContState(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ''
   f.set(3, text(""));
   if (bool(compare(f.get(4), f.get(5), Relation::eq))) {
     // CALL setinputs(t, p, p_ad, u, rotinflow, gsinflow, m, indx, errstat2, errmsg2)
     f.service(6);
     // IF (failed()) RETURN
     if (bool(f.get(7))) {
       // RETURN
       return;
     }
     // CALL computeFrozenWake(m % BEMT_u(indx), p % BEMT, m % BEMT_y, m % BEMT)
     f.service(8);
     // m % BEMT % UseFrozenWake = .TRUE.
     f.set(9, v(true));
   }
   // CALL ad_copyrotcontinuousstatetype(x, m % x_init, mesh_updatecopy, errstat2, errmsg2)
   f.service(10);
   // IF (failed()) RETURN
   if (bool(f.get(7))) {
     // RETURN
     return;
   }
   // CALL ad_copyrototherstatetype(otherstate, m % otherstate_init, mesh_updatecopy, errstat2, errmsg2)
   f.service(11);
   // IF (failed()) RETURN
   if (bool(f.get(7))) {
     // RETURN
     return;
   }
   if (bool(unary(f.get(12), "not"))) {
     // CALL setinputs(t, p, p_ad, u, rotinflow, gsinflow, m, indx, errstat2, errmsg2)
     f.service(13);
     // IF (failed()) RETURN
     if (bool(f.get(7))) {
       // RETURN
       return;
     }
     // CALL bemt_initstates(t, m % bemt_u(indx), p % bemt, m % x_init % bemt, xd % bemt, z % bemt, m % otherstate_init % bemt, m % bemt, p_ad % afi, errstat2, errmsg2)
     f.service(14);
     // IF (failed()) RETURN
     if (bool(f.get(7))) {
       // RETURN
       return;
     }
   }
   // CALL ad_copyrotcontinuousstatetype(m % x_init, m % x_perturb, mesh_updatecopy, errstat2, errmsg2)
   f.service(15);
   // IF (failed()) RETURN
   if (bool(f.get(7))) {
     // RETURN
     return;
   }
   // CALL AD_VarsPackContState(Vars, m % x_init, m % Jac % x)
   f.service(16);
   if (bool(f.get(17))) {
     if (bool(unary(f.get(18), "not"))) {
       // CALL allocary(dydx, m % jac % ny, m % jac % nx, 'dYdx', errstat2, errmsg2)
       f.service(19);
       // IF (failed()) RETURN
       if (bool(f.get(7))) {
         // RETURN
         return;
       }
     }
     {
       const auto loop_1_end = f.get(20).integer();
       const auto loop_1_step = std::int64_t(1);
       for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
         f.set(21, v(loop_1_i));
         if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
         {
           const auto loop_2_end = f.get(22).integer();
           const auto loop_2_step = std::int64_t(1);
           for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
             f.set(23, v(loop_2_i));
             if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
             // CALL MV_Perturb(Vars % x(i), j, 1, m % Jac % x, m % Jac % x_perturb)
             f.service(24);
             // CALL AD_VarsUnpackContState(Vars, m % Jac % x_perturb, m % x_perturb)
             f.service(25);
             // CALL rotcalcoutput(t, u, rotinflow, gsinflow, p, p_ad, m % x_perturb, xd, z, m % otherstate_init, m % y_lin, m, m_ad, irotor, errstat2, errmsg2)
             f.service(26);
             // IF (failed()) RETURN
             if (bool(f.get(7))) {
               // RETURN
               return;
             }
             // CALL AD_VarsPackOutput(Vars, m % y_lin, m % Jac % y_pos)
             f.service(27);
             // CALL MV_Perturb(Vars % x(i), j, - 1, m % Jac % x, m % Jac % x_perturb)
             f.service(28);
             // CALL AD_VarsUnpackContState(Vars, m % Jac % x_perturb, m % x_perturb)
             f.service(29);
             // CALL rotcalcoutput(t, u, rotinflow, gsinflow, p, p_ad, m % x_perturb, xd, z, m % otherstate_init, m % y_lin, m, m_ad, irotor, errstat2, errmsg2)
             f.service(30);
             // IF (failed()) RETURN
             if (bool(f.get(7))) {
               // RETURN
               return;
             }
             // CALL AD_VarsPackOutput(Vars, m % y_lin, m % Jac % y_neg)
             f.service(31);
             // col = Vars % x(i) % iLoc(1) + j - 1
             f.set(34, ((f.get(32) + f.get(33)) - v(std::int64_t(1))));
             // CALL MV_ComputeCentralDiff(Vars % y, Vars % x(i) % Perturb, m % Jac % y_pos, m % Jac % y_neg, dYdx(:, col))
             f.service(35);
             loop_2_continue:;
           }
           loop_2_exit:;
         }
         loop_1_continue:;
       }
       loop_1_exit:;
     }
   }
   if (bool(f.get(36))) {
     if (bool(unary(f.get(37), "not"))) {
       // CALL allocary(dxdx, m % jac % nx, m % jac % nx, 'dXdx', errstat2, errmsg2)
       f.service(38);
       // IF (failed()) RETURN
       if (bool(f.get(7))) {
         // RETURN
         return;
       }
     }
     {
       const auto loop_3_end = f.get(20).integer();
       const auto loop_3_step = std::int64_t(1);
       for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
         f.set(21, v(loop_3_i));
         if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
         {
           const auto loop_4_end = f.get(22).integer();
           const auto loop_4_step = std::int64_t(1);
           for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
             f.set(23, v(loop_4_i));
             if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
             // CALL MV_Perturb(Vars % x(i), j, 1, m % Jac % x, m % Jac % x_perturb)
             f.service(39);
             // CALL AD_VarsUnpackContState(Vars, m % Jac % x_perturb, m % x_perturb)
             f.service(40);
             // CALL rotcalccontstatederiv(t, u, rotinflow, gsinflow, p, p_ad, m % x_perturb, xd, z, m % otherstate_init, m, m % dxdt_lin, errstat2, errmsg2)
             f.service(41);
             // IF (failed()) RETURN
             if (bool(f.get(7))) {
               // RETURN
               return;
             }
             // CALL AD_VarsPackContState(Vars, m % dxdt_lin, m % Jac % x_pos)
             f.service(42);
             // CALL MV_Perturb(Vars % x(i), j, - 1, m % Jac % x, m % Jac % x_perturb)
             f.service(43);
             // CALL AD_VarsUnpackContState(Vars, m % Jac % x_perturb, m % x_perturb)
             f.service(44);
             // CALL rotcalccontstatederiv(t, u, rotinflow, gsinflow, p, p_ad, m % x_perturb, xd, z, m % otherstate_init, m, m % dxdt_lin, errstat2, errmsg2)
             f.service(45);
             // IF (failed()) RETURN
             if (bool(f.get(7))) {
               // RETURN
               return;
             }
             // CALL AD_VarsPackContState(Vars, m % dxdt_lin, m % Jac % x_neg)
             f.service(46);
             // col = Vars % x(i) % iLoc(1) + j - 1
             f.set(34, ((f.get(32) + f.get(33)) - v(std::int64_t(1))));
             // dXdx(:, col) = (m % Jac % x_pos - m % Jac % x_neg) / (2.0_R8Ki * Vars % x(i) % Perturb)
             f.set(50, (((f.get(47) - f.get(48))) / ((v(2.0) * f.get(49)))));
             loop_4_continue:;
           }
           loop_4_exit:;
         }
         loop_3_continue:;
       }
       loop_3_exit:;
     }
   }
   if (bool(f.get(51))) {
   }
   if (bool(f.get(52))) {
   }
   // CALL cleanup
   f.service(53);
}
void AeroDyn_RotJacobianPContState_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
   // IF (Failed) CALL cleanup
   if (bool(f.get(5))) {
     // CALL cleanup
     f.service(6);
   }
}
void AeroDyn_RotJacobianPContState_cleanup(Frame& f) {
   // m % BEMT % UseFrozenWake = .FALSE.
   f.set(1, v(false));
}
void AeroDyn_AD_JacobianPDiscState(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ''
   f.set(3, text(""));
}
void AeroDyn_AD_JacobianPConstrState(Frame& f) {
   if (bool(compare(f.get(1), v(std::int64_t(1)), Relation::gt))) {
     // errStat = ErrID_Fatal
     f.set(3, f.get(2));
     // errMsg = 'Linearization with more than one rotor not supported'
     f.set(4, text("Linearization with more than one rotor not supported"));
     // RETURN
     return;
   }
   // StartNode = 1
   f.set(5, v(std::int64_t(1)));
   // CALL AD_CalcWind_Rotor(t, u % rotors(iR), p % FlowField, p % rotors(iR), p, m, m % Inflow(1) % RotInflow(iR), StartNode, ErrStat, ErrMsg)
   f.service(6);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(7), f.get(8), Relation::ge))) {
     // RETURN
     return;
   }
   // CALL AD_CalcWind_GS(t, u % rotors(1), p % FlowField, p % GS, p, m, m % Inflow(1) % GSInflow, StartNode, ErrStat, ErrMsg)
   f.service(10);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(7), f.get(8), Relation::ge))) {
     return;
   }
   // CALL RotJacobianPConstrState(t, u % rotors(iR), m % Inflow(1) % RotInflow(iR), m % Inflow(1) % GSInflow, p % rotors(iR), p, x % rotors(iR), xd % rotors(iR), z % rotors(iR), OtherState % rotors(iR), y % rotors(iR), m % rotors(iR), m, iR, errStat, errMsg, dYdz, dXdz, dXddz, dZdz)
   f.service(9);
}
void AeroDyn_RotJacobianPConstrState(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ''
   f.set(3, text(""));
   // CALL setinputs(t, p, p_ad, u, rotinflow, gsinflow, m, indx, errstat2, errmsg2)
   f.service(4);
   // IF (failed()) RETURN
   if (bool(f.get(5))) {
     // RETURN
     return;
   }
   // CALL bemt_copyinput(m % bemt_u(indx), m % bemt_u(op_indx), mesh_updatecopy, errstat2, errmsg2)
   f.service(6);
   // IF (failed()) RETURN
   if (bool(f.get(5))) {
     // RETURN
     return;
   }
   if (bool(compare(f.get(7), f.get(8), Relation::eq))) {
     // CALL computeFrozenWake(m % BEMT_u(op_indx), p % BEMT, m % BEMT_y, m % BEMT)
     f.service(9);
     // m % BEMT % UseFrozenWake = .TRUE.
     f.set(10, v(true));
   }
   // CALL ad_copyrotconstraintstatetype(z, z_perturb, mesh_newcopy, errstat2, errmsg2)
   f.service(11);
   // IF (failed()) RETURN
   if (bool(f.get(5))) {
     // RETURN
     return;
   }
   if (bool(f.get(12))) {
     if (bool(unary(f.get(13), "not"))) {
       // CALL allocary(dydz, p % jac_ny, SIZE(z % bemt % phi), 'dYdz', errstat2, errmsg2)
       f.service(14);
       // IF (failed()) RETURN
       if (bool(f.get(5))) {
         // RETURN
         return;
       }
     }
     // CALL ad_copyrotoutputtype(y, y_p, mesh_newcopy, errstat2, errmsg2)
     f.service(15);
     // IF (failed()) RETURN
     if (bool(f.get(5))) {
       // RETURN
       return;
     }
     // CALL ad_copyrotoutputtype(y, y_m, mesh_newcopy, errstat2, errmsg2)
     f.service(16);
     // IF (failed()) RETURN
     if (bool(f.get(5))) {
       // RETURN
       return;
     }
     {
       const auto loop_1_end = f.get(17).integer();
       const auto loop_1_step = std::int64_t(1);
       for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
         f.set(18, v(loop_1_i));
         if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
         {
           const auto loop_2_end = f.get(19).integer();
           const auto loop_2_step = std::int64_t(1);
           for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
             f.set(20, v(loop_2_i));
             if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
             // i = (k - 1) * p % NumBlNds + j
             f.set(23, ((((f.get(21) - v(std::int64_t(1)))) * f.get(19)) + f.get(22)));
             if (bool(f.get(24))) {
               // dYdz(:, i) = 0.0_ReKi
               f.set(25, v(0.0));
             } else {
               // CALL Get_phi_perturbations(p % BEMT, m % BEMT, z % BEMT % phi(j, k), delta_p, delta_m)
               f.service(26);
               // z_perturb % BEMT % phi(j, k) = z % BEMT % phi(j, k) + delta_p
               f.set(29, (f.get(27) + f.get(28)));
               // CALL rotcalcoutput(t, u, rotinflow, gsinflow, p, p_ad, x, xd, z_perturb, otherstate, y_p, m, m_ad, irot, errstat2, errmsg2)
               f.service(30);
               // IF (failed()) RETURN
               if (bool(f.get(5))) {
                 // RETURN
                 return;
               }
               // z_perturb % BEMT % phi(j, k) = z % BEMT % phi(j, k) - delta_m
               f.set(29, (f.get(27) - f.get(31)));
               // CALL rotcalcoutput(t, u, rotinflow, gsinflow, p, p_ad, x, xd, z_perturb, otherstate, y_m, m, m_ad, irot, errstat2, errmsg2)
               f.service(32);
               // IF (failed()) RETURN
               if (bool(f.get(5))) {
                 // RETURN
                 return;
               }
               // CALL Compute_dY(p, p_AD, y_p, y_m, delta_p, delta_m, dYdz(:, i))
               f.service(33);
               // z_perturb % BEMT % phi(j, k) = z % BEMT % phi(j, k)
               f.set(29, f.get(27));
             }
             loop_2_continue:;
           }
           loop_2_exit:;
         }
         loop_1_continue:;
       }
       loop_1_exit:;
     }
   }
   if (bool(f.get(34))) {
     // IF (ALLOCATED(dXdz)) DEALLOCATE(dXdz)
     if (bool(f.get(35))) {
       // DEALLOCATE(dXdz)
       f.service(36);
     }
   }
   if (bool(f.get(37))) {
     // IF (ALLOCATED(dXddz)) DEALLOCATE(dXddz)
     if (bool(f.get(38))) {
       // DEALLOCATE(dXddz)
       f.service(39);
     }
   }
   if (bool(f.get(40))) {
     // CALL checklinearizationinput(p % bemt, m % bemt_u(op_indx), z % bemt, m % bemt, otherstate % bemt, errstat2, errmsg2)
     f.service(41);
     // IF (failed()) RETURN
     if (bool(f.get(5))) {
       // RETURN
       return;
     }
     if (bool(unary(f.get(42), "not"))) {
       // CALL allocary(dzdz, SIZE(z % bemt % phi), SIZE(z % bemt % phi), 'dZdz', errstat2, errmsg2)
       f.service(43);
       // IF (failed()) RETURN
       if (bool(f.get(5))) {
         // RETURN
         return;
       }
     }
     // CALL ad_copyrotconstraintstatetype(z, z_perturb, mesh_updatecopy, errstat2, errmsg2)
     f.service(44);
     // IF (failed()) RETURN
     if (bool(f.get(5))) {
       // RETURN
       return;
     }
     {
       const auto loop_3_end = f.get(17).integer();
       const auto loop_3_step = std::int64_t(1);
       for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
         f.set(18, v(loop_3_i));
         if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
         {
           const auto loop_4_end = f.get(19).integer();
           const auto loop_4_step = std::int64_t(1);
           for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
             f.set(20, v(loop_4_i));
             if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
             // i = (k - 1) * p % NumBlNds + j
             f.set(23, ((((f.get(21) - v(std::int64_t(1)))) * f.get(19)) + f.get(22)));
             if (bool(f.get(24))) {
               // dZdz(:, i) = 0.0_ReKi
               f.set(45, v(0.0));
               // dZdz(i, i) = 1.0_ReKi
               f.set(46, v(1.0));
             } else {
               // CALL Get_phi_perturbations(p % BEMT, m % BEMT, z % BEMT % phi(j, k), delta_p, delta_m)
               f.service(47);
               // z_perturb % BEMT % phi(j, k) = z % BEMT % phi(j, k) + delta_p
               f.set(29, (f.get(27) + f.get(28)));
               // CALL rotcalcconstrstateresidual(t, u, rotinflow, gsinflow, p, p_ad, x, xd, z_perturb, otherstate, m, z_p, errstat2, errmsg2)
               f.service(48);
               // IF (failed()) RETURN
               if (bool(f.get(5))) {
                 // RETURN
                 return;
               }
               // z_perturb % BEMT % phi(j, k) = z % BEMT % phi(j, k) - delta_m
               f.set(29, (f.get(27) - f.get(31)));
               // CALL rotcalcconstrstateresidual(t, u, rotinflow, gsinflow, p, p_ad, x, xd, z_perturb, otherstate, m, z_m, errstat2, errmsg2)
               f.service(49);
               // IF (failed()) RETURN
               if (bool(f.get(5))) {
                 // RETURN
                 return;
               }
               {
                 const auto loop_5_end = f.get(17).integer();
                 const auto loop_5_step = std::int64_t(1);
                 for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
                   f.set(50, v(loop_5_i));
                   if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
                   {
                     const auto loop_6_end = f.get(19).integer();
                     const auto loop_6_step = std::int64_t(1);
                     for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
                       f.set(51, v(loop_6_i));
                       if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
                       // n = (k2 - 1) * p % NumBlNds + j2
                       f.set(54, ((((f.get(52) - v(std::int64_t(1)))) * f.get(19)) + f.get(53)));
                       // dZdz(n, i) = z_p % BEMT % Phi(j2, k2) - z_m % BEMT % Phi(j2, k2)
                       f.set(57, (f.get(55) - f.get(56)));
                       loop_6_continue:;
                     }
                     loop_6_exit:;
                   }
                   loop_5_continue:;
                 }
                 loop_5_exit:;
               }
               // dZdz(:, i) = dZdz(:, i) / (delta_p + delta_m)
               f.set(45, (f.get(58) / ((f.get(28) + f.get(31)))));
               // z_perturb % BEMT % phi(j, k) = z % BEMT % phi(j, k)
               f.set(29, f.get(27));
             }
             loop_4_continue:;
           }
           loop_4_exit:;
         }
         loop_3_continue:;
       }
       loop_3_exit:;
     }
   }
   // CALL cleanup
   f.service(59);
}
void AeroDyn_RotJacobianPConstrState_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
   // IF (Failed) CALL Cleanup
   if (bool(f.get(5))) {
     // CALL Cleanup
     f.service(6);
   }
}
void AeroDyn_RotJacobianPConstrState_cleanup(Frame& f) {
   // m % BEMT % UseFrozenWake = .FALSE.
   f.set(1, v(false));
   // CALL AD_DestroyRotOutputType(y_p, ErrStat2, ErrMsg2)
   f.service(2);
   // CALL AD_DestroyRotOutputType(y_m, ErrStat2, ErrMsg2)
   f.service(3);
   // CALL AD_DestroyRotConstraintStateType(z_p, ErrStat2, ErrMsg2)
   f.service(4);
   // CALL AD_DestroyRotConstraintStateType(z_m, ErrStat2, ErrMsg2)
   f.service(5);
   // CALL AD_DestroyRotConstraintStateType(z_perturb, ErrStat2, ErrMsg2)
   f.service(6);
}
void AeroDyn_AD_VarsPackExtInput(Frame& f) {
   // first = .TRUE.
   f.set(1, v(true));
   {
     const auto loop_1_end = f.get(2).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(3, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       {
         { const auto select_2 = f.get(4);
           if (bool(binary(select_2, f.get(5), "=="))) {
             // CALL CalcExtOP
             f.service(6);
             // ValAry(Var % iLoc(1)) = op % VelH
             f.set(8, f.get(7));
           } else if (bool(binary(select_2, f.get(9), "=="))) {
             // CALL CalcExtOP
             f.service(10);
             // ValAry(Var % iLoc(1)) = op % ShrV
             f.set(8, f.get(11));
           } else if (bool(binary(select_2, f.get(12), "=="))) {
             // CALL CalcExtOP
             f.service(13);
             // ValAry(Var % iLoc(1)) = op % AngleH + p % FlowField % PropagationDir
             f.set(8, (f.get(14) + f.get(15)));
           }
         }
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
}
void AeroDyn_AD_VarsPackExtInput_CalcExtOP(Frame& f) {
   // IF (.NOT. first) RETURN
   if (bool(unary(f.get(1), "not"))) {
     // RETURN
     return;
   }
   // first = .FALSE.
   f.set(2, v(false));
   if (bool(compare(f.get(3), f.get(4), Relation::eq))) {
     if (bool(f.get(5))) {
       // op = UniformField_InterpCubic(p % FlowField % Uniform, t)
       f.service(6);
     } else {
       // op = UniformField_InterpLinear(p % FlowField % Uniform, t)
       f.service(7);
     }
   } else {
     // op % VelH = 0.0_ReKi
     f.set(8, v(0.0));
     // op % ShrV = 0.0_ReKi
     f.set(9, v(0.0));
     // op % AngleH = 0.0_ReKi
     f.set(10, v(0.0));
   }
}
void AeroDyn_Compute_dY(Frame& f) {
   // indx_first = 1
   f.set(1, v(std::int64_t(1)));
   if (bool(unary(f.get(2), "not"))) {
     // CALL PackLoadMesh_dY(y_p % NacelleLoad, y_m % NacelleLoad, dY, indx_first)
     f.service(3);
     // CALL PackLoadMesh_dY(y_p % HubLoad, y_m % HubLoad, dY, indx_first)
     f.service(4);
     // CALL PackLoadMesh_dY(y_p % TFinLoad, y_m % TFinLoad, dY, indx_first)
     f.service(5);
     // CALL PackLoadMesh_dY(y_p % TowerLoad, y_m % TowerLoad, dY, indx_first)
     f.service(6);
   }
   {
     const auto loop_1_end = f.get(7).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(8, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // CALL PackLoadMesh_dY(y_p % BladeLoad(k), y_m % BladeLoad(k), dY, indx_first)
       f.service(9);
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   if (bool(unary(f.get(2), "not"))) {
     {
       const auto loop_2_end = (f.get(10) + f.get(11)).integer();
       const auto loop_2_step = std::int64_t(1);
       for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
         f.set(8, v(loop_2_i));
         if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
         // dY(k + indx_first - 1) = y_p % WriteOutput(k) - y_m % WriteOutput(k)
         f.set(14, (f.get(12) - f.get(13)));
         loop_2_continue:;
       }
       loop_2_exit:;
     }
   }
   // dY = dY / (delta_p + delta_m)
   f.set(18, (f.get(15) / ((f.get(16) + f.get(17)))));
}
void AeroDyn_Compute_dX(Frame& f) {
   // indx_first = 1
   f.set(1, v(std::int64_t(1)));
   if (bool(compare(f.get(2), v(std::int64_t(0)), Relation::gt))) {
     {
       const auto loop_1_end = f.get(3).integer();
       const auto loop_1_step = std::int64_t(1);
       for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
         f.set(4, v(loop_1_i));
         if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
         {
           const auto loop_2_end = f.get(5).integer();
           const auto loop_2_step = std::int64_t(1);
           for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
             f.set(6, v(loop_2_i));
             if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
             // dX(indx_first : indx_first + 1) = x_p % BEMT % DBEMT % element(i, j) % vind - x_m % BEMT % DBEMT % element(i, j) % vind
             f.set(9, (f.get(7) - f.get(8)));
             // indx_first = indx_first + SIZE(x_p % BEMT % DBEMT % element(i, j) % vind)
             f.set(1, (f.get(10) + f.get(11)));
             loop_2_continue:;
           }
           loop_2_exit:;
         }
         loop_1_continue:;
       }
       loop_1_exit:;
     }
     {
       const auto loop_3_end = f.get(3).integer();
       const auto loop_3_step = std::int64_t(1);
       for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
         f.set(4, v(loop_3_i));
         if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
         {
           const auto loop_4_end = f.get(5).integer();
           const auto loop_4_step = std::int64_t(1);
           for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
             f.set(6, v(loop_4_i));
             if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
             // dX(indx_first : indx_first + 1) = x_p % BEMT % DBEMT % element(i, j) % vind_1 - x_m % BEMT % DBEMT % element(i, j) % vind_1
             f.set(9, (f.get(12) - f.get(13)));
             // indx_first = indx_first + SIZE(x_p % BEMT % DBEMT % element(i, j) % vind_1)
             f.set(1, (f.get(10) + f.get(14)));
             loop_4_continue:;
           }
           loop_4_exit:;
         }
         loop_3_continue:;
       }
       loop_3_exit:;
     }
   }
   if (bool(compare(f.get(15), v(std::int64_t(0)), Relation::gt))) {
     {
       const auto loop_5_end = f.get(15).integer();
       const auto loop_5_step = std::int64_t(1);
       for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
         f.set(16, v(loop_5_i));
         if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
         // i = p % BEMT % UA % lin_xIndx(n, 1)
         f.set(6, f.get(17));
         // j = p % BEMT % UA % lin_xIndx(n, 2)
         f.set(4, f.get(18));
         // k = p % BEMT % UA % lin_xIndx(n, 3)
         f.set(20, f.get(19));
         // dX(indx_first) = x_p % BEMT % UA % element(i, j) % x(k) - x_m % BEMT % UA % element(i, j) % x(k)
         f.set(23, (f.get(21) - f.get(22)));
         // indx_first = indx_first + 1
         f.set(1, (f.get(10) + v(std::int64_t(1))));
         loop_5_continue:;
       }
       loop_5_exit:;
     }
   }
   if (bool(compare(f.get(24), v(std::int64_t(0)), Relation::gt))) {
   }
   // dX = dX / (delta_p + delta_m)
   f.set(28, (f.get(25) / ((f.get(26) + f.get(27)))));
}
void AeroDyn_IO_ReadInputFiles(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ''
   f.set(3, text(""));
   // calcCrvAngle = .FALSE.
   f.set(4, v(false));
   // iBld = 1
   f.set(5, v(std::int64_t(1)));
   {
     const auto loop_1_end = f.get(6).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(7, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // ALLOCATE(InputFileData % rotors(iR) % BladeProps(NumBlades(iR)), STAT = ErrStat2)
       f.service(8);
       if (bool(compare(f.get(9), v(std::int64_t(0)), Relation::ne))) {
         // CALL SetErrStat(ErrID_Fatal, "Error allocating memory for BladeProps.", ErrStat, ErrMsg, RoutineName)
         f.service(10);
         // CALL Cleanup
         f.service(11);
         // RETURN
         return;
       }
       {
         const auto loop_2_end = f.get(12).integer();
         const auto loop_2_step = std::int64_t(1);
         for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
           f.set(13, v(loop_2_i));
           if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
           // CALL ReadBladeInputs(InputFileData % ADBlFile(iBld), InputFileData % rotors(iR) % BladeProps(I), AeroProjMod(iR), UnEcho, calcCrvAngle(iBld), ErrStat2, ErrMsg2)
           f.service(14);
           // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName // TRIM(':Blade') // TRIM(Num2LStr(I)))
           f.service(15);
           if (bool(compare(f.get(16), f.get(17), Relation::ge))) {
             // CALL Cleanup
             f.service(18);
             // RETURN
             return;
           }
           // iBld = iBld + 1
           f.set(5, (f.get(19) + v(std::int64_t(1))));
           loop_2_continue:;
         }
         loop_2_exit:;
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   {
     const auto loop_3_end = f.get(6).integer();
     const auto loop_3_step = std::int64_t(1);
     for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
       f.set(7, v(loop_3_i));
       if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
       if (bool(f.get(20))) {
         // CALL ReadTailFinInputs(InputFileData % rotors(iR) % TFinFile, InputFileData % rotors(iR) % TFin, UnEcho, ErrStat2, ErrMsg2)
         f.service(21);
         // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
         f.service(22);
         if (bool(compare(f.get(16), f.get(17), Relation::ge))) {
           // CALL Cleanup
           f.service(23);
           // RETURN
           return;
         }
       }
       loop_3_continue:;
     }
     loop_3_exit:;
   }
   // CALL Cleanup
   f.service(24);
}
void AeroDyn_IO_ReadInputFiles_Cleanup(Frame& f) {
}
void AeroDyn_IO_ParsePrimaryFileInfo(Frame& f) {
   // UAMod_Old = - 1
   f.set(1, unary(v(std::int64_t(1)), "-"));
   // WakeMod_Old = - 1
   f.set(2, unary(v(std::int64_t(1)), "-"));
   // AFAeroMod_Old = - 1
   f.set(3, unary(v(std::int64_t(1)), "-"));
   // SkewMod_Old = - 1
   f.set(4, unary(v(std::int64_t(1)), "-"));
   // FrozenWake_Old = .FALSE.
   f.set(5, v(false));
   // InputFileData % UA_Init % UA_OUTS = 0
   f.set(6, v(std::int64_t(0)));
   // InputFileData % UA_Init % d_34_to_ac = 0.5_ReKi
   f.set(7, v(0.5));
   // ErrStat = ErrId_None
   f.set(9, f.get(8));
   // ErrMsg = ""
   f.set(10, text(""));
   // UnEc = - 1
   f.set(11, unary(v(std::int64_t(1)), "-"));
   // firstWarn = .FALSE.
   f.set(12, v(false));
   // CALL AllocAry(InputFileData % OutList, MaxOutPts, "Outlist", ErrStat2, ErrMsg2)
   f.service(13);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(14);
   // CALL AllocAry(InputFileData % BldNd_OutList, 2 * BldNd_MaxOutPts, "BldNd_Outlist", ErrStat2, ErrMsg2)
   f.service(15);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(16);
   // numBladesTot = SUM(NumBlades)
   f.set(18, intrinsic("sum", {f.get(17)}));
   // CurLine = 4
   f.set(19, v(std::int64_t(4)));
   // CALL ParseVar(FileInfo_In, CurLine, 'Echo', InputFileData % Echo, ErrStat2, ErrMsg2)
   f.service(20);
   // IF (failed()) RETURN
   if (bool(f.get(21))) {
     // RETURN
     return;
   }
   if (bool(f.get(22))) {
     // CALL OpenEcho(UnEc, TRIM(RootName) // '.ech', ErrStat2, ErrMsg2)
     f.service(23);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
     // WRITE(UnEc, '(A)') 'Echo file for AeroDyn 15 primary input file: ' // TRIM(InputFile)
     f.service(24);
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(1)
     f.service(25);
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(2)
     f.service(26);
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(3)
     f.service(27);
     // CurLine = 4
     f.set(19, v(std::int64_t(4)));
     // CALL ParseVar(FileInfo_In, CurLine, 'Echo', InputFileData % Echo, ErrStat2, ErrMsg2, UnEc)
     f.service(28);
     // IF (Failed()) RETURN
     if (bool(f.get(29))) {
       // RETURN
       return;
     }
   }
   // CALL ParseVarWDefault(FileInfo_In, CurLine, "DTAero", InputFileData % DTAero, interval, ErrStat2, ErrMsg2, UnEc)
   f.service(30);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "WakeMod", WakeMod_Old, ErrStat2, ErrMsg2, UnEc)
   f.service(31);
   // wakeModProvided = legacyInputPresent('WakeMod', CurLine, ErrStat2, ErrMsg2, 'Wake_Mod=0 (WakeMod=0), Wake_Mod=1 (WakeMod=1), DBEMT_Mod>0 (WakeMod=2), Wake_Mod=3 (WakeMod=3)')
   f.set(33, f.get(32));
   // CALL ParseVar(FileInfo_In, CurLine, "Wake_Mod", InputFileData % Wake_Mod, ErrStat2, ErrMsg2, UnEc)
   f.service(34);
   if (bool(f.get(35))) {
     // CALL WrScr('         Setting Wake_Mod to 1 (BEM active) as the input is Missing (typical behavior).')
     f.service(36);
     // InputFileData % Wake_Mod = WakeMod_BEMT
     f.set(38, f.get(37));
   } else {
     if (bool(f.get(39))) {
       // CALL legacyabort('Cannot have both Wake_Mod and WakeMod in the input file')
       f.service(40);
       // RETURN
       return;
     }
   }
   // CALL ParseVar(FileInfo_In, CurLine, "AFAeroMod", AFAeroMod_Old, ErrStat2, ErrMsg2, UnEc)
   f.service(41);
   // AFAeroModProvided = legacyInputPresent('AFAeroMod', CurLine, ErrStat2, ErrMsg2, 'UA_Mod=0 (AFAeroMod=1) or UA_Mod>1 (AFAeroMod=2)')
   f.set(43, f.get(42));
   // CALL ParseVar(FileInfo_In, CurLine, "TwrPotent", InputFileData % TwrPotent, ErrStat2, ErrMsg2, UnEc)
   f.service(44);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "TwrShadow", InputFileData % TwrShadow, ErrStat2, ErrMsg2, UnEc)
   f.service(45);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "TwrAero", TwrAeroLogical, ErrStat2, ErrMsg2, UnEc)
   f.service(46);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   if (bool(f.get(47))) {
     // InputFileData % TwrAero = TwrAero_NoVIV
     f.set(49, f.get(48));
   } else {
     // InputFileData % TwrAero = TwrAero_None
     f.set(49, f.get(50));
   }
   // CALL ParseVar(FileInfo_In, CurLine, "GSPotent", InputFileData % GS % GSPotent, ErrStat2, ErrMsg2, UnEc)
   f.service(298);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "GSShadow", InputFileData % GS % GSShadow, ErrStat2, ErrMsg2, UnEc)
   f.service(299);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "GSAero", GSAeroLogical, ErrStat2, ErrMsg2, UnEc)
   f.service(300);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     return;
   }
   if (bool(f.get(301))) {
     // InputFileData % GS % GSAero = GSAero_NoVIV
     f.set(304, f.get(302));
   } else {
     // InputFileData % GS % GSAero = GSAero_None
     f.set(304, f.get(303));
   }
   // CALL ParseVar(FileInfo_In, CurLine, "FrozenWake", FrozenWake_Old, ErrStat2, ErrMsg2, UnEc)
   f.service(51);
   // frozenWakeProvided = legacyInputPresent('FrozenWake', Curline, ErrStat2, ErrMsg2, 'DBEMTMod=-1 (FrozenWake=True) or DBEMTMod>-1 (FrozenWake=False)')
   f.set(53, f.get(52));
   // CALL ParseVar(FileInfo_In, CurLine, "CavitCheck", InputFileData % CavitCheck, ErrStat2, ErrMsg2, UnEc)
   f.service(54);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "NacelleDrag", InputFileData % NacelleDrag, ErrStat2, ErrMsg2, UnEc)
   f.service(55);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "CompAA", InputFileData % CompAA, ErrStat2, ErrMsg2, UnEc)
   f.service(56);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "AA_InputFile", InputFileData % AA_InputFile, ErrStat2, ErrMsg2, UnEc, IsPath = .TRUE.)
   f.service(57);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // IF (PathIsRelative(InputFileData % AA_InputFile)) InputFileData % AA_InputFile = TRIM(PriPath) // TRIM(InputFileData % AA_InputFile)
   if (bool(f.get(58))) {
     // InputFileData % AA_InputFile = TRIM(PriPath) // TRIM(InputFileData % AA_InputFile)
     f.set(61, binary(intrinsic("trim", {f.get(59)}), intrinsic("trim", {f.get(60)}), "//"));
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
     f.service(62);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ParseVarWDefault(FileInfo_In, CurLine, "AirDens", InputFileData % AirDens, InitInp % defFldDens, ErrStat2, ErrMsg2, UnEc)
   f.service(64);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVarWDefault(FileInfo_In, CurLine, "KinVisc", InputFileData % KinVisc, InitInp % defKinVisc, ErrStat2, ErrMsg2, UnEc)
   f.service(65);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVarWDefault(FileInfo_In, CurLine, "SpdSound", InputFileData % SpdSound, InitInp % defSpdSound, ErrStat2, ErrMsg2, UnEc)
   f.service(66);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // InputFileData % UA_Init % a_s = InputFileData % SpdSound
   f.set(68, f.get(67));
   // CALL ParseVarWDefault(FileInfo_In, CurLine, "Patm", InputFileData % Patm, InitInp % defPatm, ErrStat2, ErrMsg2, UnEc)
   f.service(69);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVarWDefault(FileInfo_In, CurLine, "Pvap", InputFileData % Pvap, InitInp % defPvap, ErrStat2, ErrMsg2, UnEc)
   f.service(70);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL parsecom(fileinfo_in, curline, sdummy, errstat2, errmsg2, unec, islegalcomment)
   f.service(71);
   // IF (failed()) RETURN
   if (bool(f.get(21))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "BEM_Mod", InputFileData % BEM_Mod, ErrStat2, ErrMsg2, UnEc)
   f.service(72);
   if (bool(f.get(73))) {
     // CALL WrScr('         Setting BEM_Mod to 1 (NoPitchSweepPitch) as the input is Missing (legacy behavior).')
     f.service(74);
     // InputFileData % BEM_Mod = BEMMod_2D
     f.set(76, f.get(75));
   } else {
     // CALL parsecom(fileinfo_in, curline, sdummy, errstat2, errmsg2, unec, islegalcomment)
     f.service(77);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
   }
   // CALL ParseVar(FileInfo_In, CurLine, "SkewMod", SkewMod_Old, ErrStat2, ErrMsg2, UnEc)
   f.service(78);
   // skewModProvided = legacyInputPresent('SkewMod', CurLine, ErrStat2, ErrMsg2, 'Skew_Mod=-1 (SkewMod=0), Skew_Mod=0 (SkewMod=1), Skew_Mod=1 (SkewMod>=2)')
   f.set(80, f.get(79));
   // CALL ParseVar(FileInfo_In, CurLine, "Skew_Mod", InputFileData % Skew_Mod, ErrStat2, ErrMsg2, UnEc)
   f.service(81);
   if (bool(f.get(82))) {
     // CALL WrScr('         Setting Skew_Mod to 1 (skew active) as the input is Missing (typical behavior).')
     f.service(83);
     // InputFileData % Skew_Mod = Skew_Mod_Active
     f.set(85, f.get(84));
   } else {
     if (bool(f.get(86))) {
       // CALL legacyabort('Cannot have both Skew_Mod and SkewMod in the input file')
       f.service(87);
       // RETURN
       return;
     }
   }
   // CALL ParseVar(FileInfo_In, CurLine, "SkewMomCorr", InputFileData % SkewMomCorr, ErrStat2, ErrMsg2, UnEc)
   f.service(88);
   if (bool(f.get(89))) {
     // CALL WrScr('         Setting SkewMomCorr to False as the input is Missing (legacy behavior).')
     f.service(90);
     // InputFileData % SkewMomCorr = .FALSE.
     f.set(91, v(false));
   }
   // CALL ParseVarWDefault(FileInfo_In, CurLine, "SkewRedistr_Mod", InputFileData % SkewRedistr_Mod, 1, ErrStat2, ErrMsg2, UnEc)
   f.service(92);
   if (bool(f.get(93))) {
     // CALL WrScr('         Setting SkewRedistr_Mod to 1 as the input is Missing (legacy behavior).')
     f.service(94);
     // InputFileData % SkewRedistr_Mod = 1
     f.set(95, v(std::int64_t(1)));
   }
   // CALL ParseVarWDefault(FileInfo_In, CurLine, "SkewModFactor", InputFileData % SkewModFactor, (15.0_ReKi * pi / 32.0_ReKi), ErrStat2, ErrMsg2, UnEc)
   f.service(96);
   if (bool(f.get(97))) {
   } else {
     // CALL parsevarwdefault(fileinfo_in, curline, "SkewRedistrFactor", inputfiledata % skewmodfactor, (15.0_reki * pi / 32.0_reki), errstat2, errmsg2, unec)
     f.service(98);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
     // CALL parsecom(fileinfo_in, curline, sdummy, errstat2, errmsg2, unec, islegalcomment)
     f.service(99);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
   }
   // CALL ParseVar(FileInfo_In, CurLine, "TipLoss", InputFileData % TipLoss, ErrStat2, ErrMsg2, UnEc)
   f.service(100);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "HubLoss", InputFileData % HubLoss, ErrStat2, ErrMsg2, UnEc)
   f.service(101);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "TanInd", InputFileData % TanInd, ErrStat2, ErrMsg2, UnEc)
   f.service(102);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "AIDrag", InputFileData % AIDrag, ErrStat2, ErrMsg2, UnEc)
   f.service(103);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "TIDrag", InputFileData % TIDrag, ErrStat2, ErrMsg2, UnEc)
   f.service(104);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   if (bool(compare(f.get(105), f.get(106), Relation::eq))) {
     // CALL ParseVarWDefault(FileInfo_In, CurLine, "IndToler", InputFileData % IndToler, REAL(5E-5, ReKi), ErrStat2, ErrMsg2, UnEc)
     f.service(107);
   } else {
     // CALL ParseVarWDefault(FileInfo_In, CurLine, "IndToler", InputFileData % IndToler, REAL(5D-10, ReKi), ErrStat2, ErrMsg2, UnEc)
     f.service(108);
   }
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "MaxIter", InputFileData % MaxIter, ErrStat2, ErrMsg2, UnEc)
   f.service(109);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL parsecom(fileinfo_in, curline, sdummy, errstat2, errmsg2, unec, islegalcomment)
   f.service(110);
   // IF (failed()) RETURN
   if (bool(f.get(21))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, curline, "SectAvg", inputfiledata % sectavg, errstat2, errmsg2, unec)
   f.service(111);
   if (bool(f.get(112))) {
     // CALL WrScr('         Setting SectAvg to False as the input is Missing (legacy behavior).')
     f.service(113);
     // InputFileData % SectAvg = .FALSE.
     f.set(114, v(false));
   } else {
     // CALL parsevarwdefault(fileinfo_in, curline, "SectAvgWeighting", inputfiledata % sa_weighting, 1, errstat2, errmsg2, unec)
     f.service(115);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
     // CALL parsevarwdefault(fileinfo_in, curline, "SectAvgNPoints", inputfiledata % sa_npersec, 5, errstat2, errmsg2, unec)
     f.service(116);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
     // CALL parsevarwdefault(fileinfo_in, curline, "SectAvgPsiBwd", inputfiledata % sa_psibwd, - 60._reki, errstat2, errmsg2, unec)
     f.service(117);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
     // CALL parsevarwdefault(fileinfo_in, curline, "SectAvgPsiFwd", inputfiledata % sa_psifwd, 60._reki, errstat2, errmsg2, unec)
     f.service(118);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
     // CALL parsecom(fileinfo_in, curline, sdummy, errstat2, errmsg2, unec, islegalcomment)
     f.service(119);
     // IF (failed()) RETURN
     if (bool(f.get(21))) {
       // RETURN
       return;
     }
   }
   // CALL ParseVar(FileInfo_In, CurLine, "DBEMT_Mod", InputFileData % DBEMT_Mod, ErrStat2, ErrMsg2, UnEc)
   f.service(120);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "tau1_const", InputFileData % tau1_const, ErrStat2, ErrMsg2, UnEc)
   f.service(121);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
     f.service(122);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ParseVar(FileInfo_In, CurLine, "OLAFInputFileName", InputFileData % FVWFileName, ErrStat2, ErrMsg2, UnEc, IsPath = .TRUE.)
   f.service(123);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // IF (PathIsRelative(InputFileData % FVWFileName)) InputFileData % FVWFileName = TRIM(PriPath) // TRIM(InputFileData % FVWFileName)
   if (bool(f.get(124))) {
     // InputFileData % FVWFileName = TRIM(PriPath) // TRIM(InputFileData % FVWFileName)
     f.set(126, binary(intrinsic("trim", {f.get(59)}), intrinsic("trim", {f.get(125)}), "//"));
   }
   // CALL parsecom(fileinfo_in, curline, sdummy, errstat2, errmsg2, unec, islegalcomment)
   f.service(127);
   // IF (failed()) RETURN
   if (bool(f.get(21))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "AoA34", InputFileData % AoA34, ErrStat2, ErrMsg2, UnEc)
   f.service(128);
   // AoA34_Missing = newInputMissing('AoA34', CurLine, errStat2, errMsg2)
   f.set(130, f.get(129));
   // CALL ParseVar(FileInfo_In, CurLine, "UAMod", UAMod_Old, ErrStat2, ErrMsg2, UnEc)
   f.service(131);
   // UAModProvided = legacyInputPresent('UAMod', CurLine, ErrStat2, ErrMsg2, 'UA_Mod=0 (AFAeroMod=1), UA_Mod>1 (AFAeroMod=2 and UA_Mod=UAMod')
   f.set(133, f.get(132));
   // CALL ParseVar(FileInfo_In, CurLine, "UA_Mod", InputFileData % UA_Init % UAMod, ErrStat2, ErrMsg2, UnEc)
   f.service(134);
   if (bool(f.get(135))) {
     // InputFileData % UA_Init % UAMod = UAMod_Old
     f.set(137, f.get(136));
     if (bool(unary(f.get(138), "not"))) {
       // CALL legacyabort('Need to provide either UA_Mod or UAMod in the input file')
       f.service(139);
       // RETURN
       return;
     }
   } else {
     if (bool(f.get(138))) {
       // CALL legacyabort('Cannot have both UA_Mod and UAMod in the input file')
       f.service(140);
       // RETURN
       return;
     }
   }
   // CALL ParseVar(FileInfo_In, CurLine, "FLookup", InputFileData % UA_Init % FLookup, ErrStat2, ErrMsg2, UnEc)
   f.service(141);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "IntegrationMethod", InputFileData % UA_Init % IntegrationMethod, ErrStat2, ErrMsg2, UnEc)
   f.service(142);
   // IF (ErrStat2 >= AbortErrLev) InputFileData % UA_Init % IntegrationMethod = UA_Method_ABM4
   if (bool(compare(f.get(143), f.get(144), Relation::ge))) {
     // InputFileData % UA_Init % IntegrationMethod = UA_Method_ABM4
     f.set(146, f.get(145));
   }
   // CALL ParseVar(FileInfo_In, CurLine, "UAStartRad", InputFileData % UAStartRad, ErrStat2, ErrMsg2, UnEc)
   f.service(147);
   // IF (ErrStat2 >= AbortErrLev) InputFileData % UAStartRad = 0.0_ReKi
   if (bool(compare(f.get(143), f.get(144), Relation::ge))) {
     // InputFileData % UAStartRad = 0.0_ReKi
     f.set(148, v(0.0));
   }
   // CALL ParseVar(FileInfo_In, CurLine, "UAEndRad", InputFileData % UAEndRad, ErrStat2, ErrMsg2, UnEc)
   f.service(149);
   // IF (ErrStat2 >= AbortErrLev) InputFileData % UAEndRad = 1.0_ReKi
   if (bool(compare(f.get(143), f.get(144), Relation::ge))) {
     // InputFileData % UAEndRad = 1.0_ReKi
     f.set(150, v(1.0));
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
     f.service(151);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ParseVar(FileInfo_In, CurLine, "AFTabMod", InputFileData % AFTabMod, ErrStat2, ErrMsg2, UnEc)
   f.service(152);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "InCol_Alfa", InputFileData % InCol_Alfa, ErrStat2, ErrMsg2, UnEc)
   f.service(153);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "InCol_Cl", InputFileData % InCol_Cl, ErrStat2, ErrMsg2, UnEc)
   f.service(154);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "InCol_Cd", InputFileData % InCol_Cd, ErrStat2, ErrMsg2, UnEc)
   f.service(155);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "InCol_Cm", InputFileData % InCol_Cm, ErrStat2, ErrMsg2, UnEc)
   f.service(156);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "InCol_Cpmin", InputFileData % InCol_Cpmin, ErrStat2, ErrMsg2, UnEc)
   f.service(157);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "NumAFfiles", InputFileData % NumAFfiles, ErrStat2, ErrMsg2, UnEc)
   f.service(158);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // ALLOCATE(InputFileData % AFNames(InputFileData % NumAFfiles), STAT = ErrStat2)
   f.service(159);
   if (bool(compare(f.get(143), v(std::int64_t(0)), Relation::ne))) {
     // ErrStat2 = ErrID_Fatal
     f.set(161, f.get(160));
     // ErrMsg2 = "Error allocating AFNames."
     f.set(162, text("Error allocating AFNames."));
     // IF (Failed()) RETURN
     if (bool(f.get(29))) {
       // RETURN
       return;
     }
   }
   {
     const auto loop_1_end = f.get(163).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(164, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // CALL ParseVar(FileInfo_In, CurLine, "", InputFileData % AFNames(I), ErrStat2, ErrMsg2, UnEc)
       f.service(165);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // IF (PathIsRelative(InputFileData % AFNames(I))) InputFileData % AFNames(I) = TRIM(PriPath) // TRIM(InputFileData % AFNames(I))
       if (bool(f.get(166))) {
         // InputFileData % AFNames(I) = TRIM(PriPath) // TRIM(InputFileData % AFNames(I))
         f.set(168, binary(intrinsic("trim", {f.get(59)}), intrinsic("trim", {f.get(167)}), "//"));
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
     f.service(169);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ParseVar(FileInfo_In, CurLine, "UseBlCm", InputFileData % UseBlCm, ErrStat2, ErrMsg2, UnEc)
   f.service(170);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL AllocAry(InputFileData % ADBlFile, MAX(MaxBl, NumBladesTot), 'ADBlFile', ErrStat2, ErrMsg2)
   f.service(171);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   {
     const auto loop_2_end = f.get(172).integer();
     const auto loop_2_step = std::int64_t(1);
     for (auto loop_2_i = v(std::int64_t(1)).integer(); ; loop_2_i += loop_2_step) {
       f.set(164, v(loop_2_i));
       if (loop_2_step > 0 ? loop_2_i > loop_2_end : loop_2_i < loop_2_end) break;
       // CALL ParseVar(FileInfo_In, CurLine, "", InputFileData % ADBlFile(i), ErrStat2, ErrMsg2, UnEc)
       f.service(173);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // IF (PathIsRelative(InputFileData % ADBlFile(I))) InputFileData % ADBlFile(I) = TRIM(PriPath) // TRIM(InputFileData % ADBlFile(I))
       if (bool(f.get(174))) {
         // InputFileData % ADBlFile(I) = TRIM(PriPath) // TRIM(InputFileData % ADBlFile(I))
         f.set(176, binary(intrinsic("trim", {f.get(59)}), intrinsic("trim", {f.get(175)}), "//"));
       }
       loop_2_continue:;
     }
     loop_2_exit:;
   }
   {
     const auto loop_3_end = f.get(177).integer();
     const auto loop_3_step = std::int64_t(1);
     for (auto loop_3_i = v(std::int64_t(1)).integer(); ; loop_3_i += loop_3_step) {
       f.set(178, v(loop_3_i));
       if (loop_3_step > 0 ? loop_3_i > loop_3_end : loop_3_i < loop_3_end) break;
       // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
       if (bool(f.get(22))) {
         // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
         f.service(179);
       }
       // CurLine = CurLine + 1
       f.set(19, (f.get(63) + v(std::int64_t(1))));
       // CALL ParseVar(FileInfo_In, CurLine, "VolHub", InputFileData % rotors(iR) % VolHub, ErrStat2, ErrMsg2, UnEc)
       f.service(180);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL ParseVar(FileInfo_In, CurLine, "HubCenBx", InputFileData % rotors(iR) % HubCenBx, ErrStat2, ErrMsg2, UnEc)
       f.service(181);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       loop_3_continue:;
     }
     loop_3_exit:;
   }
   {
     const auto loop_4_end = f.get(177).integer();
     const auto loop_4_step = std::int64_t(1);
     for (auto loop_4_i = v(std::int64_t(1)).integer(); ; loop_4_i += loop_4_step) {
       f.set(178, v(loop_4_i));
       if (loop_4_step > 0 ? loop_4_i > loop_4_end : loop_4_i < loop_4_end) break;
       // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
       if (bool(f.get(22))) {
         // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
         f.service(182);
       }
       // CurLine = CurLine + 1
       f.set(19, (f.get(63) + v(std::int64_t(1))));
       // CALL ParseVar(FileInfo_In, CurLine, "VolNac", InputFileData % rotors(iR) % VolNac, ErrStat2, ErrMsg2, UnEc)
       f.service(183);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL ParseAry(FileInfo_In, CurLine, 'NacCenB', InputFileData % rotors(iR) % NacCenB, 3, ErrStat2, ErrMsg2, UnEc)
       f.service(184);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL ParseAry(FileInfo_In, CurLine, "NacArea", InputFileData % rotors(iR) % NacArea, 3, ErrStat2, ErrMsg2, UnEc)
       f.service(185);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL ParseAry(FileInfo_In, CurLine, "NacCd", InputFileData % rotors(iR) % NacCd, 3, ErrStat2, ErrMsg2, UnEc)
       f.service(186);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL ParseAry(FileInfo_In, CurLine, "NacDragAC", InputFileData % rotors(iR) % NacDragAC, 3, ErrStat2, ErrMsg2, UnEc)
       f.service(187);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       loop_4_continue:;
     }
     loop_4_exit:;
   }
   {
     const auto loop_5_end = f.get(177).integer();
     const auto loop_5_step = std::int64_t(1);
     for (auto loop_5_i = v(std::int64_t(1)).integer(); ; loop_5_i += loop_5_step) {
       f.set(178, v(loop_5_i));
       if (loop_5_step > 0 ? loop_5_i > loop_5_end : loop_5_i < loop_5_end) break;
       // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
       if (bool(f.get(22))) {
         // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
         f.service(188);
       }
       // CurLine = CurLine + 1
       f.set(19, (f.get(63) + v(std::int64_t(1))));
       // CALL parsevar(fileinfo_in, curline, "TFinAero", inputfiledata % rotors(ir) % tfinaero, errstat2, errmsg2, unec)
       f.service(189);
       if (bool(compare(f.get(143), f.get(190), Relation::eq))) {
         // CALL parsevar(fileinfo_in, curline, "TFinFile", inputfiledata % rotors(ir) % tfinfile, errstat2, errmsg2, unec, ispath = .TRUE.)
         f.service(191);
         // IF (failed()) RETURN
         if (bool(f.get(21))) {
           // RETURN
           return;
         }
         // IF (PathIsRelative(InputFileData % rotors(iR) % TFinFile)) InputFileData % rotors(iR) % TFinFile = TRIM(PriPath) // TRIM(InputFileData % rotors(iR) % TFinFile)
         if (bool(f.get(192))) {
           // InputFileData % rotors(iR) % TFinFile = TRIM(PriPath) // TRIM(InputFileData % rotors(iR) % TFinFile)
           f.set(194, binary(intrinsic("trim", {f.get(59)}), intrinsic("trim", {f.get(193)}), "//"));
         }
       } else {
         // CALL LegacyWarning('Tail Fin section (TFinAero, TFinFile) is missing from input file.')
         f.service(195);
         // CurLine = CurLine - 1
         f.set(19, (f.get(63) - v(std::int64_t(1))));
       }
       loop_5_continue:;
     }
     loop_5_exit:;
   }
   {
     const auto loop_6_end = f.get(177).integer();
     const auto loop_6_step = std::int64_t(1);
     for (auto loop_6_i = v(std::int64_t(1)).integer(); ; loop_6_i += loop_6_step) {
       f.set(178, v(loop_6_i));
       if (loop_6_step > 0 ? loop_6_i > loop_6_end : loop_6_i < loop_6_end) break;
       // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
       if (bool(f.get(22))) {
         // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
         f.service(196);
       }
       // CurLine = CurLine + 1
       f.set(19, (f.get(63) + v(std::int64_t(1))));
       // CALL ParseVar(FileInfo_In, CurLine, "NumTwrNds", InputFileData % rotors(iR) % NumTwrNds, ErrStat2, ErrMsg2, UnEc)
       f.service(197);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // IF (InputFileData % Echo) WRITE(UnEc, '(A)') 'Tower Table Header: ' // FileInfo_In % Lines(CurLine)
       if (bool(f.get(22))) {
         // WRITE(UnEc, '(A)') 'Tower Table Header: ' // FileInfo_In % Lines(CurLine)
         f.service(198);
       }
       // CurLine = CurLine + 1
       f.set(19, (f.get(63) + v(std::int64_t(1))));
       // IF (InputFileData % Echo) WRITE(UnEc, '(A)') 'Tower Table Header: ' // FileInfo_In % Lines(CurLine)
       if (bool(f.get(22))) {
         // WRITE(UnEc, '(A)') 'Tower Table Header: ' // FileInfo_In % Lines(CurLine)
         f.service(199);
       }
       // CurLine = CurLine + 1
       f.set(19, (f.get(63) + v(std::int64_t(1))));
       // CALL AllocAry(InputFileData % rotors(iR) % TwrElev, InputFileData % rotors(iR) % NumTwrNds, 'TwrElev', ErrStat2, ErrMsg2)
       f.service(200);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL AllocAry(InputFileData % rotors(iR) % TwrDiam, InputFileData % rotors(iR) % NumTwrNds, 'TwrDiam', ErrStat2, ErrMsg2)
       f.service(201);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL AllocAry(InputFileData % rotors(iR) % TwrCd, InputFileData % rotors(iR) % NumTwrNds, 'TwrCd', ErrStat2, ErrMsg2)
       f.service(202);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL AllocAry(InputFileData % rotors(iR) % TwrTI, InputFileData % rotors(iR) % NumTwrNds, 'TwrTI', ErrStat2, ErrMsg2)
       f.service(203);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL AllocAry(InputFileData % rotors(iR) % TwrCb, InputFileData % rotors(iR) % NumTwrNds, 'TwrCb', ErrStat2, ErrMsg2)
       f.service(204);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL AllocAry(InputFileData % rotors(iR) % TwrCp, InputFileData % rotors(iR) % NumTwrNds, 'TwrCp', ErrStat2, ErrMsg2)
       f.service(205);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       // CALL AllocAry(InputFileData % rotors(iR) % TwrCa, InputFileData % rotors(iR) % NumTwrNds, 'TwrCa', ErrStat2, ErrMsg2)
       f.service(206);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         // RETURN
         return;
       }
       {
         const auto loop_7_end = f.get(207).integer();
         const auto loop_7_step = std::int64_t(1);
         for (auto loop_7_i = v(std::int64_t(1)).integer(); ; loop_7_i += loop_7_step) {
           f.set(164, v(loop_7_i));
           if (loop_7_step > 0 ? loop_7_i > loop_7_end : loop_7_i < loop_7_end) break;
           // CALL ParseAry(FileInfo_In, CurLine, 'Properties for tower node ' // TRIM(Int2LStr(I)) // '.', TmpRe10, 7, ErrStat2, ErrMsg2, UnEc)
           f.service(208);
           // IF (failed()) RETURN
           if (bool(f.get(21))) {
             // RETURN
             return;
           }
           // InputFileData % rotors(iR) % TwrElev(I) = TmpRe10(1)
           f.set(210, f.get(209));
           // InputFileData % rotors(iR) % TwrDiam(I) = TmpRe10(2)
           f.set(212, f.get(211));
           // InputFileData % rotors(iR) % TwrCd(I) = TmpRe10(3)
           f.set(214, f.get(213));
           // InputFileData % rotors(iR) % TwrTI(I) = TmpRe10(4)
           f.set(216, f.get(215));
           // InputFileData % rotors(iR) % TwrCb(I) = TmpRe10(5)
           f.set(218, f.get(217));
           // InputFileData % rotors(iR) % TwrCp(I) = TmpRe10(6)
           f.set(220, f.get(219));
           // InputFileData % rotors(iR) % TwrCa(I) = TmpRe10(7)
           f.set(222, f.get(221));
           loop_7_continue:;
         }
         loop_7_exit:;
       }
       loop_6_continue:;
     }
     loop_6_exit:;
   }
   // ---- general support structure tables (pin AeroDyn_IO.f90, after the tower tables)
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     f.service(223);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ParseVar(FileInfo_In, CurLine, "NumGSJoints", InputFileData % GS % NJoints, ErrStat2, ErrMsg2, UnEc)
   f.service(306);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     return;
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') '... Table Header: ' // FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     f.service(305);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') '... Table Header: ' // FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     f.service(305);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // ALLOCATE(..., STAT = ErrStat2)
   f.service(307);
   if (bool(compare(f.get(308), v(std::int64_t(0)), Relation::ne))) {
     // ErrStat2 = ErrID_Fatal
     f.set(310, f.get(309));
     // ErrMsg2 = 'Error allocating space for GSInpJoints array.'
     f.set(311, text("Error allocating space for GSInpJoints array."));
     // IF (Failed()) RETURN
     if (bool(f.get(29))) {
       return;
     }
   }
   {
     const auto loop_gs1_end = f.get(312).integer();
     for (auto loop_gs1_i = std::int64_t(1); ; loop_gs1_i += 1) {
       f.set(164, v(loop_gs1_i));
       if (loop_gs1_i > loop_gs1_end) break;
       // CALL ParseAry(FileInfo_In, CurLine, 'General support joint ' // TRIM(Int2LStr(I)) // '.', TmpRe10, 4, ErrStat2, ErrMsg2, UnEc)
       f.service(313);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         return;
       }
       // JointID = NINT(TmpRe10(1)); position(1:3) = TmpRe10(2:4)
       f.set(315, f.get(314));
       f.set(317, f.get(316));
       f.set(319, f.get(318));
       f.set(321, f.get(320));
     }
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     f.service(223);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ParseVar(FileInfo_In, CurLine, "NumGSMembers", InputFileData % GS % NMembers, ErrStat2, ErrMsg2, UnEc)
   f.service(322);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     return;
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') '... Table Header: ' // FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     f.service(323);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') '... Table Header: ' // FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     f.service(323);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // ALLOCATE(..., STAT = ErrStat2)
   f.service(324);
   if (bool(compare(f.get(308), v(std::int64_t(0)), Relation::ne))) {
     // ErrStat2 = ErrID_Fatal
     f.set(310, f.get(309));
     // ErrMsg2 = 'Error allocating space for GSInpMembers array.'
     f.set(311, text("Error allocating space for GSInpMembers array."));
     // IF (Failed()) RETURN
     if (bool(f.get(29))) {
       return;
     }
   }
   {
     const auto loop_gs2_end = f.get(325).integer();
     for (auto loop_gs2_i = std::int64_t(1); ; loop_gs2_i += 1) {
       f.set(164, v(loop_gs2_i));
       if (loop_gs2_i > loop_gs2_end) break;
       // CALL ParseAry(FileInfo_In, CurLine, 'General support member ' // TRIM(Int2LStr(I)) // '.', TmpRe10, 10, ErrStat2, ErrMsg2, UnEc)
       f.service(326);
       // IF (Failed()) RETURN
       if (bool(f.get(29))) {
         return;
       }
       // MemberID, MJointID1, MJointID2 = NINT(TmpRe10(1:3)); MDiam1..MDivSize = TmpRe10(4:10)
       f.set(328, f.get(327));
       f.set(330, f.get(329));
       f.set(332, f.get(331));
       f.set(334, f.get(333));
       f.set(336, f.get(335));
       f.set(338, f.get(337));
       f.set(340, f.get(339));
       f.set(342, f.get(341));
       f.set(344, f.get(343));
       f.set(346, f.get(345));
     }
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
     f.service(223);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ParseVar(FileInfo_In, CurLine, "SumPrint", InputFileData % SumPrint, ErrStat2, ErrMsg2, UnEc)
   f.service(224);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // InputFileData % UA_Init % WrSum = InputFileData % SumPrint
   f.set(226, f.get(225));
   // CALL ParseVar(FileInfo_In, CurLine, "NBlOuts", InputFileData % NBlOuts, ErrStat2, ErrMsg2, UnEc)
   f.service(227);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   if (bool(compare(f.get(228), f.get(229), Relation::gt))) {
     // CALL SetErrStat(ErrID_Warn, ' Warning: number of blade output nodes exceeds ' // TRIM(Num2LStr(SIZE(InputFileData % BlOutNd))) // '.', ErrStat, ErrMsg, RoutineName)
     f.service(230);
     // InputFileData % NBlOuts = SIZE(InputFileData % BlOutNd)
     f.set(231, f.get(229));
   }
   // CALL ParseAry(FileInfo_In, CurLine, "BlOutNd", InputFileData % BlOutNd, InputFileData % NBlOuts, ErrStat2, ErrMsg2, UnEc)
   f.service(232);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "NTwOuts", InputFileData % NTwOuts, ErrStat2, ErrMsg2, UnEc)
   f.service(233);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   if (bool(compare(f.get(234), f.get(235), Relation::gt))) {
     // CALL SetErrStat(ErrID_Warn, ' Warning: number of blade output nodes exceeds ' // TRIM(Num2LStr(SIZE(InputFileData % TwOutNd))) // '.', ErrStat, ErrMsg, RoutineName)
     f.service(236);
     // InputFileData % NTwOuts = SIZE(InputFileData % TwOutNd)
     f.set(237, f.get(235));
   }
   // CALL ParseAry(FileInfo_In, CurLine, "TwOutNd", InputFileData % TwOutNd, InputFileData % NTwOuts, ErrStat2, ErrMsg2, UnEc)
   f.service(238);
   // IF (Failed()) RETURN
   if (bool(f.get(29))) {
     // RETURN
     return;
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
     f.service(239);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ReadOutputListFromFileInfo(FileInfo_In, CurLine, InputFileData % OutList, InputFileData % NumOuts, ErrStat2, ErrMsg2, UnEc)
   f.service(240);
   // IF (failed()) RETURN
   if (bool(f.get(21))) {
     // RETURN
     return;
   }
   if (bool(f.get(241))) {
     if (bool(f.get(242))) {
       // CALL WrScr('> FrozenWake=True  -> Setting DBEMT_Mod=-1')
       f.service(243);
       // InputFileData % DBEMT_Mod = DBEMT_frozen
       f.set(245, f.get(244));
     } else {
       // CALL WrScr('> FrozenWake=False -> Not changing DBEMT_Mod')
       f.service(246);
     }
   }
   if (bool(f.get(39))) {
     // InputFileData % Wake_Mod = WakeMod_Old
     f.set(38, f.get(247));
     if (bool(compare(f.get(247), v(std::int64_t(1)), Relation::eq))) {
       // CALL WrScr('> WakeMod=1        -> Setting DBEMT_Mod=0')
       f.service(248);
       // InputFileData % DBEMT_Mod = DBEMT_none
       f.set(245, f.get(249));
     } else if (bool(compare(f.get(247), v(std::int64_t(2)), Relation::eq))) {
       // CALL WrScr('> WakeMod=2        -> Setting Wake_Mod=1 (BEMT) (DBEMT_Mod needs to be >0)')
       f.service(250);
       // InputFileData % Wake_Mod = WakeMod_BEMT
       f.set(38, f.get(37));
       if (bool(compare(f.get(251), f.get(249), Relation::lt))) {
         // CALL legacyabort('DBEMT should be >0 when using legacy input WakeMod=2')
         f.service(252);
         // RETURN
         return;
       }
     }
   }
   if (bool(f.get(253))) {
     if (bool(compare(f.get(254), v(std::int64_t(1)), Relation::eq))) {
       // CALL WrScr('> AFAeroMod=1      -> Setting UA_Mod=0')
       f.service(255);
       // InputFileData % UA_Init % UAMod = UA_None
       f.set(137, f.get(256));
       if (bool(f.get(257))) {
         // CALL WrScr('> Setting AoA34 to False as the input is Missing and UA is turned off (legacy behavior).')
         f.service(258);
         // InputFileData % AoA34 = .FALSE.
         f.set(259, v(false));
       }
     } else if (bool(compare(f.get(254), v(std::int64_t(2)), Relation::eq))) {
       // CALL WrScr('> AFAeroMod=2      -> Not changing DBEMT_Mod')
       f.service(260);
       if (bool(compare(f.get(261), v(std::int64_t(0)), Relation::eq))) {
         // CALL legacyabort('Cannot set UA_Mod=0 with legacy option AFAeroMod=2 (inconsistent behavior).')
         f.service(262);
         // RETURN
         return;
       } else if (bool(f.get(257))) {
         // CALL WrScr('> Setting AoA34 to True as the input is Missing and UA is turned on (legacy behavior).')
         f.service(263);
         // InputFileData % AoA34 = .TRUE.
         f.set(259, v(true));
       }
     } else {
       // CALL legacyabort('AFAeroMod should be 1 or 2')
       f.service(264);
       // RETURN
       return;
     }
   }
   if (bool(f.get(86))) {
     if (bool(compare(f.get(265), v(std::int64_t(0)), Relation::eq))) {
       // InputFileData % Skew_Mod = Skew_Mod_Orthogonal
       f.set(85, f.get(266));
     } else if (bool(compare(f.get(265), v(std::int64_t(1)), Relation::eq))) {
       // InputFileData % Skew_Mod = Skew_Mod_None
       f.set(85, f.get(267));
     } else if (bool(compare(f.get(265), v(std::int64_t(2)), Relation::eq))) {
       // InputFileData % Skew_Mod = Skew_Mod_Active
       f.set(85, f.get(84));
     } else {
       // CALL legacyabort('Legacy option SkewMod is not 0, 1,2  which is not supported.')
       f.service(268);
       // RETURN
       return;
     }
   }
   if (bool(v(bool(v(bool(v(bool(v(bool(f.get(39)) || bool(f.get(241)))) || bool(f.get(86)))) || bool(f.get(253)))) || bool(f.get(138))))) {
     // CALL printNewOldInputs
     f.service(269);
   }
   if (bool(compare(f.get(270), (f.get(63) + v(std::int64_t(5))), Relation::lt))) {
     // ErrStat2 = ErrID_Fatal
     f.set(161, f.get(160));
     // ErrMsg2 = ''
     f.set(162, text(""));
     // IF (failednodal()) RETURN
     if (bool(f.get(271))) {
       // RETURN
       return;
     }
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
     f.service(272);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ParseVar(FileInfo_In, CurLine, "BldNd_BladesOut", InputFileData % BldNd_BladesOut, ErrStat2, ErrMsg2, UnEc)
   f.service(273);
   // IF (FailedNodal()) RETURN
   if (bool(f.get(274))) {
     // RETURN
     return;
   }
   // CALL ParseVar(FileInfo_In, CurLine, "BldNd_BlOutNd", InputFileData % BldNd_BlOutNd_Str, ErrStat2, ErrMsg2, UnEc)
   f.service(275);
   if (bool(compare(f.get(143), f.get(190), Relation::ne))) {
     // InputFileData % BldNd_BlOutNd_Str = FileInfo_In % Lines(CurLine)
     f.set(277, f.get(276));
     // IF (InputFileData % Echo) WRITE(UnEc, '(A)') InputFileData % BldNd_BlOutNd_Str
     if (bool(f.get(22))) {
       // WRITE(UnEc, '(A)') InputFileData % BldNd_BlOutNd_Str
       f.service(278);
     }
     // CurLine = CurLine + 1
     f.set(19, (f.get(63) + v(std::int64_t(1))));
     // ErrStat2 = ErrID_None
     f.set(161, f.get(190));
   }
   // IF (InputFileData % Echo) WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
   if (bool(f.get(22))) {
     // WRITE(UnEc, '(A)') FileInfo_In % Lines(CurLine)
     f.service(279);
   }
   // CurLine = CurLine + 1
   f.set(19, (f.get(63) + v(std::int64_t(1))));
   // CALL ReadOutputListFromFileInfo(FileInfo_In, CurLine, InputFileData % BldNd_OutList, InputFileData % BldNd_NumOuts, ErrStat2, ErrMsg2, UnEc)
   f.service(280);
   // IF (failednodal()) RETURN
   if (bool(f.get(271))) {
     // RETURN
     return;
   }
   // IF (InputFileData % BldNd_BladesOut <= 0) InputFileData % BldNd_NumOuts = 0
   if (bool(compare(f.get(281), v(std::int64_t(0)), Relation::le))) {
     // InputFileData % BldNd_NumOuts = 0
     f.set(282, v(std::int64_t(0)));
   }
   // IF ((CurLine) >= SIZE(FileInfo_In % Lines)) RETURN
   if (bool(compare((f.get(63)), f.get(283), Relation::ge))) {
     // RETURN
     return;
   }
   // CALL WrScr(' - Reading advanced options for AeroDyn')
   f.service(284);
   {
     const auto loop_8_end = f.get(283).integer();
     const auto loop_8_step = std::int64_t(1);
     for (auto loop_8_i = f.get(63).integer(); ; loop_8_i += loop_8_step) {
       f.set(19, v(loop_8_i));
       if (loop_8_step > 0 ? loop_8_i > loop_8_end : loop_8_i < loop_8_end) break;
       // sDummy = FileInfo_In % Lines(CurLine)
       f.set(285, f.get(276));
       // CALL Conv2UC(sDummy)
       f.service(286);
       if (bool(v(bool(v(bool(v(bool(compare(intrinsic("index", {f.get(287), text("!")}), v(std::int64_t(1)), Relation::eq)) || bool(compare(intrinsic("index", {f.get(287), text("=")}), v(std::int64_t(1)), Relation::eq)))) || bool(compare(intrinsic("index", {f.get(287), text("#")}), v(std::int64_t(1)), Relation::eq)))) || bool(compare(intrinsic("index", {f.get(287), text("---")}), v(std::int64_t(1)), Relation::eq))))) {
       } else if (bool(compare(intrinsic("index", {f.get(287), text("SECTAVG")}), v(std::int64_t(1)), Relation::gt))) {
         // READ(sDummy, '(L1)') InputFileData % SectAvg
         f.service(288);
         // WRITE(tmpOutStr, *) '   >>> SectAvg        ', InputFileData % SectAvg
         f.service(289);
       } else if (bool(compare(intrinsic("index", {f.get(287), text("SA_PSIBWD")}), v(std::int64_t(1)), Relation::gt))) {
         // READ(sDummy, *) InputFileData % SA_PsiBwd
         f.service(290);
         // WRITE(tmpOutStr, *) '   >>> SA_PsiBwd      ', InputFileData % SA_PsiBwd
         f.service(291);
       } else if (bool(compare(intrinsic("index", {f.get(287), text("SA_PSIFWD")}), v(std::int64_t(1)), Relation::gt))) {
         // READ(sDummy, *) InputFileData % SA_PsiFwd
         f.service(292);
         // WRITE(tmpOutStr, *) '   >>> SA_PsiFwd      ', InputFileData % SA_PsiFwd
         f.service(293);
       } else if (bool(compare(intrinsic("index", {f.get(287), text("SA_NPERSEC")}), v(std::int64_t(1)), Relation::gt))) {
         // READ(sDummy, *) InputFileData % SA_nPerSec
         f.service(294);
         // WRITE(tmpOutStr, *) '   >>> SA_nPerSec     ', InputFileData % SA_nPerSec
         f.service(295);
       } else {
         // WRITE(tmpOutStr, *) '[WARN] AeroDyn Line ignored: ' // TRIM(sDummy)
         f.service(296);
       }
       // CALL WrScr(TRIM(tmpOutStr))
       f.service(297);
       loop_8_continue:;
     }
     loop_8_exit:;
   }
   // RETURN
   return;
}
void AeroDyn_IO_ParsePrimaryFileInfo_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, 'ParsePrimaryFileInfo')
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
}
void AeroDyn_IO_ParsePrimaryFileInfo_FailedNodal(Frame& f) {
   // ErrMsg_NoAllBldNdOuts = 'AD15 Nodal Outputs: Nodal output section of AeroDyn input file not found or improperly formatted. Skipping nodal outputs.'
   f.set(1, text("AD15 Nodal Outputs: Nodal output section of AeroDyn input file not found or improperly formatted. Skipping nodal outputs."));
   // FailedNodal = ErrStat2 >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
   if (bool(f.get(5))) {
     // InputFileData % BldNd_BladesOut = 0
     f.set(6, v(std::int64_t(0)));
     // InputFileData % BldNd_NumOuts = 0
     f.set(7, v(std::int64_t(0)));
     // CALL wrscr(TRIM(ErrMsg_NoAllBldNdOuts))
     f.service(8);
   }
}
void AeroDyn_IO_ParsePrimaryFileInfo_LegacyWarning(Frame& f) {
   if (bool(unary(f.get(1), "not"))) {
     // CALL WrScr('!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!')
     f.service(2);
     // CALL WrScr('[WARN] The AeroDyn input file is not at the latest format!')
     f.service(3);
     // CALL WrScr('       Visit: https://openfast.readthedocs.io/en/dev/source/user/api_change.html')
     f.service(4);
     // CALL WrScr('!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!')
     f.service(5);
     // FirstWarn = .TRUE.
     f.set(6, v(true));
   }
   // CALL WrScr('> Issue: ' // TRIM(Message))
   f.service(7);
}
void AeroDyn_IO_ParsePrimaryFileInfo_LegacyAbort(Frame& f) {
   // CALL SetErrStat(ErrID_Fatal, Message, ErrStat, ErrMsg, 'ParsePrimaryFileInfo')
   f.service(1);
}
void AeroDyn_IO_ParsePrimaryFileInfo_legacyInputPresent(Frame& f) {
   // legacyInputPresent = errStat == ErrID_None
   f.set(3, compare(f.get(1), f.get(2), Relation::eq));
   if (bool(f.get(4))) {
     if (bool(f.get(5))) {
       // CALL LegacyWarning(TRIM(varName) // ' has now been removed.' // NewLine // '    Use: ' // TRIM(varNameSubs) // '.')
       f.service(6);
     } else {
       // CALL LegacyWarning(TRIM(varName) // ' has now been removed.')
       f.service(7);
     }
   } else {
   }
   // errStat = ErrID_None
   f.set(8, f.get(2));
   // errMsg = ''
   f.set(9, text(""));
}
void AeroDyn_IO_ParsePrimaryFileInfo_newInputMissing(Frame& f) {
   // newInputMissing = errStat == ErrID_Fatal
   f.set(3, compare(f.get(1), f.get(2), Relation::eq));
   if (bool(f.get(4))) {
     // CALL LegacyWarning(TRIM(varName) // ' should be present on line ' // TRIM(num2lstr(iLine)) // '.')
     f.service(5);
   } else {
   }
   // errStat = ErrID_None
   f.set(7, f.get(6));
   // errMsg = ''
   f.set(8, text(""));
}
void AeroDyn_IO_ParsePrimaryFileInfo_printNewOldInputs(Frame& f) {
   if (bool(compare(f.get(1), v(std::int64_t(10)), Relation::eq))) {
     // CALL WrScr('[WARN] Wake_Mod=10 is a temporary hack. Setting BEM_Mod to 0')
     f.service(2);
     // InputFileData % BEM_Mod = 0
     f.set(3, v(std::int64_t(0)));
   } else if (bool(compare(f.get(1), v(std::int64_t(11)), Relation::eq))) {
     // CALL WrScr('[WARN] Wake_Mod=11 is a temporary hack. Setting BEM_Mod to 2')
     f.service(4);
     // InputFileData % BEM_Mod = 2
     f.set(3, v(std::int64_t(2)));
   } else if (bool(compare(f.get(1), v(std::int64_t(12)), Relation::eq))) {
     // CALL WrScr('[WARN] Wake_Mod=12 is a temporary hack. Setting BEM_Mod to 2')
     f.service(5);
     // InputFileData % BEM_Mod = 2
     f.set(3, v(std::int64_t(2)));
   }
   // CALL WrScr('-------------- New AeroDyn inputs (with new meaning):')
   f.service(6);
   // WRITE(tmpstr, '(A20,I0)') 'Wake_Mod: ', inputfiledata % wake_mod
   f.service(7);
   // CALL wrscr(TRIM(tmpstr))
   f.service(8);
   // WRITE(tmpstr, '(A20,I0)') 'BEM_Mod:  ', inputfiledata % bem_mod
   f.service(9);
   // CALL wrscr(TRIM(tmpstr))
   f.service(10);
   // WRITE(tmpstr, '(A20,L1)') 'SectAvg:  ', inputfiledata % sectavg
   f.service(11);
   // CALL wrscr(TRIM(tmpstr))
   f.service(12);
   // WRITE(tmpstr, '(A20,I0)') 'SectAvgWeighting:  ', inputfiledata % sa_weighting
   f.service(13);
   // CALL wrscr(TRIM(tmpstr))
   f.service(14);
   // WRITE(tmpstr, '(A20,I0)') 'SectAvgNPoints:    ', inputfiledata % sa_npersec
   f.service(15);
   // CALL wrscr(TRIM(tmpstr))
   f.service(16);
   // WRITE(tmpstr, '(A20,I0)') 'DBEMT_Mod:', inputfiledata % dbemt_mod
   f.service(17);
   // CALL wrscr(TRIM(tmpstr))
   f.service(18);
   // WRITE(tmpstr, '(A20,I0)') 'Skew_Mod:  ', inputfiledata % skew_mod
   f.service(19);
   // CALL wrscr(TRIM(tmpstr))
   f.service(20);
   // WRITE(tmpstr, '(A20,L1)') 'SkewMomCorr:', inputfiledata % skewmomcorr
   f.service(21);
   // CALL wrscr(TRIM(tmpstr))
   f.service(22);
   // WRITE(tmpstr, '(A20,I0)') 'SkewRedistr_Mod:', inputfiledata % skewredistr_mod
   f.service(23);
   // CALL wrscr(TRIM(tmpstr))
   f.service(24);
   // WRITE(tmpstr, '(A20,L1)') 'AoA34:    ', inputfiledata % aoa34
   f.service(25);
   // CALL wrscr(TRIM(tmpstr))
   f.service(26);
   // WRITE(tmpstr, '(A20,I0)') 'UA_Mod:   ', inputfiledata % ua_init % uamod
   f.service(27);
   // CALL wrscr(TRIM(tmpstr))
   f.service(28);
   // CALL WrScr('-------------- Old AeroDyn inputs:')
   f.service(29);
   // WRITE(tmpstr, '(A20,I0)') 'WakeMod:  ', wakemod_old
   f.service(30);
   // CALL wrscr(TRIM(tmpstr))
   f.service(31);
   // WRITE(tmpstr, '(A20,I0)') 'SkewMod:  ', skewmod_old
   f.service(32);
   // CALL wrscr(TRIM(tmpstr))
   f.service(33);
   // WRITE(tmpstr, '(A20,I0)') 'AFAeroMod:', afaeromod_old
   f.service(34);
   // CALL wrscr(TRIM(tmpstr))
   f.service(35);
   // WRITE(tmpstr, '(A20,L1)') 'FrozenWake:', frozenwake_old
   f.service(36);
   // CALL wrscr(TRIM(tmpstr))
   f.service(37);
   // WRITE(tmpstr, '(A20,I0)') 'UAMod:     ', uamod_old
   f.service(38);
   // CALL wrscr(TRIM(tmpstr))
   f.service(39);
   // CALL WrScr('------------------------------------------------------')
   f.service(40);
}
void AeroDyn_IO_ReadBladeInputs(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // UnIn = - 1
   f.set(4, unary(v(std::int64_t(1)), "-"));
   // CALL GetNewUnit(UnIn, ErrStat2, ErrMsg2)
   f.service(5);
   // CALL OpenFInpFile(UnIn, ADBlFile, ErrStat2, ErrMsg2)
   f.service(6);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(7);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(8), f.get(9), Relation::ge))) {
     // RETURN
     return;
   }
   // CALL ReadCom(UnIn, ADBlFile, 'unused blade file header line 1', ErrStat2, ErrMsg2, UnEc)
   f.service(10);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(11);
   // CALL ReadCom(UnIn, ADBlFile, 'unused blade file header line 2', ErrStat2, ErrMsg2, UnEc)
   f.service(12);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(13);
   // CALL ReadCom(UnIn, ADBlFile, 'Section header: Blade Properties', ErrStat2, ErrMsg2, UnEc)
   f.service(14);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(15);
   // CALL ReadVar(UnIn, ADBlFile, BladeKInputFileData % NumBlNds, "NumBlNds", "Number of blade nodes used in the analysis (-)", ErrStat2, ErrMsg2, UnEc)
   f.service(16);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(17);
   if (bool(compare(f.get(8), f.get(9), Relation::ge))) {
     // CALL Cleanup
     f.service(18);
     // RETURN
     return;
   }
   // CALL ReadCom(UnIn, ADBlFile, 'Table header: names', ErrStat2, ErrMsg2, UnEc, Comment = Line)
   f.service(19);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(20);
   // CALL ReadCom(UnIn, ADBlFile, 'Table header: units', ErrStat2, ErrMsg2, UnEc)
   f.service(21);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(22);
   if (bool(compare(f.get(8), f.get(9), Relation::ge))) {
     // CALL Cleanup
     f.service(23);
     // RETURN
     return;
   }
   // CALL AllocAry(BladeKInputFileData % BlSpn, BladeKInputFileData % NumBlNds, 'BlSpn', ErrStat2, ErrMsg2)
   f.service(24);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(25);
   // CALL AllocAry(BladeKInputFileData % BlCrvAC, BladeKInputFileData % NumBlNds, 'BlCrvAC', ErrStat2, ErrMsg2)
   f.service(26);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(27);
   // CALL AllocAry(BladeKInputFileData % BlSwpAC, BladeKInputFileData % NumBlNds, 'BlSwpAC', ErrStat2, ErrMsg2)
   f.service(28);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(29);
   // CALL AllocAry(BladeKInputFileData % BlCrvAng, BladeKInputFileData % NumBlNds, 'BlCrvAng', ErrStat2, ErrMsg2)
   f.service(30);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(31);
   // CALL AllocAry(BladeKInputFileData % BlTwist, BladeKInputFileData % NumBlNds, 'BlTwist', ErrStat2, ErrMsg2)
   f.service(32);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(33);
   // CALL AllocAry(BladeKInputFileData % BlChord, BladeKInputFileData % NumBlNds, 'BlChord', ErrStat2, ErrMsg2)
   f.service(34);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(35);
   // CALL AllocAry(BladeKInputFileData % BlAFID, BladeKInputFileData % NumBlNds, 'BlAFID', ErrStat2, ErrMsg2)
   f.service(36);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(37);
   // CALL AllocAry(BladeKInputFileData % t_c, BladeKInputFileData % NumBlNds, 't_c', ErrStat2, ErrMsg2)
   f.service(38);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(39);
   // CALL AllocAry(BladeKInputFileData % BlCb, BladeKInputFileData % NumBlNds, 'BlCb', ErrStat2, ErrMsg2)
   f.service(40);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(41);
   // CALL AllocAry(BladeKInputFileData % BlCenBn, BladeKInputFileData % NumBlNds, 'BlCenBn', ErrStat2, ErrMsg2)
   f.service(42);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(43);
   // CALL AllocAry(BladeKInputFileData % BlCenBt, BladeKInputFileData % NumBlNds, 'BlCenBt', ErrStat2, ErrMsg2)
   f.service(44);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(45);
   // CALL AllocAry(BladeKInputFileData % BlCpn, BladeKInputFileData % NumBlNds, 'BlCpn', ErrStat2, ErrMsg2)
   f.service(46);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(47);
   // CALL AllocAry(BladeKInputFileData % BlCpt, BladeKInputFileData % NumBlNds, 'BlCpt', ErrStat2, ErrMsg2)
   f.service(48);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(49);
   // CALL AllocAry(BladeKInputFileData % BlCan, BladeKInputFileData % NumBlNds, 'BlCan', ErrStat2, ErrMsg2)
   f.service(50);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(51);
   // CALL AllocAry(BladeKInputFileData % BlCat, BladeKInputFileData % NumBlNds, 'BlCat', ErrStat2, ErrMsg2)
   f.service(52);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(53);
   // CALL AllocAry(BladeKInputFileData % BlCam, BladeKInputFileData % NumBlNds, 'BlCam', ErrStat2, ErrMsg2)
   f.service(54);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(55);
   if (bool(compare(f.get(8), f.get(9), Relation::ge))) {
     // CALL Cleanup
     f.service(56);
     // RETURN
     return;
   }
   // BladeKInputFileData % BlCrvAng = 0.0_ReKi
   f.set(57, v(0.0));
   // BladeKInputFileData % t_c = 0.0_ReKi
   f.set(58, v(0.0));
   // BladeKInputFileData % BlCb = 0.0_ReKi
   f.set(59, v(0.0));
   // BladeKInputFileData % BlCenBn = 0.0_ReKi
   f.set(60, v(0.0));
   // BladeKInputFileData % BlCenBt = 0.0_ReKi
   f.set(61, v(0.0));
   // BladeKInputFileData % BlCpn = 0.0_ReKi
   f.set(62, v(0.0));
   // BladeKInputFileData % BlCpt = 0.0_ReKi
   f.set(63, v(0.0));
   // BladeKInputFileData % BlCan = 0.0_ReKi
   f.set(64, v(0.0));
   // BladeKInputFileData % BlCat = 0.0_ReKi
   f.set(65, v(0.0));
   // BladeKInputFileData % BlCam = 0.0_ReKi
   f.set(66, v(0.0));
   // CALL GetInputColumnIndex(MaxCols, AvailableChanNames, RequiredChanNames, Line, Indx, ErrStat2, ErrMsg2)
   f.service(67);
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
   f.service(68);
   if (bool(compare(f.get(8), f.get(9), Relation::ge))) {
     // CALL Cleanup
     f.service(69);
     // RETURN
     return;
   }
   {
     const auto loop_1_end = f.get(70).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(71, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // CALL ReadCom(UnIn, ADBlFile, 'Blade properties row ' // TRIM(Num2LStr(I)), ErrStat2, ErrMsg2, UnEc, Comment = Line)
       f.service(72);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
       f.service(73);
       if (bool(compare(f.get(8), f.get(9), Relation::ge))) {
         // CALL Cleanup
         f.service(74);
         // RETURN
         return;
       }
       // CALL ConvertLineToCols(Line, i, Indx, BladeKInputFileData, ErrStat2, ErrMsg2)
       f.service(75);
       // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, RoutineName)
       f.service(76);
       if (bool(compare(f.get(8), f.get(9), Relation::ge))) {
         // CALL Cleanup
         f.service(77);
         // RETURN
         return;
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // BladeKInputFileData % BlTwist = BladeKInputFileData % BlTwist * D2R
   f.set(80, (f.get(78) * f.get(79)));
   // BladeKInputFileData % BlCrvAng = BladeKInputFileData % BlCrvAng * D2R
   f.set(57, (f.get(81) * f.get(79)));
   // calcCrvAngle = AeroProjMod == APM_BEM_Polar .OR. Indx(4) < 1
   f.set(85, v(bool(compare(f.get(82), f.get(83), Relation::eq)) || bool(compare(f.get(84), v(std::int64_t(1)), Relation::lt))));
   if (bool(v(bool(compare(f.get(84), v(std::int64_t(0)), Relation::gt)) && bool(f.get(86))))) {
     // CALL SetErrStat(ErrID_Warn, 'BlCrvAng will be calculated and overwrite the values specified in blade file "' // TRIM(ADBlFile) // '".', ErrStat, ErrMsg, RoutineName)
     f.service(87);
   }
   if (bool(intrinsic("all", {compare(f.get(88), v(0.0), Relation::eq)}))) {
     // BladeKInputFileData % BlCrvAng = 0.0_ReKi
     f.set(57, v(0.0));
   }
   // CALL Cleanup
   f.service(89);
   // RETURN
   return;
}
void AeroDyn_IO_ReadBladeInputs_Cleanup(Frame& f) {
   // IF (UnIn > 0) CLOSE(UNIT = UnIn)
   if (bool(compare(f.get(1), v(std::int64_t(0)), Relation::gt))) {
     // CLOSE(UNIT = UnIn)
     f.service(2);
   }
}
void AeroDyn_IO_ConvertLineToCols(Frame& f) {
   // ErrStat = ErrID_None
   f.set(2, f.get(1));
   // ErrMsg = ""
   f.set(3, text(""));
   // NumCols = MAXVAL(Indx)
   f.set(5, intrinsic("maxval", {f.get(4)}));
   // READ(Line, *, IOSTAT = IOS(1)) Words(1 : NumCols)
   f.service(6);
   // IOS = 0
   f.set(7, v(std::int64_t(0)));
   // c = indx(1)
   f.set(9, f.get(8));
   // READ(words(c), *, IOSTAT = ios(c)) bladekinputfiledata % blspn(i)
   f.service(10);
   // c = indx(2)
   f.set(9, f.get(11));
   // READ(words(c), *, IOSTAT = ios(c)) bladekinputfiledata % blcrvac(i)
   f.service(12);
   // c = indx(3)
   f.set(9, f.get(13));
   // READ(words(c), *, IOSTAT = ios(c)) bladekinputfiledata % blswpac(i)
   f.service(14);
   // c = indx(5)
   f.set(9, f.get(15));
   // READ(words(c), *, IOSTAT = ios(c)) bladekinputfiledata % bltwist(i)
   f.service(16);
   // c = indx(6)
   f.set(9, f.get(17));
   // READ(words(c), *, IOSTAT = ios(c)) bladekinputfiledata % blchord(i)
   f.service(18);
   // c = indx(7)
   f.set(9, f.get(19));
   // READ(words(c), *, IOSTAT = ios(c)) bladekinputfiledata % blafid(i)
   f.service(20);
   // c = Indx(4)
   f.set(9, f.get(21));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCrvAng(I)
     f.service(23);
   }
   // c = Indx(8)
   f.set(9, f.get(24));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % t_c(I)
     f.service(25);
   }
   // c = Indx(9)
   f.set(9, f.get(26));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCb(I)
     f.service(27);
   }
   // c = Indx(10)
   f.set(9, f.get(28));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCenBn(I)
     f.service(29);
   }
   // c = Indx(11)
   f.set(9, f.get(30));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCenBt(I)
     f.service(31);
   }
   // c = Indx(12)
   f.set(9, f.get(32));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCpn(I)
     f.service(33);
   }
   // c = Indx(13)
   f.set(9, f.get(34));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCpt(I)
     f.service(35);
   }
   // c = Indx(14)
   f.set(9, f.get(36));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCan(I)
     f.service(37);
   }
   // c = Indx(15)
   f.set(9, f.get(38));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCat(I)
     f.service(39);
   }
   // c = Indx(16)
   f.set(9, f.get(40));
   if (bool(compare(f.get(22), v(std::int64_t(0)), Relation::gt))) {
     // READ(Words(c), *, IOSTAT = IOS(c)) BladeKInputFileData % BlCam(I)
     f.service(41);
   }
   if (bool(intrinsic("any", {compare(f.get(42), v(std::int64_t(0)), Relation::ne)}))) {
     // CALL SetErrStat(ErrID_Fatal, "Unable to read numeric data from all columns in the table on row " // TRIM(num2lstr(i)) // ".", ErrStat, ErrMsg, RoutineName)
     f.service(43);
     // RETURN
     return;
   }
}
void AeroDyn_IO_ReadTailFinInputs(Frame& f) {
   // Defined repair: original leaves its INTENT(OUT) error outputs uninitialized.
   f.set(2, f.get(1));
   f.set(3, text(""));
   // CALL ProcessComFile(FileName, FileInfo_In, ErrStat2, ErrMsg2)
   f.service(4);
   // A failed file load must not dereference an unallocated line array.
   if (bool(binary(f.get(5), f.get(6), ">="))) {
     f.service(7);
     return;
   }
   {
     const auto loop_1_end = v(std::int64_t(2)).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(1)).integer(); ; loop_1_i += loop_1_step) {
       f.set(8, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // IF (UnEc > 0) WRITE(UnEc, '(A)') FileInfo_In % Lines(iLine)
       if (bool(compare(f.get(9), v(std::int64_t(0)), Relation::gt))) {
         // WRITE(UnEc, '(A)') FileInfo_In % Lines(iLine)
         f.service(10);
       }
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // iLine = 3
   f.set(8, v(std::int64_t(3)));
   // CALL parsecom(fileinfo_in, iline, dummyline, errstat2, errmsg2, unec)
   f.service(11);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, iline, 'TFinMod', tfdata % tfinmod, errstat2, errmsg2, unec)
   f.service(13);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, iline, 'TFinArea', tfdata % tfinarea, errstat2, errmsg2, unec)
   f.service(14);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parseary(fileinfo_in, iline, 'TFinRefP_n', tfdata % tfinrefp_n, 3, errstat2, errmsg2, unec)
   f.service(15);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parseary(fileinfo_in, iline, 'TFinAngles', tfdata % tfinangles, 3, errstat2, errmsg2, unec)
   f.service(16);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, iline, 'TFinIndMod', tfdata % tfinindmod, errstat2, errmsg2, unec)
   f.service(17);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsecom(fileinfo_in, iline, dummyline, errstat2, errmsg2, unec)
   f.service(18);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, iline, 'TFinAFID', tfdata % tfinafid, errstat2, errmsg2, unec)
   f.service(19);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, iline, 'TFinChord', tfdata % tfinchord, errstat2, errmsg2, unec)
   f.service(20);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsecom(fileinfo_in, iline, dummyline, errstat2, errmsg2, unec)
   f.service(21);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, iline, 'TFinKp', tfdata % tfinkp, errstat2, errmsg2, unec)
   f.service(22);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parseary(fileinfo_in, iline, 'TFinSigma', tfdata % tfinsigma, 3, errstat2, errmsg2, unec)
   f.service(23);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parseary(fileinfo_in, iline, 'TFinAStar', tfdata % tfinastar, 3, errstat2, errmsg2, unec)
   f.service(24);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, iline, 'TFinKv', tfdata % tfinkv, errstat2, errmsg2, unec)
   f.service(25);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // CALL parsevar(fileinfo_in, iline, 'TFinCDc', tfdata % tfincdc, errstat2, errmsg2, unec)
   f.service(26);
   // IF (failed()) RETURN
   if (bool(f.get(12))) {
     // RETURN
     return;
   }
   // TFData % TFinAngles = TFData % TFinAngles * D2R
   f.set(29, (f.get(27) * f.get(28)));
   if (bool(intrinsic("all", {compare(concatenate({f.get(30), f.get(31), f.get(32)}), f.get(33), Relation::ne)}))) {
     // CALL Fatal('TFinMod needs to be 0, 1 or 2')
     f.service(34);
   }
   if (bool(intrinsic("all", {compare(concatenate({f.get(35)}), f.get(36), Relation::ne)}))) {
     // CALL Fatal('TFinIndMod needs to be 0')
     f.service(37);
   }
}
void AeroDyn_IO_ReadTailFinInputs_Failed(Frame& f) {
   // CALL SetErrStat(ErrStat2, ErrMsg2, ErrStat, ErrMsg, 'ReadTailFinInputs')
   f.service(1);
   // Failed = ErrStat >= AbortErrLev
   f.set(4, compare(f.get(2), f.get(3), Relation::ge));
}
void AeroDyn_IO_ReadTailFinInputs_Fatal(Frame& f) {
   // CALL SetErrStat(ErrID_Fatal, 'File:' // TRIM(FileName) // ':' // TRIM(ErrMsg_in), ErrStat, ErrMsg, 'ReadTailFinInputs')
   f.service(1);
}
void AeroDyn_IO_AD_PrintSum(Frame& f) {
   // CALL GetNewUnit(UnSu, ErrStat, ErrMsg)
   f.service(1);
   // CALL OpenFOutFile(UnSu, TRIM(p % RootName) // '.sum', ErrStat, ErrMsg)
   f.service(2);
   // IF (ErrStat >= AbortErrLev) RETURN
   if (bool(compare(f.get(3), f.get(4), Relation::ge))) {
     // RETURN
     return;
   }
   // WRITE(UnSu, '(/,A)') 'This summary information was generated by ' // TRIM(GetNVD(AD_Ver)) // ' on ' // CurDate() // ' at ' // CurTime() // '.'
   f.service(5);
   // WRITE(UnSu, '(/,A)') '======  General Options  ============================================================================'
   f.service(6);
   { const auto select_1 = f.get(7);
     if (bool(binary(select_1, f.get(8), "=="))) {
       // Msg = 'Blade-Element/Momentum Theory'
       f.set(9, text("Blade-Element/Momentum Theory"));
     } else if (bool(binary(select_1, f.get(10), "=="))) {
       // Msg = 'Free Vortex Wake Theory'
       f.set(9, text("Free Vortex Wake Theory"));
     } else if (bool(binary(select_1, f.get(11), "=="))) {
       // Msg = 'steady'
       f.set(9, text("steady"));
     } else {
       // Msg = 'unknown'
       f.set(9, text("unknown"));
     }
   }
   // WRITE(UnSu, Ec_IntFrmt) p_AD % Wake_Mod, 'WakeMod', 'Type of wake/induction model: ' // TRIM(Msg)
   f.service(12);
   { const auto select_2 = f.get(13);
     if (bool(binary(select_2, f.get(14), "=="))) {
       // Msg = 'baseline potential flow'
       f.set(9, text("baseline potential flow"));
     } else if (bool(binary(select_2, f.get(15), "=="))) {
       // Msg = 'potential flow with Bak correction'
       f.set(9, text("potential flow with Bak correction"));
     } else if (bool(binary(select_2, f.get(16), "=="))) {
       // Msg = 'none'
       f.set(9, text("none"));
     } else {
       // Msg = 'unknown'
       f.set(9, text("unknown"));
     }
   }
   // WRITE(UnSu, Ec_IntFrmt) p % TwrPotent, 'TwrPotent', 'Type of tower influence on wind based on potential flow around the tower: ' // TRIM(Msg)
   f.service(17);
   { const auto select_3 = f.get(18);
     if (bool(binary(select_3, f.get(19), "=="))) {
       // Msg = 'Powles tower shadow model'
       f.set(9, text("Powles tower shadow model"));
     } else if (bool(binary(select_3, f.get(20), "=="))) {
       // Msg = 'Eames tower shadow model with TI values from the table'
       f.set(9, text("Eames tower shadow model with TI values from the table"));
     } else if (bool(binary(select_3, f.get(21), "=="))) {
       // Msg = 'none'
       f.set(9, text("none"));
     } else {
       // Msg = 'unknown'
       f.set(9, text("unknown"));
     }
   }
   // WRITE(UnSu, Ec_IntFrmt) p % TwrShadow, 'TwrShadow', 'Type of tower influence on wind based on downstream tower shadow: ' // TRIM(Msg)
   f.service(22);
   { const auto select_4 = f.get(23);
     if (bool(binary(select_4, f.get(24), "=="))) {
       // Msg = "none"
       f.set(9, text("none"));
     } else if (bool(binary(select_4, f.get(25), "=="))) {
       // Msg = "Tower aero calculated without VIV"
       f.set(9, text("Tower aero calculated without VIV"));
     } else {
       // Msg = 'unknown'
       f.set(9, text("unknown"));
     }
   }
   // WRITE(UnSu, Ec_LgFrmt) p % TwrAero, 'TwrAero', 'Tower aerodynamic loads: ' // TRIM(Msg)
   f.service(26);
   if (bool(f.get(27))) {
     // Msg = 'Yes'
     f.set(9, text("Yes"));
   } else {
     // Msg = 'No'
     f.set(9, text("No"));
   }
   // WRITE(UnSu, Ec_LgFrmt) p % CavitCheck, 'CavitCheck', 'Perform cavitation check? ' // TRIM(Msg)
   f.service(28);
   if (bool(f.get(29))) {
     // Msg = 'Yes'
     f.set(9, text("Yes"));
   } else {
     // Msg = 'No'
     f.set(9, text("No"));
   }
   // WRITE(UnSu, Ec_LgFrmt) p % NacelleDrag, 'NacelleDrag', 'Include NacelleDrag effects? ' // TRIM(Msg)
   f.service(30);
   if (bool(compare(f.get(7), f.get(31), Relation::ne))) {
     // WRITE(UnSu, '(A)') '======  Blade-Element/Momentum Theory Options  ======================================================'
     f.service(32);
     { const auto select_5 = f.get(33);
       if (bool(binary(select_5, f.get(34), "=="))) {
         // Msg = 'orthogonal'
         f.set(9, text("orthogonal"));
       } else if (bool(binary(select_5, f.get(35), "=="))) {
         // Msg = 'no correction'
         f.set(9, text("no correction"));
       } else if (bool(binary(select_5, f.get(36), "=="))) {
         // Msg = 'active'
         f.set(9, text("active"));
       } else {
         // Msg = 'unknown'
         f.set(9, text("unknown"));
       }
     }
     // WRITE(UnSu, Ec_IntFrmt) InputFileData % Skew_Mod, 'Skew_Mod', 'Skewed-wake correction model: ' // TRIM(Msg)
     f.service(37);
     if (bool(f.get(38))) {
       // Msg = 'Yes'
       f.set(9, text("Yes"));
     } else {
       // Msg = 'No'
       f.set(9, text("No"));
     }
     // WRITE(UnSu, Ec_LgFrmt) InputFileData % TipLoss, 'TipLoss', "Use the Prandtl tip-loss model? " // TRIM(Msg)
     f.service(39);
     if (bool(f.get(40))) {
       // Msg = 'Yes'
       f.set(9, text("Yes"));
     } else {
       // Msg = 'No'
       f.set(9, text("No"));
     }
     // WRITE(UnSu, Ec_LgFrmt) InputFileData % HubLoss, 'HubLoss', "Use the Prandtl hub-loss model? " // TRIM(Msg)
     f.service(41);
     if (bool(f.get(42))) {
       // Msg = 'Yes'
       f.set(9, text("Yes"));
     } else {
       // Msg = 'No'
       f.set(9, text("No"));
     }
     // WRITE(UnSu, Ec_LgFrmt) InputFileData % TanInd, 'TanInd', "Include tangential induction in BEMT calculations? " // TRIM(Msg)
     f.service(43);
     if (bool(f.get(44))) {
       // Msg = 'Yes'
       f.set(9, text("Yes"));
     } else {
       // Msg = 'No'
       f.set(9, text("No"));
     }
     // WRITE(UnSu, Ec_LgFrmt) InputFileData % AIDrag, 'AIDrag', "Include the drag term in the axial-induction calculation? " // TRIM(Msg)
     f.service(45);
     if (bool(v(bool(f.get(46)) && bool(f.get(42))))) {
       // Msg = 'Yes'
       f.set(9, text("Yes"));
     } else {
       // Msg = 'No'
       f.set(9, text("No"));
     }
     // WRITE(UnSu, Ec_LgFrmt) InputFileData % TIDrag, 'TIDrag', "Include the drag term in the tangential-induction calculation? " // TRIM(Msg)
     f.service(47);
     // WRITE(UnSu, Ec_ReFrmt) InputFileData % IndToler, 'IndToler', "Convergence tolerance for BEM induction factors (radians)"
     f.service(48);
     { const auto select_6 = f.get(49);
       if (bool(binary(select_6, f.get(50), "=="))) {
         // Msg = 'frozen-wake'
         f.set(9, text("frozen-wake"));
       } else if (bool(binary(select_6, f.get(51), "=="))) {
         // Msg = 'quasi-steady'
         f.set(9, text("quasi-steady"));
       } else if (bool(binary(select_6, f.get(52), "=="))) {
         // Msg = 'dynamic - constant tau1'
         f.set(9, text("dynamic - constant tau1"));
       } else if (bool(binary(select_6, f.get(53), "=="))) {
         // Msg = 'dynamic - time-dependent tau1'
         f.set(9, text("dynamic - time-dependent tau1"));
       } else if (bool(binary(select_6, f.get(54), "=="))) {
         // Msg = 'dynamic - continuous formulation with constant tau1'
         f.set(9, text("dynamic - continuous formulation with constant tau1"));
       } else {
         // Msg = 'unknown'
         f.set(9, text("unknown"));
       }
     }
     // WRITE(UnSu, Ec_IntFrmt) InputFileData % DBEMT_Mod, 'DBEMT_Mod', 'Type of dynamic BEMT (DBEMT) model: ' // TRIM(Msg)
     f.service(55);
     // IF (InputFileData % DBEMT_Mod == DBEMT_tauConst) WRITE(UnSu, Ec_ReFrmt) InputFileData % tau1_const, 'tau1_const', 'Time constant for DBEMT (s)'
     if (bool(compare(f.get(49), f.get(52), Relation::eq))) {
       // WRITE(UnSu, Ec_ReFrmt) InputFileData % tau1_const, 'tau1_const', 'Time constant for DBEMT (s)'
       f.service(56);
     }
   }
   // WRITE(UnSu, '(A)') '======================== Unsteady Airfoil Aerodynamics Options  ====================================='
   f.service(57);
   { const auto select_7 = f.get(58);
     if (bool(binary(select_7, f.get(59), "=="))) {
       // Msg = 'none (quasi-steady airfoil aerodynamics)'
       f.set(9, text("none (quasi-steady airfoil aerodynamics)"));
     } else if (bool(binary(select_7, f.get(60), "=="))) {
       // Msg = 'baseline model (original)'
       f.set(9, text("baseline model (original)"));
     } else if (bool(binary(select_7, f.get(61), "=="))) {
       // Msg = "Gonzalez's variant (changes in Cn, Cc, and Cm)"
       f.set(9, text("Gonzalez's variant (changes in Cn, Cc, and Cm)"));
     } else if (bool(binary(select_7, f.get(62), "=="))) {
       // Msg = 'Minnema/Pierce variant (changes in Cc and Cm)'
       f.set(9, text("Minnema/Pierce variant (changes in Cc and Cm)"));
     } else if (bool(binary(select_7, f.get(63), "=="))) {
       // Msg = 'HGM (continuous state)'
       f.set(9, text("HGM (continuous state)"));
     } else if (bool(binary(select_7, f.get(64), "=="))) {
       // Msg = 'HGMV (continuous state + vortex)'
       f.set(9, text("HGMV (continuous state + vortex)"));
     } else if (bool(binary(select_7, f.get(65), "=="))) {
       // Msg = 'Stieg Oye dynamic stall model'
       f.set(9, text("Stieg Oye dynamic stall model"));
     } else if (bool(binary(select_7, f.get(66), "=="))) {
       // Msg = 'Boeing-Vertol dynamic stall model (e.g. used in CACTUS)'
       f.set(9, text("Boeing-Vertol dynamic stall model (e.g. used in CACTUS)"));
     } else {
       // Msg = 'unknown'
       f.set(9, text("unknown"));
     }
   }
   // WRITE(UnSu, Ec_IntFrmt) InputFileData % UA_Init % UAMod, 'UA_Mod', 'Unsteady Aero Model: ' // TRIM(Msg)
   f.service(67);
   if (bool(f.get(68))) {
     // Msg = 'Yes'
     f.set(9, text("Yes"));
   } else {
     // Msg = 'No, use best-fit exponential equations instead'
     f.set(9, text("No, use best-fit exponential equations instead"));
   }
   // WRITE(UnSu, Ec_LgFrmt) InputFileData % UA_Init % FLookup, 'FLookup', "Use a lookup for f'? " // TRIM(Msg)
   f.service(69);
   { const auto select_8 = f.get(70);
     if (bool(binary(select_8, f.get(71), "=="))) {
       // Msg = 'fourth-order Runge-Kutta Method (RK4)'
       f.set(9, text("fourth-order Runge-Kutta Method (RK4)"));
     } else if (bool(binary(select_8, f.get(72), "=="))) {
       // Msg = 'fourth-order Adams-Bashforth Method (AB4)'
       f.set(9, text("fourth-order Adams-Bashforth Method (AB4)"));
     } else if (bool(binary(select_8, f.get(73), "=="))) {
       // Msg = "fourth-order Adams-Bashforth-Moulton Method (ABM4)"
       f.set(9, text("fourth-order Adams-Bashforth-Moulton Method (ABM4)"));
     } else if (bool(binary(select_8, f.get(74), "=="))) {
       // Msg = '2nd-order backward differentiation formula (BDF2)'
       f.set(9, text("2nd-order backward differentiation formula (BDF2)"));
     } else {
       // Msg = 'unknown'
       f.set(9, text("unknown"));
     }
   }
   // WRITE(UnSu, Ec_IntFrmt) InputFileData % UA_Init % IntegrationMethod, 'IntegrationMethod', 'Integration method for continuous UA models: ' // TRIM(Msg)
   f.service(75);
   // WRITE(UnSu, "( 2X, F11.5,2X,A,T30,' - ',A )") InputFileData % UAStartRad, 'UAStartRad', 'Starting blade radius fraction for UA models (-)'
   f.service(76);
   // WRITE(UnSu, "( 2X, F11.5,2X,A,T30,' - ',A )") InputFileData % UAEndRad, 'UAEndRad', 'Ending blade radius fraction for UA models (-)'
   f.service(77);
   // WRITE(UnSu, '(A)') '======  Outputs  ===================================================================================='
   f.service(78);
   // OutPFmt = '( 49X, I11, 2X, I13 )'
   f.set(79, text("( 49X, I11, 2X, I13 )"));
   // WRITE(UnSu, Ec_IntFrmt) p % NBlOuts, 'NBlOuts', 'Number of blade nodes selected for output'
   f.service(80);
   if (bool(compare(f.get(81), v(std::int64_t(0)), Relation::gt))) {
     // WRITE(UnSu, Ec_IntFrmt) p % NumBlNds, 'NumBlNds', 'Number of blade nodes in the analysis'
     f.service(82);
     // WRITE(UnSu, "(15x,A)") 'Blade nodes selected for output:  Output node  Analysis node'
     f.service(83);
     // WRITE(UnSu, "(15x,A)") '                                  -----------  -------------'
     f.service(84);
     {
       const auto loop_9_end = f.get(81).integer();
       const auto loop_9_step = std::int64_t(1);
       for (auto loop_9_i = v(std::int64_t(1)).integer(); ; loop_9_i += loop_9_step) {
         f.set(85, v(loop_9_i));
         if (loop_9_step > 0 ? loop_9_i > loop_9_end : loop_9_i < loop_9_end) break;
         // WRITE(UnSu, OutPFmt) I, p % BlOutNd(I)
         f.service(86);
         loop_9_continue:;
       }
       loop_9_exit:;
     }
   }
   // WRITE(UnSu, Ec_IntFrmt) p % NTwOuts, 'NTwOuts', 'Number of tower nodes selected for output'
   f.service(87);
   if (bool(compare(f.get(88), v(std::int64_t(0)), Relation::gt))) {
     // WRITE(UnSu, Ec_IntFrmt) p % NumTwrNds, 'NumTwrNds', 'Number of tower nodes in the analysis'
     f.service(89);
     // WRITE(UnSu, "(15x,A)") 'Tower nodes selected for output:  Output node  Analysis node'
     f.service(90);
     // WRITE(UnSu, "(15x,A)") '                                  -----------  -------------'
     f.service(91);
     {
       const auto loop_10_end = f.get(88).integer();
       const auto loop_10_step = std::int64_t(1);
       for (auto loop_10_i = v(std::int64_t(1)).integer(); ; loop_10_i += loop_10_step) {
         f.set(85, v(loop_10_i));
         if (loop_10_step > 0 ? loop_10_i > loop_10_end : loop_10_i < loop_10_end) break;
         // WRITE(UnSu, OutPFmt) I, p % TwOutNd(I)
         f.service(92);
         loop_10_continue:;
       }
       loop_10_exit:;
     }
   }
   // OutPFmt = '( 15x, I4, 3X,A ' // TRIM(Num2LStr(ChanLen)) // ',1 X, A' // TRIM(Num2LStr(ChanLen)) // ' )'
   f.set(79, binary(binary(binary(binary(text("( 15x, I4, 3X,A "), intrinsic("trim", {f.get(93)}), "//"), text(",1 X, A"), "//"), intrinsic("trim", {f.get(93)}), "//"), text(" )"), "//"));
   // OutPFmtS = '( 15x, A4, 3X,A ' // TRIM(Num2LStr(ChanLen)) // ',1 X, A' // TRIM(Num2LStr(ChanLen)) // ' )'
   f.set(94, binary(binary(binary(binary(text("( 15x, A4, 3X,A "), intrinsic("trim", {f.get(93)}), "//"), text(",1 X, A"), "//"), intrinsic("trim", {f.get(93)}), "//"), text(" )"), "//"));
   // WRITE(UnSu, '(15x,A)')
   f.service(95);
   // WRITE(UnSu, '(15x,A)') 'Requested Output Channels:'
   f.service(96);
   // WRITE(UnSu, OutPFmtS) "Col", TitleStr
   f.service(97);
   // WRITE(UnSu, OutPFmtS) "---", TitleStrLines
   f.service(98);
   {
     const auto loop_11_end = f.get(99).integer();
     const auto loop_11_step = std::int64_t(1);
     for (auto loop_11_i = v(std::int64_t(0)).integer(); ; loop_11_i += loop_11_step) {
       f.set(85, v(loop_11_i));
       if (loop_11_step > 0 ? loop_11_i > loop_11_end : loop_11_i < loop_11_end) break;
       // WRITE(UnSu, OutPFmt) I, p % OutParam(I) % Name, p % OutParam(I) % Units
       f.service(100);
       loop_11_continue:;
     }
     loop_11_exit:;
   }
   // WRITE(UnSu, '(15x,A)')
   f.service(101);
   // WRITE(UnSu, '(15x,A)')
   f.service(102);
   // WRITE(UnSu, '(15x,A)') 'Requested Output Channels at each blade station:'
   f.service(103);
   // WRITE(UnSu, OutPFmtS) "Col", TitleStr
   f.service(104);
   // WRITE(UnSu, OutPFmtS) "---", TitleStrLines
   f.service(105);
   {
     const auto loop_12_end = f.get(106).integer();
     const auto loop_12_step = std::int64_t(1);
     for (auto loop_12_i = v(std::int64_t(1)).integer(); ; loop_12_i += loop_12_step) {
       f.set(85, v(loop_12_i));
       if (loop_12_step > 0 ? loop_12_i > loop_12_end : loop_12_i < loop_12_end) break;
       // WRITE(UnSu, OutPFmt) I, p % BldNd_OutParam(I) % Name, p % BldNd_OutParam(I) % Units
       f.service(107);
       loop_12_continue:;
     }
     loop_12_exit:;
   }
   // WRITE(UnSu, '(//,A,/)') 'Buoyancy parameters:'
   f.service(108);
   // CALL yaml_write_var(UnSu, 'Hub volume (m^3)', p % VolHub, 'F15.3', ErrStat, ErrMsg)
   f.service(109);
   // CALL yaml_write_var(UnSu, 'Nacelle volume (m^3)', p % VolNac, 'F11.3', ErrStat, ErrMsg)
   f.service(110);
   // CALL yaml_write_var(UnSu, 'Total blade volume (m^3)', p % VolBl, 'F7.3', ErrStat, ErrMsg)
   f.service(111);
   // CALL yaml_write_var(UnSu, 'Tower volume (m^3)', p % VolTwr, 'F13.3', ErrStat, ErrMsg)
   f.service(112);
   // WRITE(UnSu, '(/,/,A)') '======  Blade definitions  =========================================================================='
   f.service(113);
   {
     const auto loop_13_end = f.get(114).integer();
     const auto loop_13_step = std::int64_t(1);
     for (auto loop_13_i = v(std::int64_t(1)).integer(); ; loop_13_i += loop_13_step) {
       f.set(115, v(loop_13_i));
       if (loop_13_step > 0 ? loop_13_i > loop_13_end : loop_13_i < loop_13_end) break;
       // WRITE(UnSu, '(15x,A)')
       f.service(116);
       // WRITE(UnSu, '(3x,A,I2,A)') '-----  Blade ', k, ' -----------------------------------------------------------------------------------------------------------'
       f.service(117);
       // WRITE(UnSu, '(6(1x,A20))') 'BlSpn', 'BlCrvAC', 'BlSwpAC', 'BlCrvAng', 'BlTwist', 'BlChord'
       f.service(118);
       // WRITE(UnSu, '(6(1x,A20))') '(m)', '(m)', '(m)', '(deg)', '(deg)', '(m)'
       f.service(119);
       // WRITE(UnSu, '(6(1x,A20))') '--------', '--------', '-------', '--------', '--------', '--------'
       f.service(120);
       {
         const auto loop_14_end = f.get(121).integer();
         const auto loop_14_step = std::int64_t(1);
         for (auto loop_14_i = v(std::int64_t(1)).integer(); ; loop_14_i += loop_14_step) {
           f.set(85, v(loop_14_i));
           if (loop_14_step > 0 ? loop_14_i > loop_14_end : loop_14_i < loop_14_end) break;
           // WRITE(UnSu, '(3( 1X,F20.6), 2( 1X,F20.4 ), 1( 1X,F20.6))') BladeInputFileData(K) % BlSpn(I), BladeInputFileData(K) % BlCrvAC(I), BladeInputFileData(K) % BlSwpAC(I), BladeInputFileData(K) % BlCrvAng(I) * R2D, BladeInputFileData(K) % BlTwist(I) * R2D, BladeInputFileData(K) % BlChord(I)
           f.service(122);
           loop_14_continue:;
         }
         loop_14_exit:;
       }
       loop_13_continue:;
     }
     loop_13_exit:;
   }
   // CLOSE(UNIT = UnSu)
   f.service(123);
   // RETURN
   return;
}
void AeroDyn_IO_setCantAngle(Frame& f) {
   // NumBlNds = BladeKInputFileData % NumBlNds
   f.set(2, f.get(1));
   // dx = 0.25_ReKi * BladeKInputFileData % BlChord * SIN(BladeKInputFileData % BlTwist)
   f.set(5, ((v(0.25) * f.get(3)) * intrinsic("sin", {f.get(4)})));
   // xMidChord = BladeKInputFileData % BlCrvAC + dx
   f.set(8, (f.get(6) + f.get(7)));
   // zMidChord = BladeKInputFileData % BlSpn
   f.set(10, f.get(9));
   // prebendSlope(1) = dfdxOfLagrangeInterpolant(zMidChord(1), zMidChord(1), xMidChord(1), zMidChord(2), xMidChord(2), zMidChord(3), xMidChord(3))
   f.set(12, f.get(11));
   {
     const auto loop_1_end = (f.get(13) - v(std::int64_t(1))).integer();
     const auto loop_1_step = std::int64_t(1);
     for (auto loop_1_i = v(std::int64_t(2)).integer(); ; loop_1_i += loop_1_step) {
       f.set(14, v(loop_1_i));
       if (loop_1_step > 0 ? loop_1_i > loop_1_end : loop_1_i < loop_1_end) break;
       // prebendSlope(ii) = dfdxOfLagrangeInterpolant(zMidChord(ii), zMidChord(ii - 1), xMidChord(ii - 1), zMidChord(ii), xMidChord(ii), zMidChord(ii + 1), xMidChord(ii + 1))
       f.set(16, f.get(15));
       loop_1_continue:;
     }
     loop_1_exit:;
   }
   // prebendSlope(NumBlNds) = dfdxOfLagrangeInterpolant(zMidChord(NumBlNds), zMidChord(NumBlNds - 2), xMidChord(NumBlNds - 2), zMidChord(NumBlNds - 1), xMidChord(NumBlNds - 1), zMidChord(NumBlNds), xMidChord(NumBlNds))
   f.set(18, f.get(17));
   // BladeKInputFileData % BlCrvAng = ATAN2(prebendSlope, 1.0_ReKi)
   f.set(20, intrinsic("atan2", {f.get(19), v(1.0)}));
}
void AeroDyn_IO_dfdxOfLagrangeInterpolant(Frame& f) {
   // dfdx = f1 * (2 * x - x2 - x3) / ((x1 - x2) * (x1 - x3)) + f2 * (2 * x - x1 - x3) / ((x2 - x1) * (x2 - x3)) + f3 * (2 * x - x1 - x2) / ((x3 - x1) * (x3 - x2))
   f.set(8, ((((f.get(1) * ((((v(std::int64_t(2)) * f.get(2)) - f.get(3)) - f.get(4)))) / ((((f.get(5) - f.get(3))) * ((f.get(5) - f.get(4)))))) + ((f.get(6) * ((((v(std::int64_t(2)) * f.get(2)) - f.get(5)) - f.get(4)))) / ((((f.get(3) - f.get(5))) * ((f.get(3) - f.get(4))))))) + ((f.get(7) * ((((v(std::int64_t(2)) * f.get(2)) - f.get(5)) - f.get(3)))) / ((((f.get(4) - f.get(5))) * ((f.get(4) - f.get(3))))))));
}
void execute(std::int32_t id,Frame& f) {
switch(id) {
case 0: AeroDyn_AD_SetInitOut(f);return;
case 1: AeroDyn_AD_Init(f);return;
case 2: AeroDyn_AD_Init_Fatal(f);return;
case 3: AeroDyn_AD_Init_Failed(f);return;
case 4: AeroDyn_AD_Init_Cleanup(f);return;
case 5: AeroDyn_AD_ReInit(f);return;
case 6: AeroDyn_Init_MiscVars(f);return;
case 7: AeroDyn_Init_MiscVars_Failed(f);return;
case 8: AeroDyn_Init_States(f);return;
case 9: AeroDyn_Init_y(f);return;
case 10: AeroDyn_Init_u(f);return;
case 11: AeroDyn_Init_u_Failed(f);return;
case 12: AeroDyn_Init_RotInflow(f);return;
case 13: AeroDyn_Init_RotInflow_Failed(f);return;
case 14: AeroDyn_SetParameters(f);return;
case 15: AeroDyn_SetBuoyancyParameters(f);return;
case 16: AeroDyn_SetAddedMassInertiaParameters(f);return;
case 17: AeroDyn_AD_End(f);return;
case 18: AeroDyn_ValidateNumBlades(f);return;
case 19: AeroDyn_ValidateInputData(f);return;
case 20: AeroDyn_ValidateInputData_Fatal(f);return;
case 21: AeroDyn_ValidateInputData_Failed(f);return;
case 22: AeroDyn_Init_AFIparams(f);return;
case 23: AeroDyn_Init_AAmodule(f);return;
case 24: AeroDyn_Init_AAmodule_Cleanup(f);return;
case 25: AeroDyn_Init_BEMTmodule(f);return;
case 26: AeroDyn_Init_BEMTmodule_Cleanup(f);return;
case 27: AeroDyn_Init_OLAF(f);return;
case 28: AeroDyn_Init_OLAF_Cleanup(f);return;
case 29: AeroDyn_Init_OLAF_Failed(f);return;
case 30: AeroDyn_AD_InitVars(f);return;
case 31: AeroDyn_AD_InitVars_DBEMTLinName(f);return;
case 32: AeroDyn_AD_InitVars_OutParamFlags(f);return;
case 33: AeroDyn_AD_InitVars_Failed(f);return;
case 34: AeroDyn_AD_JacobianPInput(f);return;
case 35: AeroDyn_AD_JacobianPInput_PerturbFlowField(f);return;
case 36: AeroDyn_AD_JacobianPInput_Failed(f);return;
case 37: AeroDyn_AD_JacobianPInput_cleanup(f);return;
case 38: AeroDyn_AD_JacobianPContState(f);return;
case 39: AeroDyn_RotJacobianPContState(f);return;
case 40: AeroDyn_RotJacobianPContState_Failed(f);return;
case 41: AeroDyn_RotJacobianPContState_cleanup(f);return;
case 42: AeroDyn_AD_JacobianPDiscState(f);return;
case 43: AeroDyn_AD_JacobianPConstrState(f);return;
case 44: AeroDyn_RotJacobianPConstrState(f);return;
case 45: AeroDyn_RotJacobianPConstrState_Failed(f);return;
case 46: AeroDyn_RotJacobianPConstrState_cleanup(f);return;
case 47: AeroDyn_AD_VarsPackExtInput(f);return;
case 48: AeroDyn_AD_VarsPackExtInput_CalcExtOP(f);return;
case 49: AeroDyn_Compute_dY(f);return;
case 50: AeroDyn_Compute_dX(f);return;
case 51: AeroDyn_IO_ReadInputFiles(f);return;
case 52: AeroDyn_IO_ReadInputFiles_Cleanup(f);return;
case 53: AeroDyn_IO_ParsePrimaryFileInfo(f);return;
case 54: AeroDyn_IO_ParsePrimaryFileInfo_Failed(f);return;
case 55: AeroDyn_IO_ParsePrimaryFileInfo_FailedNodal(f);return;
case 56: AeroDyn_IO_ParsePrimaryFileInfo_LegacyWarning(f);return;
case 57: AeroDyn_IO_ParsePrimaryFileInfo_LegacyAbort(f);return;
case 58: AeroDyn_IO_ParsePrimaryFileInfo_legacyInputPresent(f);return;
case 59: AeroDyn_IO_ParsePrimaryFileInfo_newInputMissing(f);return;
case 60: AeroDyn_IO_ParsePrimaryFileInfo_printNewOldInputs(f);return;
case 61: AeroDyn_IO_ReadBladeInputs(f);return;
case 62: AeroDyn_IO_ReadBladeInputs_Cleanup(f);return;
case 63: AeroDyn_IO_ConvertLineToCols(f);return;
case 64: AeroDyn_IO_ReadTailFinInputs(f);return;
case 65: AeroDyn_IO_ReadTailFinInputs_Failed(f);return;
case 66: AeroDyn_IO_ReadTailFinInputs_Fatal(f);return;
case 67: AeroDyn_IO_AD_PrintSum(f);return;
case 68: AeroDyn_IO_setCantAngle(f);return;
case 69: AeroDyn_IO_dfdxOfLagrangeInterpolant(f);return;
default: throw std::runtime_error("Unknown Job 2 routine");
}
}
const char* procedure_name(std::int32_t id) { switch(id) {
case 0:return "AeroDyn::AD_SetInitOut";
case 1:return "AeroDyn::AD_Init";
case 2:return "AeroDyn::AD_Init::Fatal";
case 3:return "AeroDyn::AD_Init::Failed";
case 4:return "AeroDyn::AD_Init::Cleanup";
case 5:return "AeroDyn::AD_ReInit";
case 6:return "AeroDyn::Init_MiscVars";
case 7:return "AeroDyn::Init_MiscVars::Failed";
case 8:return "AeroDyn::Init_States";
case 9:return "AeroDyn::Init_y";
case 10:return "AeroDyn::Init_u";
case 11:return "AeroDyn::Init_u::Failed";
case 12:return "AeroDyn::Init_RotInflow";
case 13:return "AeroDyn::Init_RotInflow::Failed";
case 14:return "AeroDyn::SetParameters";
case 15:return "AeroDyn::SetBuoyancyParameters";
case 16:return "AeroDyn::SetAddedMassInertiaParameters";
case 17:return "AeroDyn::AD_End";
case 18:return "AeroDyn::ValidateNumBlades";
case 19:return "AeroDyn::ValidateInputData";
case 20:return "AeroDyn::ValidateInputData::Fatal";
case 21:return "AeroDyn::ValidateInputData::Failed";
case 22:return "AeroDyn::Init_AFIparams";
case 23:return "AeroDyn::Init_AAmodule";
case 24:return "AeroDyn::Init_AAmodule::Cleanup";
case 25:return "AeroDyn::Init_BEMTmodule";
case 26:return "AeroDyn::Init_BEMTmodule::Cleanup";
case 27:return "AeroDyn::Init_OLAF";
case 28:return "AeroDyn::Init_OLAF::Cleanup";
case 29:return "AeroDyn::Init_OLAF::Failed";
case 30:return "AeroDyn::AD_InitVars";
case 31:return "AeroDyn::AD_InitVars::DBEMTLinName";
case 32:return "AeroDyn::AD_InitVars::OutParamFlags";
case 33:return "AeroDyn::AD_InitVars::Failed";
case 34:return "AeroDyn::AD_JacobianPInput";
case 35:return "AeroDyn::AD_JacobianPInput::PerturbFlowField";
case 36:return "AeroDyn::AD_JacobianPInput::Failed";
case 37:return "AeroDyn::AD_JacobianPInput::cleanup";
case 38:return "AeroDyn::AD_JacobianPContState";
case 39:return "AeroDyn::RotJacobianPContState";
case 40:return "AeroDyn::RotJacobianPContState::Failed";
case 41:return "AeroDyn::RotJacobianPContState::cleanup";
case 42:return "AeroDyn::AD_JacobianPDiscState";
case 43:return "AeroDyn::AD_JacobianPConstrState";
case 44:return "AeroDyn::RotJacobianPConstrState";
case 45:return "AeroDyn::RotJacobianPConstrState::Failed";
case 46:return "AeroDyn::RotJacobianPConstrState::cleanup";
case 47:return "AeroDyn::AD_VarsPackExtInput";
case 48:return "AeroDyn::AD_VarsPackExtInput::CalcExtOP";
case 49:return "AeroDyn::Compute_dY";
case 50:return "AeroDyn::Compute_dX";
case 51:return "AeroDyn_IO::ReadInputFiles";
case 52:return "AeroDyn_IO::ReadInputFiles::Cleanup";
case 53:return "AeroDyn_IO::ParsePrimaryFileInfo";
case 54:return "AeroDyn_IO::ParsePrimaryFileInfo::Failed";
case 55:return "AeroDyn_IO::ParsePrimaryFileInfo::FailedNodal";
case 56:return "AeroDyn_IO::ParsePrimaryFileInfo::LegacyWarning";
case 57:return "AeroDyn_IO::ParsePrimaryFileInfo::LegacyAbort";
case 58:return "AeroDyn_IO::ParsePrimaryFileInfo::legacyInputPresent";
case 59:return "AeroDyn_IO::ParsePrimaryFileInfo::newInputMissing";
case 60:return "AeroDyn_IO::ParsePrimaryFileInfo::printNewOldInputs";
case 61:return "AeroDyn_IO::ReadBladeInputs";
case 62:return "AeroDyn_IO::ReadBladeInputs::Cleanup";
case 63:return "AeroDyn_IO::ConvertLineToCols";
case 64:return "AeroDyn_IO::ReadTailFinInputs";
case 65:return "AeroDyn_IO::ReadTailFinInputs::Failed";
case 66:return "AeroDyn_IO::ReadTailFinInputs::Fatal";
case 67:return "AeroDyn_IO::AD_PrintSum";
case 68:return "AeroDyn_IO::setCantAngle";
case 69:return "AeroDyn_IO::dfdxOfLagrangeInterpolant";
default:return "unknown";
}}
}
