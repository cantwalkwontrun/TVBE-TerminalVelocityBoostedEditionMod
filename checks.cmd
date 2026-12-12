@echo off
setlocal
pushd "%~dp0" || exit /b 1
cl /nologo /std:c++17 /utf-8 /EHsc /O2 /MT /W3 /DNDEBUG /DUNICODE /D_UNICODE checks.cpp /link user32.lib shell32.lib xinput.lib bcrypt.lib winmm.lib && checks.exe
set "result=%errorlevel%"
popd
exit /b %result%
