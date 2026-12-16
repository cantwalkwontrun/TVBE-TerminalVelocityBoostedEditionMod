@echo off
setlocal
pushd "%~dp0" || exit /b 1
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /LD /W3 /DUNICODE /D_UNICODE tv.cpp /link /DEF:tv.def /out:xinput1_3.dll user32.lib shell32.lib xinput.lib bcrypt.lib windowsapp.lib
set "result=%errorlevel%"
popd
exit /b %result%
