# Says which files read from VALORANT a change of the extractor affects, so that who updates reads only those again. See docs/ARCHITECTURE.md.
#   affected.ps1                              checks that the last change of the extractor was declared
#   affected.ps1 nothing                      what it reads comes out the same
#   affected.ps1 Ascent.map                   only this file; more than one goes too, separated by spaces
#   affected.ps1 "skins/*.weapon" "*.map"     every file of a kind, as written in data_versions.txt
param([Parameter(ValueFromRemainingArguments)][string[]]$Files)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$list = "$root\data_versions.txt"

# The code of the extractor in 16 digits: another code, another number. Study only looks, and writes nothing the game uses.
function Get-Fingerprint {
    $paths = @(git -C $root -c core.quotepath=off ls-files --cached --others --exclude-standard -- tools/extractor third_party/cue4parse.patch third_party/cue4parse-imports.patch) |
        Where-Object { $_ -notlike 'tools/extractor/Study/*' -and (Test-Path "$root\$_" -PathType Leaf) } | Select-Object -Unique
    if (!$paths) { throw 'The code of the extractor was not found.' }
    $paths = [string[]]@($paths)
    [Array]::Sort($paths, [StringComparer]::Ordinal)
    $sha = [Security.Cryptography.SHA256]::Create()
    $all = New-Object Text.StringBuilder
    foreach ($p in $paths) {
        $text = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes("$root\$p")).Replace("`r", '')
        [void]$all.Append("$p $([BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::GetEncoding(28591).GetBytes($text))))`n")
    }
    $parser = (git -C $root ls-files -s -- third_party/CUE4Parse) -split '\s+'
    [void]$all.Append("CUE4Parse $($parser[1])`n")
    ([BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($all.ToString()))) -replace '-').Substring(0, 16).ToLower()
}

$lines = [Collections.Generic.List[string]]([IO.File]::ReadAllText($list).Replace("`r", '').TrimEnd("`n") -split "`n")
$at = $lines.FindIndex({ param($l) $l -match '^extractor ' })
if ($at -lt 0) { throw 'data_versions.txt has no "extractor" line.' }
$now = Get-Fingerprint

if (!$Files) {
    if ($lines[$at] -eq "extractor $now") { 'The extractor is declared in data_versions.txt.'; return }
    Write-Host @'
The extractor changed, and nothing says which files it now reads differently. Who already has them would keep the old ones.
Say it, and commit data_versions.txt together:
  tools\affected.ps1 nothing              what it reads comes out the same
  tools\affected.ps1 Ascent.map           only this file
  tools\affected.ps1 "skins/*.weapon"     every file of a kind; the kinds are in data_versions.txt
'@
    exit 1
}

if (@($Files) -contains 'nothing') {
    if (@($Files).Count -gt 1) { throw 'Either "nothing" or the files.' }
} else {
    foreach ($f in $Files) {
        $f = $f.Replace('\', '/')
        $same = $lines.FindIndex({ param($l) $l -match "^$([regex]::Escape($f)) +\d+$" })
        if ($same -ge 0) { $lines[$same] = "$f $([int]($lines[$same] -split ' +')[1] + 1)"; $lines[$same]; continue }
        # a file of its own: it has to be of a kind that exists, and the number adds to the one of the kind
        $kind = $lines | Where-Object { $_ -match '^(\S+) +\d+$' -and $_ -notmatch '^(#|extractor )' -and
            $f -match ('^' + [regex]::Escape(($_ -split ' +')[0]).Replace('\*', '[^/]*') + '$') }
        if (!$kind -or $f.Contains('*')) { throw "`"$f`" is not in data_versions.txt, nor is it a file of one of its kinds." }
        $lines.Add("$f 1")
        "$f 1, on top of its kind"
    }
}
$lines[$at] = "extractor $now"
[IO.File]::WriteAllText($list, ($lines -join "`n") + "`n")
'Declared in data_versions.txt.'
