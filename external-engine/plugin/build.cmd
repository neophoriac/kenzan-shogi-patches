@echo off
rem Builds the Kenzan Shogi engine plugin (out\kenzan-shogi-engine.asi), its
rem tests (out\plugin-tests.exe), the tests' stand-in USI engine
rem (out\fake-usi-engine.exe) and the end-to-end check (out\plugin-e2e.exe) with
rem Visual Studio 2022's x64 compiler and the static CRT.
rem   build.cmd              build everything
rem   build.cmd test [name]  build, run the tests (those whose name contains [name]),
rem                          then the end-to-end check with the real engine
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
cd /d "%~dp0"
for %%D in (out\obj out\testobj out\fakeobj out\e2eobj) do if not exist %%D mkdir %%D
set FLAGS=/nologo /std:c++17 /O2 /MT /EHsc /W4 /permissive- /utf-8 /DWIN32_LEAN_AND_MEAN /DNOMINMAX
set CORE=src\guest_memory.cpp src\kenzan_board.cpp src\mailbox.cpp src\usi_engine.cpp src\engine_service.cpp src\settings.cpp src\plugin_log.cpp
set ENGINE=%~dp0..\engine\out\YaneuraOu-kenzan.exe

cl %FLAGS% /Fo:out\fakeobj\ tests\fake\fake_usi_engine.cpp /Fe:out\fake-usi-engine.exe || exit /b 1
cl %FLAGS% /Fo:out\testobj\ %CORE% tests\*.cpp /Fe:out\plugin-tests.exe || exit /b 1
cl %FLAGS% /LD /Fo:out\obj\ %CORE% src\plugin_main.cpp /link /OUT:out\kenzan-shogi-engine.asi || exit /b 1
cl %FLAGS% /Fo:out\e2eobj\ tests\e2e\plugin_e2e.cpp src\kenzan_board.cpp /Fe:out\plugin-e2e.exe || exit /b 1
if /i not "%1"=="test" exit /b 0
out\plugin-tests.exe %2 || exit /b 1
if exist "%ENGINE%" out\plugin-e2e.exe out\kenzan-shogi-engine.asi "%ENGINE%"
