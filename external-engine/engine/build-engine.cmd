@echo off
rem Builds YaneuraOu (the shallow clone in .\YaneuraOu) as the SFNN edition that
rem TsuyouraOu 11 Mini needs: architecture SFNN_ka2_4096_8_64_progress8, x64 AVX2 +
rem BMI2, tournament settings, static CRT. This mirrors the source list and defines
rem of YaneuraOu's own Makefile for an SFNN edition; only the compiler differs.
setlocal
set ARCH=SFNN_ka2_4096_8_64_progress8
set SRC=%~dp0YaneuraOu\source
set OUT=%~dp0out
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist "%OUT%\obj" mkdir "%OUT%\obj"

rem The Makefile generates the architecture header with YaneuraOu's own script.
python -E -s "%~dp0YaneuraOu\tools\build\nnue_arch_gen.py" %ARCH% "%SRC%\nnue\architectures" || exit /b 1

cd /d "%SRC%"
set FILES=main.cpp types.cpp attacks.cpp bitboard.cpp misc.cpp movegen.cpp position.cpp usi.cpp usioption.cpp thread.cpp tt.cpp movepick.cpp timeman.cpp memory.cpp engine.cpp score.cpp benchmark.cpp tune.cpp book\book.cpp book\apery_book.cpp book\policybook.cpp extra\bitop.cpp extra\generic_thread.cpp extra\tools.cpp extra\system_io.cpp extra\parser.cpp extra\long_effect.cpp extra\sfen_packer.cpp mate\mate.cpp mate\mate1ply_without_effect.cpp mate\mate1ply_with_effect.cpp mate\mate_solver.cpp evaluate.cpp eval\material\evaluate_material.cpp testcmd\unit_test.cpp testcmd\position_test.cpp testcmd\mate_test_cmd.cpp testcmd\normal_test_cmd.cpp book\makebook.cpp book\makebook2025.cpp nnue\network.cpp nnue\nnue_test_command.cpp nnue\features\k.cpp nnue\features\p.cpp nnue\features\a2.cpp nnue\features\half_kp.cpp nnue\features\half_ka1.cpp nnue\features\half_ka_hm1.cpp nnue\features\half_ka2.cpp nnue\features\half_ka_hm2.cpp nnue\features\half_kp_vm.cpp nnue\features\half_relative_kp.cpp nnue\features\half_kpe9.cpp nnue\features\pe9.cpp engine\yaneuraou-engine\yaneuraou-engine.cpp engine\yaneuraou-engine\qsearch_psv.cpp engine\yaneuraou-engine\yaneuraou-search.cpp

cl /nologo /std:c++17 /utf-8 /O2 /Oi /GL /MT /EHsc /GR /W0 /MP /arch:AVX2 ^
  /DNDEBUG /D_CONSOLE /DUNICODE /D_UNICODE /DUSE_AVX2 /DUSE_BMI2 /DFOR_TOURNAMENT ^
  /DYANEURAOU_ENGINE_SFNN "/DNNUE_ARCHITECTURE_HEADER=\"architectures/%ARCH%.h\"" ^
  /c /Fo"%OUT%\obj\\" %FILES% || exit /b 1
:link
link /nologo /LTCG /OUT:"%OUT%\YaneuraOu-kenzan.exe" "%OUT%\obj\*.obj" kernel32.lib user32.lib advapi32.lib shell32.lib || exit /b 1
echo built %OUT%\YaneuraOu-kenzan.exe
