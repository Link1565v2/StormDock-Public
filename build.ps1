# Builds dist\StormDock.exe: one file, nothing to install. Needs Visual Studio's C++ tools.
# -Setup also builds StormDockSetup.exe, the installer, which needs Inno Setup 6 (https://jrsoftware.org).
param([string]$Out = "$PSScriptRoot\dist", [switch]$Setup)
if ($Setup) {
    $iscc = @("$env:LOCALAPPDATA\Programs", ${env:ProgramFiles(x86)}, $env:ProgramFiles | ForEach-Object { "$_\Inno Setup 6\ISCC.exe" } | Where-Object { Test-Path $_ })[0]
    if (-not $iscc) { throw "The installer needs Inno Setup 6, which isn't on this PC. Leave out -Setup to build StormDock.exe alone." }
}
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not (Test-Path "$PSScriptRoot\branding\stormdock.ico")) { & "$PSScriptRoot\tools\make_icon.ps1" }
$obj = "$PSScriptRoot\obj"; New-Item -ItemType Directory -Force $obj, $Out | Out-Null
$bat = "@call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul 2>nul`r`ncd /d `"$PSScriptRoot\src`"`r`nrc /nologo /fo `"$obj\app.res`" app.rc || exit /b 1`r`ncl /nologo /MP /std:c++17 /utf-8 /EHsc /O1 /GL /GS /guard:cf /MT /W3 /Fo`"$obj\\`" *.cpp `"$obj\app.res`" /link /LTCG /SUBSYSTEM:WINDOWS /MANIFEST:NO /OUT:`"$Out\StormDock.exe`" user32.lib gdi32.lib shell32.lib shlwapi.lib ole32.lib oleaut32.lib uuid.lib comctl32.lib comdlg32.lib advapi32.lib d2d1.lib dwrite.lib windowscodecs.lib dwmapi.lib d3d11.lib dxgi.lib dcomp.lib ws2_32.lib mpr.lib || exit /b 1"
Set-Content "$obj\build.bat" $bat -Encoding ascii; cmd /c "$obj\build.bat"; if ($LASTEXITCODE) { throw "Build failed" }
if ($Setup) {
    $Out = (Resolve-Path $Out).Path; if (-not (Test-Path "$PSScriptRoot\branding\setup-side.png")) { & "$PSScriptRoot\tools\make_setup_art.ps1" }
    & $iscc /Qp "/DExe=$Out\StormDock.exe" "/O$Out" "$PSScriptRoot\installer\setup.iss"; if ($LASTEXITCODE) { throw "The installer couldn't be built" }
}
Get-Item "$Out\StormDock.exe", $(if ($Setup) { "$Out\StormDockSetup.exe" }) | Select-Object Name, Length
