# Stops what must never be published: keys, type mappings, files read from the game and paths of someone's computer.
#   check_clean.ps1            the files git follows here
#   check_clean.ps1 <folder>   every file of a folder, such as the one of a release
#   check_clean.ps1 -Commits "<commit> ..." [-Remote <name>]   also every version of a file in these commits that the remote does not have yet:
#                              what tools/hooks/pre-push asks
# The key in the .env of this computer, if there is one, is also looked for in every form it could take.
param([string]$Folder, [string]$Commits, [string]$Remote)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
# git writes the names in UTF-8, and with the code page of some languages the end of a name would be lost with a letter before it
$before = [Console]::OutputEncoding
[Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
if ($Folder) { $files = @(Get-ChildItem $Folder -Recurse -File -Force | ForEach-Object FullName) }
else { $files = @(git -C $root -c core.quotepath=off ls-files | ForEach-Object { Join-Path $root $_ } | Where-Object { Test-Path $_ -PathType Leaf }) }
if (!$files) { throw 'No file to check.' }

$latin = [Text.Encoding]::GetEncoding(28591)
$key = $null
if (Test-Path "$root\.env") { $key = [regex]::Match((Get-Content "$root\.env" -Raw), 'VAL_AES_KEY\s*=\s*"?(?:0x)?([0-9a-fA-F]{64})').Groups[1].Value }
$forms = @()
if ($key) {
    $bytes = [byte[]](0..31 | ForEach-Object { [Convert]::ToByte($key.Substring($_ * 2, 2), 16) })
    $forms = @($latin.GetString($bytes), [Convert]::ToBase64String($bytes).TrimEnd('='))
}
$fromGame = '\.(usmap|pak|ucas|utoc|sig|uasset|uexp|ubulk|umap|wem|bnk|pck|weapon|hands|agent|skins|icons|map|air|bot|fx|hud|spike|abilities|tex|sounds|voices|version|amb|minimap|dm)$'
$found = @()
# What is wrong with a file, by its name and what it has.
function Find-Secrets([string]$f, [byte[]]$bytes, [string]$where) {
    if ($f -match $fromGame -or (Split-Path $f -Leaf) -eq '.env') { "$f$where : a file of the game or of this computer"; return }
    $raw = $latin.GetString($bytes)
    # A hash of 64 digits has the same look as a key, and none is needed in this repository. Compiled libraries of others are full of them,
    # and .NET names its constants with them: there, only the texts of ours count.
    # Without a letter it is a table of numbers.
    $name = Split-Path $f -Leaf
    $library = $name -match '\.(dll|exe)$'
    if ((!$library -or $name -eq 'ValEngine.exe') -and $raw -match '(?<![0-9a-fA-F])(?=[0-9]*[a-fA-F])[0-9a-fA-F]{64}(?![0-9a-fA-F])') { "$f$where : 64 hexadecimal digits, as a key" }
    if ((!$library -or $name -in 'ValEngine.exe', 'extractor.dll') -and $raw -match '(?=([0-9]\x00)*[a-fA-F]\x00)([0-9a-fA-F]\x00){64}') { "$f$where : 64 hexadecimal digits, as a key" }
    foreach ($text in $raw, $raw.Replace("`0", '')) {
        if (!$library -and $text -match '(?<![0-9a-fA-F])0x[0-9a-fA-F]{64}') { "$f$where : 64 hexadecimal digits, as a key" }
        if (!$library -and $text -match '(0x[0-9a-fA-F]{2}\s*,\s*){31}0x[0-9a-fA-F]{2}(?!\s*,\s*0x)') { "$f$where : 32 bytes, as a key" }
        if ($key -and ($text -replace '(0x|[\s,_-])', '').IndexOf($key, [StringComparison]::OrdinalIgnoreCase) -ge 0) { "$f$where : THE KEY" }
        foreach ($form in $forms) { if ($text.Contains($form)) { "$f$where : THE KEY, in another form" } }
        if ($env:USERNAME -and $text -match "(?i)Users[\\/]+$([regex]::Escape($env:USERNAME))[\\/]") { "$f$where : a path of this computer" }
    }
}
foreach ($f in $files) { $found += @(Find-Secrets $f ([IO.File]::ReadAllBytes($f))) }

# The files of the commits that go and the remote does not have, each version once, read by a single git.
$sent = 0
if ($Commits.Trim()) {
    $ErrorActionPreference = 'Continue'
    # what goes to an address, and not to a remote with a name, is looked at whole: nobody knows what is there
    $known = if ($Remote -and @(git -C $root remote) -contains $Remote) { '--not', "--remotes=$Remote" } else { @() }
    $objects = @(git -C $root -c core.quotepath=off rev-list --objects ($Commits.Trim() -split '\s+') $known)
    if ($LASTEXITCODE) { throw 'The commits to send could not be read.' }
    $ErrorActionPreference = 'Stop'
    $start = New-Object Diagnostics.ProcessStartInfo 'git', "-C `"$root`" cat-file --batch"
    $start.UseShellExecute = $false; $start.RedirectStandardInput = $true; $start.RedirectStandardOutput = $true
    $git = [Diagnostics.Process]::Start($start)
    $out = New-Object IO.BufferedStream $git.StandardOutput.BaseStream
    function Get-Answer([string]$to) {
        $ask = $latin.GetBytes("$to`n")
        $git.StandardInput.BaseStream.Write($ask, 0, $ask.Length); $git.StandardInput.BaseStream.Flush()
        $line = New-Object Text.StringBuilder
        while (($c = $out.ReadByte()) -ne 10) { if ($c -lt 0) { throw 'git stopped while the commits were read.' }; [void]$line.Append([char]$c) }
        "$line"
    }
    [void](Get-Answer 'nothing')  # with some code pages .NET writes the mark of UTF-8 before the first line, and this one takes it
    foreach ($o in $objects) {
        $id, $name = $o -split ' ', 2
        if (!$name) { continue }  # a commit, or the folder of the project
        $line = Get-Answer $id
        $null, $kind, $size = $line -split ' '
        if ($size -notmatch '^\d+$') { throw "git could not read $name ($line)." }
        $bytes = New-Object byte[] ([int]$size + 1)  # and the end of line that git adds
        for ($at = 0; $at -lt $bytes.Length; $at += $n) { $n = $out.Read($bytes, $at, $bytes.Length - $at); if (!$n) { throw 'git stopped while the commits were read.' } }
        if ($kind -ne 'blob') { continue }
        $sent++
        $found += @(Find-Secrets $name $bytes ", in $($id.Substring(0, 8))")
    }
    $git.StandardInput.Close(); $git.WaitForExit()
}
# what was deleted is still in the history, and goes along
if (!$Folder) {
    $old = @(git -C $root log --format=%h HEAD -- '*.usmap' '.env' '*/.env' 'tools/extractor/GameFiles' '*.pak' '*.ucas' '*.weapon' '*.map' '*.amb' '*.minimap' '*.dm' 2>$null)
    if ($old) { $found += "history: a file of the game or of this computer in $($old -join ', ')" }
}
[Console]::OutputEncoding = $before
if ($found) { $found | Sort-Object -Unique; throw "$(@($found | Sort-Object -Unique).Count) things that cannot be published." }
"Clean: $($files.Count) files$(if ($Commits) { " and $sent of the commits to send" }), no key and nothing of the game$(if (!$key) { ' (no .env here to compare with)' })."
