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
foreach ($b in 64, 32) {       # the parts of window skins that aren't StormDock.exe itself; app.rc puts them inside it
    $env_ = if ($b -eq 64) { "vcvars64.bat" } else { "vcvarsamd64_x86.bat" }; $o = "$obj\skin$b"; New-Item -ItemType Directory -Force $o | Out-Null; $cl = "cl /nologo /std:c++17 /utf-8 /EHsc /O1 /GS /guard:cf /MT /W3 /Fo`"$o\\`""
    $t = "@call `"$vs\VC\Auxiliary\Build\$env_`" >nul 2>nul`r`ncd /d `"$PSScriptRoot\src\skin`"`r`nrc /nologo /fo `"$obj\part.res`" part.rc || exit /b 1`r`n$cl /LD skindll.cpp `"$obj\part.res`" /link /NOLOGO /NOIMPLIB /NOEXP /GUARD:CF /OUT:`"$obj\StormSkin$b.dll`" user32.lib gdi32.lib comctl32.lib dwmapi.lib || exit /b 1"
    if ($b -eq 32) { $t += "`r`n$cl skinhost.cpp `"$obj\part.res`" /link /NOLOGO /GUARD:CF /SUBSYSTEM:WINDOWS /OUT:`"$obj\StormSkinHelper32.exe`" || exit /b 1" }
    Set-Content "$obj\skin$b.bat" $t -Encoding ascii; cmd /c "$obj\skin$b.bat"; if ($LASTEXITCODE) { throw "Build failed (window skins, $b-bit)" }
}
$bat = "@call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul 2>nul`r`ncd /d `"$PSScriptRoot\src`"`r`nrc /nologo /fo `"$obj\app.res`" app.rc || exit /b 1`r`ncl /nologo /MP /std:c++17 /utf-8 /EHsc /O1 /GL /GS /guard:cf /MT /W3 /Fo`"$obj\\`" *.cpp `"$obj\app.res`" /link /LTCG /SUBSYSTEM:WINDOWS /MANIFEST:NO /OUT:`"$Out\StormDock.exe`" user32.lib gdi32.lib shell32.lib shlwapi.lib ole32.lib oleaut32.lib uuid.lib comctl32.lib comdlg32.lib advapi32.lib d2d1.lib dwrite.lib windowscodecs.lib dwmapi.lib d3d11.lib dxgi.lib dcomp.lib ws2_32.lib mpr.lib winmm.lib msacm32.lib mfuuid.lib wtsapi32.lib powrprof.lib version.lib propsys.lib || exit /b 1"
Set-Content "$obj\build.bat" $bat -Encoding ascii; cmd /c "$obj\build.bat"; if ($LASTEXITCODE) { throw "Build failed" }
# The window-skin parts, shipped beside StormDock.exe so they aren't written out at runtime. Each name sums the file's contents: src\skins.cpp works out the same
# names and says why. (To sign them, do it before app.rc puts them in the exe, or the names and the copies inside it won't match.)
$parts = @(); foreach ($p in "StormSkin64.dll", "StormSkin32.dll", "StormSkinHelper32.exe") {
    $n, $x = $p.Split('.'); Remove-Item "$Out\$p", "$Out\$n-*.$x" -Force -ErrorAction SilentlyContinue       # an earlier build's
    $parts += "$n-$((Get-FileHash "$obj\$p" -Algorithm SHA256).Hash.Substring(0, 16).ToLower()).$x"; Copy-Item "$obj\$p" "$Out\$($parts[-1])" -Force
}
if ($Setup) {
    $Out = (Resolve-Path $Out).Path; if (-not (Test-Path "$PSScriptRoot\branding\setup-side.png")) { & "$PSScriptRoot\tools\make_setup_art.ps1" }
    & $iscc /Qp "/DExe=$Out\StormDock.exe" "/DSkin64=$($parts[0])" "/DSkin32=$($parts[1])" "/DSkinHelper=$($parts[2])" "/O$Out" "$PSScriptRoot\installer\setup.iss"; if ($LASTEXITCODE) { throw "The installer couldn't be built" }
}
Get-Item "$Out\StormDock.exe", $(if ($Setup) { "$Out\StormDockSetup.exe" }) | Select-Object Name, Length
