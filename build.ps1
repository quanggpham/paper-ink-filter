param([ValidateSet('app', 'test')][string]$Target = 'app')
$ErrorActionPreference = 'Stop'

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vcvars = "$(& $vswhere -products * -latest -property installationPath)\VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path $vcvars)) { throw 'MSVC not found' }
$env:PATH += ";${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"  # vcvars calls vswhere itself

$name, $sources = switch ($Target) {
    'app' { 'eink', 'src\*.cpp' }
    'test' { 'tests', ('tests\tests.cpp ' + ((Get-ChildItem "$PSScriptRoot\src\*.cpp" -ErrorAction SilentlyContinue |
                    Where-Object Name -ne 'main.cpp' | ForEach-Object { "src\$($_.Name)" }) -join ' ')) }
}
$flags = '/nologo /std:c++20 /utf-8 /W4 /WX /O1 /MT /EHsc /DUNICODE /D_UNICODE'
$libs = 'user32.lib gdi32.lib shell32.lib comctl32.lib Magnification.lib'

New-Item -ItemType Directory -Force "$PSScriptRoot\build\obj\$Target" | Out-Null
Push-Location $PSScriptRoot
try {
    cmd /c "`"$vcvars`" >nul && cl $flags /Fobuild\obj\$Target\ /Febuild\$name.exe $sources /link /MANIFEST:EMBED /MANIFESTINPUT:app.manifest $libs"
} finally { Pop-Location }
exit $LASTEXITCODE
