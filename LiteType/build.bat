@if %TEMP%==1 goto gomake
@set TEMP=1
@set PATH=..\xMake;%PATH%

@if "%VS71COMNTOOLS%"=="" goto no_VSINSTALLDIR
@call "%VS71COMNTOOLS%vsvars32.bat"

:no_VSINSTALLDIR
:gomake
@..\xMake\make.exe %*
