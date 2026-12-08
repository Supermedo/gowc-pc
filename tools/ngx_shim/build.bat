@echo off
rem SuperMedo God of War Collection PC: builds gowc_ngx.dll (the MSVC shim around NVIDIA NGX / DLSS)
rem into tools\ngx_shim\bin. Needs Visual Studio 2022 Build Tools (or "18") with the x64 C++ tools.
rem Run it from any folder.
setlocal
set ROOT=%~dp0..\..
set VCV=
for %%v in (2022 18) do for %%e in (BuildTools Community Professional Enterprise) do (
    if not defined VCV if exist "C:\Program Files (x86)\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat" set "VCV=C:\Program Files (x86)\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat"
    if not defined VCV if exist "C:\Program Files\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat" set "VCV=C:\Program Files\Microsoft Visual Studio\%%v\%%e\VC\Auxiliary\Build\vcvars64.bat"
)
if not defined VCV (echo no Visual Studio x64 C++ tools found & exit /b 1)
call "%VCV%" >nul || exit /b 1
if not exist "%ROOT%\tools\ngx_shim\bin" mkdir "%ROOT%\tools\ngx_shim\bin"
if not exist "%ROOT%\tools\ngx_shim\obj" mkdir "%ROOT%\tools\ngx_shim\obj"
cl /nologo /O2 /MD /EHsc /std:c++17 /W3 /DNDEBUG /I "%ROOT%\third_party\dlss\include" ^
   /Fo"%ROOT%\tools\ngx_shim\obj\\" "%ROOT%\tools\ngx_shim\gowc_ngx.cpp" ^
   /LD /link /NOLOGO /OUT:"%ROOT%\tools\ngx_shim\bin\gowc_ngx.dll" /IMPLIB:"%ROOT%\tools\ngx_shim\obj\gowc_ngx.lib" ^
   "%ROOT%\third_party\dlss\lib\nvsdk_ngx_d.lib" d3d12.lib advapi32.lib user32.lib version.lib
if errorlevel 1 exit /b 1
echo built %ROOT%\tools\ngx_shim\bin\gowc_ngx.dll
