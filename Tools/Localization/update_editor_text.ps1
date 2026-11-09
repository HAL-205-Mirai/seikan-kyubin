# Gathers the editor-only text of the ship and score tuning assets, imports the Japanese .po files,
# compiles the .locres files and exports the .po files again, then prints every ja entry that still has
# an empty msgstr (and the count). It never invents Japanese: fill the msgstr lines by hand in
# Content/Localization/<Target>/ja/<Target>.po and run it again. A running editor has to be restarted
# before it shows the new text.
#
# Usage: Tools\Localization\update_editor_text.bat
# Requires the SeikanKyubinEditor target to be built (the gather commandlet loads the editor module).
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot '..\..\Plugins\FlightControl\Scripts\Windows\FlightEnv.ps1')

# One commandlet run, three configs: the semicolon-separated list is what GatherTextCommandlet splits.
$targets = @('SeikanEditorPropertyNames', 'SeikanEditorToolTips', 'SeikanEditorText')
$configs = @()
foreach ($target in $targets) {
    $config = Join-Path $ProjectRoot "Config\Localization\$target.ini"
    if (-not (Test-Path $config)) { throw "Missing gather config: $config" }
    $configs += $config
}

try { $editorCmd = Get-EngineTool 'UE_CMD' 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe' }
catch { Write-Output $_.Exception.Message; exit 2 }

$outDir = Join-Path $ProjectRoot 'Saved\Localization'
New-Item -ItemType Directory -Force $outDir | Out-Null
$log = Join-Path $outDir 'gather.log'
$err = Join-Path $outDir 'gather.err.log'

$exitCode = Invoke-EditorWithTimeout -Exe $editorCmd -TimeoutSeconds 600 -StdOut $log -StdErr $err -Arguments @(
    (Quote $ProjectFile),
    '-run=GatherText',
    (Quote ('-config=' + ($configs -join ';'))),
    '-unattended', '-nop4', '-nosplash', '-stdout', '-FullStdOutLogOutput')

if ($exitCode -ne 0) {
    Write-Output "GatherText failed (exit $exitCode). Last lines of $log :"
    Get-Content $log -Tail 40 | Write-Output
    exit 1
}

# Reads the PO entries (msgctxt / msgid / msgstr, with multi-line strings joined).
function ConvertFrom-PoQuoted([string]$Quoted) {
    $text = $Quoted.Trim()
    if ($text.Length -ge 2 -and $text[0] -eq '"' -and $text[$text.Length - 1] -eq '"') {
        $text = $text.Substring(1, $text.Length - 2)
    }
    $builder = New-Object System.Text.StringBuilder
    for ($i = 0; $i -lt $text.Length; $i++) {
        $char = [string]$text[$i]
        if ($char -eq '\' -and $i + 1 -lt $text.Length) {
            $i++
            $escaped = [string]$text[$i]
            switch ($escaped) {
                'n' { [void]$builder.Append("`n") }
                't' { [void]$builder.Append("`t") }
                'r' { [void]$builder.Append("`r") }
                '"' { [void]$builder.Append('"') }
                '\' { [void]$builder.Append('\') }
                default { [void]$builder.Append($escaped) }
            }
        }
        else {
            [void]$builder.Append($char)
        }
    }
    return $builder.ToString()
}

function Read-PoEntries([string]$Path) {
    $entries = New-Object System.Collections.Generic.List[object]
    $entry = $null
    $field = $null
    foreach ($line in Get-Content -Encoding UTF8 $Path) {
        $trimmed = $line.Trim()
        if ($trimmed -eq '') {
            if ($null -ne $entry) {
                $entries.Add($entry)
                $entry = $null
                $field = $null
            }
            continue
        }
        if ($null -eq $entry) {
            $entry = @{ Context = ''; Id = ''; Str = '' }
        }
        if ($trimmed.StartsWith('msgctxt ')) {
            $field = 'Context'
            $entry['Context'] = ConvertFrom-PoQuoted $trimmed.Substring(8)
        }
        elseif ($trimmed.StartsWith('msgid ')) {
            $field = 'Id'
            $entry['Id'] = ConvertFrom-PoQuoted $trimmed.Substring(6)
        }
        elseif ($trimmed.StartsWith('msgstr ')) {
            $field = 'Str'
            $entry['Str'] = ConvertFrom-PoQuoted $trimmed.Substring(7)
        }
        elseif ($trimmed.StartsWith('"') -and $null -ne $field) {
            $entry[$field] = $entry[$field] + (ConvertFrom-PoQuoted $trimmed)
        }
    }
    if ($null -ne $entry) {
        $entries.Add($entry)
    }
    return $entries
}

# Report the ja entries whose msgstr is still empty.
$missingTotal = 0
foreach ($target in $targets) {
    $po = Join-Path $ProjectRoot "Content\Localization\$target\ja\$target.po"
    if (-not (Test-Path $po)) { throw "Missing PO file: $po" }

    $missing = @(Read-PoEntries $po | Where-Object { $_.Context -ne '' -and $_.Str -eq '' })
    $missingTotal += $missing.Count
    Write-Output ("{0}: {1} entries have no Japanese yet" -f $target, $missing.Count)
    foreach ($entry in $missing) {
        Write-Output ("  {0}  {1}" -f $entry.Context, $entry.Id)
    }
}

Write-Output ("TOTAL: {0} entries have no Japanese yet" -f $missingTotal)
exit 0
