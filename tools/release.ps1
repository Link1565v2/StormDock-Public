#Requires -Version 7
<#
Prepares a StormDock release in release\<version>: the exe, its checksum and signature, the installer and its checksum, the licence and the notes.
Nothing leaves this PC unless -Publish is given, and that asks first.

  .\tools\release.ps1 -NewKey                                Once: makes the key releases are signed with
  .\tools\release.ps1 -Version 1.1.0 -Notes "- What's new"   Sets the version in src\version.h, builds and prepares
  .\tools\release.ps1 -Publish                               Puts the prepared release for this version on GitHub

The private key is kept outside this folder, which is public on GitHub. Back it up: without it, copies already out there refuse new versions.
#>
param([string]$Version, [string]$Notes, [switch]$NewKey, [switch]$Unsigned, [switch]$Publish,
    [string]$KeyFile = "$([Environment]::GetFolderPath('MyDocuments'))\StormDock Release Key\stormdock-release-key.pem")
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot; $header = "$root\src\version.h"; $repo = 'Link1565v2/StormDock-Public'

function Set-Header([string]$Pattern, [string]$Value) {
    $t = [IO.File]::ReadAllText($header); if ($t -notmatch $Pattern) { throw "src\version.h doesn't have the line expected: $Pattern" }
    [IO.File]::WriteAllText($header, [regex]::Replace($t, $Pattern, { param($m) $m.Groups[1].Value + $Value }))
}
function Get-PublicKey($Key) { $p = $Key.ExportParameters($false); [Convert]::ToBase64String([byte[]]($p.Q.X + $p.Q.Y)) }

if ($NewKey) {
    if (Test-Path $KeyFile) { throw "There is already a key: $KeyFile" }
    $k = [Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve+NamedCurves]::nistP256)
    New-Item -ItemType Directory -Force (Split-Path $KeyFile) | Out-Null
    [IO.File]::WriteAllText($KeyFile, $k.ExportPkcs8PrivateKeyPem() + "`n")
    Set-Header '(#define UPDATE_KEY )"[^"]*"' "`"$(Get-PublicKey $k)`""
    "Made $KeyFile and put its public half in src\version.h. Back the key up somewhere safe, and never share it."; return
}
if ($Version) {
    if ($Version -notmatch '^\d{1,5}\.\d{1,5}\.\d{1,5}$') { throw 'The version must look like 1.2.3' }
    $n = $Version.Split('.'); foreach ($i in 0..2) { Set-Header "(#define VER_$('ABC'[$i]) )\d+" $n[$i] }
}
$t = [IO.File]::ReadAllText($header); $v = ('A', 'B', 'C' | ForEach-Object { [regex]::Match($t, "#define VER_$_ (\d+)").Groups[1].Value }) -join '.'
$public = [regex]::Match($t, '#define UPDATE_KEY "([^"]*)"').Groups[1].Value; $out = "$root\release\$v"; $exe = "$out\StormDock.exe"; $setup = "$out\StormDockSetup.exe"

if ($Publish) {
    $files = @($exe, "$exe.sha256", $setup, "$setup.sha256", "$out\LICENSE") + @(if ($public) { "$exe.sig" }); foreach ($f in $files + "$out\notes.md") { if (-not (Test-Path $f)) { throw "Not prepared yet: $f is missing. Run this without -Publish first." } }
    foreach ($f in $exe, $setup) { if ((Get-FileHash $f).Hash.ToLower() -ne (Get-Content "$f.sha256" -Raw).Split(' ')[0]) { throw "$(Split-Path $f -Leaf) has changed since it was prepared. Prepare it again." } }
    "StormDock $v will be PUBLIC at https://github.com/$repo/releases, and copies of StormDock will start updating to it."; if ((Read-Host "Type $v to publish it") -ne $v) { 'Nothing was published.'; return }
    gh release create "v$v" @files --repo $repo --title "StormDock $v" --notes-file "$out\notes.md"; if ($LASTEXITCODE) { throw 'GitHub refused it.' }; return
}

if (-not $public -and -not $Unsigned) { throw 'No signing key yet. Make one with -NewKey, or use -Unsigned to go without.' }
if ($public) {
    if (-not (Test-Path $KeyFile)) { throw "The release key isn't at $KeyFile" }
    $key = [Security.Cryptography.ECDsa]::Create(); $key.ImportFromPem([IO.File]::ReadAllText($KeyFile)); if ((Get-PublicKey $key) -ne $public) { throw "That key doesn't match the one in src\version.h" }
}
& "$root\build.ps1" -Out $out -Setup; Copy-Item "$root\LICENSE" $out -Force
$is = (Get-Item $exe).VersionInfo; if ("$($is.FileMajorPart).$($is.FileMinorPart).$($is.FileBuildPart)" -ne $v) { throw "The exe says it's $($is.FileVersion), not $v" }
$sha = (Get-FileHash $exe).Hash.ToLower(); [IO.File]::WriteAllText("$exe.sha256", "$sha  StormDock.exe`n")
$is = (Get-Item $setup).VersionInfo.ProductVersion.Trim(); if ($is -ne $v) { throw "The installer says it's $is, not $v" }
[IO.File]::WriteAllText("$setup.sha256", "$((Get-FileHash $setup).Hash.ToLower())  StormDockSetup.exe`n")          # the updater doesn't use these: it only takes StormDock.exe
if ($public) {          # the same words update.cpp checks
    $say = [Text.Encoding]::UTF8.GetBytes("StormDock $v $sha"); $sig = $key.SignData($say, [Security.Cryptography.HashAlgorithmName]::SHA256); if (-not $key.VerifyData($say, $sig, [Security.Cryptography.HashAlgorithmName]::SHA256)) { throw "The signature doesn't check out" }
    [IO.File]::WriteAllText("$exe.sig", [Convert]::ToBase64String($sig) + "`n")
}
if ($Notes) { [IO.File]::WriteAllText("$out\notes.md", $Notes + "`n") } elseif (-not (Test-Path "$out\notes.md")) { [IO.File]::WriteAllText("$out\notes.md", "- `n"); "Write what's new in $out\notes.md" }
"Ready in $out. Nothing has been published."
