# Compare fresh-process imports of the same catalog entry. Each run writes to
# a new folder. Timings include the entire reader process and exclude hashing.
param(
    [Parameter(Mandatory)][string]$ProfileFolder,
    [Parameter(Mandatory)][string]$NewReader,
    [Parameter(Mandatory)][string]$ScratchFolder,
    [string]$Weapon = 'Sheriff',
    [string]$Skin = 'Popmonz Sheriff (Variant 3 Pink)',
    [ValidateRange(1, 25)][int]$Rounds = 3,
    [string]$OriginalReader
)
$ErrorActionPreference = 'Stop'
$profileRoot = (Resolve-Path -LiteralPath $ProfileFolder).Path
if (!$OriginalReader) { $OriginalReader = Join-Path $profileRoot 'play\extractor\extractor.exe' }
$programs = @{
    Original = (Resolve-Path -LiteralPath $OriginalReader).Path
    Updated = (Resolve-Path -LiteralPath $NewReader).Path
}
if ($Weapon -notmatch '^[a-zA-Z0-9 _-]+$') { throw 'Expected a single weapon name.' }
$catalog = Join-Path $profileRoot "data\$Weapon.skins"
$lines = @([IO.File]::ReadAllLines($catalog) | Where-Object { $_.Split([char]9)[0] -eq $Skin })
if ($lines.Count -ne 1) { throw "Expected one entry for $Skin in $Weapon.skins." }
$fields = $lines[0].Split([char]9)
if ($fields.Length -ne 3) { throw 'Invalid catalog entry.' }
foreach ($path in $fields[1..2]) {
    if (!$path.StartsWith('/Game/') -or $path -match '["\\\r\n]' -or $path.Contains('..')) { throw 'Invalid catalog path.' }
}
$name = [IO.Path]::GetFileName($fields[1])
if (!$name) { throw 'Empty skin name.' }
$root = Join-Path $ScratchFolder ('import-test-' + [Guid]::NewGuid().ToString('N'))
$root = (New-Item -ItemType Directory -Path $root).FullName
Write-Host "Writing the test imports and logs under $root"
$reference = $null
$rows = foreach ($round in 1..$Rounds) {
    $order = if ($round % 2) { 'Original', 'Updated' } else { 'Updated', 'Original' }
    foreach ($which in $order) {
        $dir = (New-Item -ItemType Directory -Path (Join-Path $root "$round-$which")).FullName
        $skins = (New-Item -ItemType Directory -Path (Join-Path $dir 'skins')).FullName
        $output = Join-Path $skins "$name.weapon"
        $info = [Diagnostics.ProcessStartInfo]::new()
        $info.FileName = $programs[$which]
        $info.WorkingDirectory = $dir
        $info.Arguments = 'skin "{0}" "{1}" "{2}"' -f $output, $fields[1], $fields[2]
        $info.UseShellExecute = $false
        $info.CreateNoWindow = $true
        $info.RedirectStandardOutput = $info.RedirectStandardError = $true
        $clock = [Diagnostics.Stopwatch]::StartNew()
        $child = [Diagnostics.Process]::Start($info)
        try {
            $log = $child.StandardOutput.ReadToEndAsync()
            $errors = $child.StandardError.ReadToEndAsync()
            $child.WaitForExit()
            $clock.Stop()
            [IO.File]::WriteAllText((Join-Path $dir 'import.log'), $log.Result + $errors.Result)
            if ($child.ExitCode -or !(Test-Path -LiteralPath $output)) { throw "Import failed. Check $dir\import.log." }
        } finally { $child.Dispose() }
        $artifacts = @(Get-ChildItem -LiteralPath $skins -File | Sort-Object Name)
        $signature = ($artifacts | ForEach-Object {
            $_.Name + ' ' + (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
        }) -join [Environment]::NewLine
        if (!$reference) { $reference = $signature }
        if ($signature -cne $reference) { throw "Different output in $dir. The files have been kept for inspection." }
        [pscustomobject]@{ Round = $round; Reader = $which; Skin = $Skin
            Seconds = [Math]::Round($clock.Elapsed.TotalSeconds, 3); Files = $artifacts.Count; Matched = $true }
    }
}
$csv = @{ LiteralPath = (Join-Path $root 'times.csv'); Encoding = 'utf8' }
if ($PSVersionTable.PSVersion.Major -lt 6) { $csv.NoTypeInformation = $true }
$rows | Export-Csv @csv
$rows
