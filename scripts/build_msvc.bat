@echo off
setlocal
set "MSVC=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.52.37025"
set "SDK=C:\Program Files (x86)\Windows Kits\10"
set "SDKVER=10.0.26100.0"
set "PATH=%MSVC%\bin\Hostx64\x64;%PATH%"
set "INCLUDE=%MSVC%\include;%SDK%\Include\%SDKVER%\ucrt;%SDK%\Include\%SDKVER%\shared;%SDK%\Include\%SDKVER%\um;%SDK%\Include\%SDKVER%\winrt;%SDK%\Include\%SDKVER%\cppwinrt"
set "LIB=%MSVC%\lib\x64;%SDK%\Lib\%SDKVER%\ucrt\x64;%SDK%\Lib\%SDKVER%\um\x64"
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
pushd "%ROOT%"
if not exist build\msvc mkdir build\msvc
"%SDK%\bin\%SDKVER%\x64\rc.exe" /nologo /I resources /fo build\DesktopPet.res resources\DesktopPet.rc
if errorlevel 1 (popd & exit /b 3)
cl /nologo /utf-8 /W4 /O2 /EHsc /std:c++17 /DUNICODE /D_UNICODE /Iinclude /c src\main.cpp src\UiScale.cpp src\DesktopPet.cpp src\Win32LayeredWindow.cpp src\VectorPetRenderer.cpp src\ImagePetRenderer.cpp src\QuickPanelUi.cpp src\QuickPanel.cpp src\PluginHost.cpp src\Plugins.cpp src\PetProfile.cpp src\PetSettings.cpp src\InputBox.cpp /Fobuild\msvc\
if errorlevel 1 (popd & exit /b 1)
link /nologo /SUBSYSTEM:WINDOWS /OUT:DesktopPet.exe build\msvc\main.obj build\msvc\UiScale.obj build\msvc\DesktopPet.obj build\msvc\Win32LayeredWindow.obj build\msvc\VectorPetRenderer.obj build\msvc\ImagePetRenderer.obj build\msvc\QuickPanelUi.obj build\msvc\QuickPanel.obj build\msvc\PluginHost.obj build\msvc\Plugins.obj build\msvc\PetProfile.obj build\msvc\PetSettings.obj build\msvc\InputBox.obj build\DesktopPet.res gdiplus.lib user32.lib gdi32.lib shell32.lib advapi32.lib winhttp.lib
if errorlevel 1 (popd & exit /b 2)
popd
echo BUILD_OK
