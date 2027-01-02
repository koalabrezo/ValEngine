# Run after building the static-CRT Release game and publishing the win-x64 extractor (tools/dev.ps1 package).
param([Parameter(Mandatory=$true)][string]$Game)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$base = (Resolve-Path -LiteralPath $Game).Path
Set-Location $root
if (!(Test-Path "$base\play\extractor\CUE4Parse-Natives.dll") -or !(Test-Path "$base\play\extractor\runtime.txt")) { throw 'Extractor missing' }
$work = Join-Path $root ('build\mp-dist-' + [guid]::NewGuid().ToString('N'))
$pack = Join-Path $work 'files'
New-Item -ItemType Directory "$pack\play" -Force | Out-Null
Copy-Item -LiteralPath "$base\ValEngine.exe","$root\.env.example","$root\LICENSE","$root\README.md","$root\THIRD_PARTY.md","$PSScriptRoot\ValEngine-MP-01.txt" -Destination $pack
Copy-Item -LiteralPath "$base\play\ValEngine.exe","$base\play\version.txt" -Destination "$pack\play"
Copy-Item -LiteralPath "$base\play\extractor" -Destination "$pack\play\extractor" -Recurse
Copy-Item -LiteralPath "$root\third_party\licenses" -Destination "$pack\licenses" -Recurse
& "$root\tools\check_clean.ps1" $pack
git archive --format=zip -o "$pack\Source-MP-01.zip" HEAD
if ($LASTEXITCODE) { throw 'Source archive failed' }
$manifest = Get-ChildItem $pack -File -Recurse -Force | ForEach-Object {
    (Get-FileHash -LiteralPath $_.FullName).Hash + '  ' + $_.FullName.Substring($pack.Length + 1)
}
[IO.File]::WriteAllLines("$pack\manifest.sha256", [string[]]$manifest, [Text.Encoding]::UTF8)
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::CreateFromDirectory($pack, "$work\payload.zip")
$out = Join-Path $root 'build\ValEngine-MP-01-Installer.exe'
if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Force }
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x64 /optimize+ /debug- /r:System.IO.Compression.dll "/win32manifest:$PSScriptRoot\setup.manifest" "/win32icon:$root\assets\logo.ico" "/resource:$work\payload.zip,Payload" "/out:$out" "$PSScriptRoot\Setup.cs"
if ($LASTEXITCODE) { throw 'Installer compilation failed' }
Get-Item -LiteralPath $out | Select-Object Name, Length
