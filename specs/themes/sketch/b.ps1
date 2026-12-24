param($name)
$PSStyle.OutputRendering="PlainText"
$S='C:\Users\manga\AppData\Local\Temp\claude\s\648439972691\scratchpad\sketch'; $R='H:\old_drive\dev\TrackWerk\.claude\worktrees\ui-redesign\source'
$vc=& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -products * -latest -property installationPath
$libs=(Get-ChildItem "$R\build-checks" -Recurse -Filter *.lib | Where-Object {$_.FullName -match '\\Release\\' -and $_.Name -notmatch '-check'} | ForEach-Object {"`"$($_.FullName)`""}) -join ' '
"/nologo /std:c++17 /O2 /MD /EHsc /utf-8 /I`"$R\native`" `"$S\$name.cpp`" /Fe`"$S\$name.exe`" /Fo`"$S\$name.obj`" /link $libs shell32.lib ole32.lib user32.lib advapi32.lib" | Set-Content "$S\$name.rsp"
cmd /c "`"$vc\VC\Auxiliary\Build\vcvars64.bat`" >nul && cl @`"$S\$name.rsp`"" 2>&1 | Select-String 'error|fatal|LNK' | Select-Object -First 15
& "$S\$name.exe" $S; "exit $LASTEXITCODE"
