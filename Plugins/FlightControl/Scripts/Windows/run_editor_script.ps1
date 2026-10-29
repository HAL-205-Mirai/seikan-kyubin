# Runs one editor Python script in a fresh editor window and prints its failed checks, as
# run_editor_script.sh does. The script writes its JSON result and quits the editor itself.
# Usage: Scripts\run_editor_script.bat <script.py> <result json, relative to Saved\> [timeout seconds]
param([string]$Script, [string]$Result, [int]$TimeoutSeconds = 900)
. "$PSScriptRoot\FlightEnv.ps1"

if (-not $Script -or -not $Result) {
    Write-Output 'Usage: Scripts\run_editor_script.bat <script.py> <result json, relative to Saved\> [timeout seconds]'
    exit 2
}
try { $editor = Get-EngineTool 'UE_EDITOR' 'Engine\Binaries\Win64\UnrealEditor.exe' }
catch { Write-Output $_.Exception.Message; exit 2 }

if (Test-ProjectEditorOpen) {
    Write-Output "Close this project's Unreal Editor first."
    exit 3
}

$scriptPath = (Resolve-Path $Script).Path
$out = Join-Path $ProjectRoot "Saved\$Result"
$log = Join-Path $ProjectRoot ('Saved\SmokeLogs\' + [IO.Path]::GetFileNameWithoutExtension($Script) + '.log')
New-Item -ItemType Directory -Force (Split-Path $out), (Split-Path $log) | Out-Null
if (Test-Path $out) { Remove-Item -Force $out }

$env:FLIGHT_QUIT_WHEN_DONE = '1'
$env:FLIGHT_RESULT = $out

$null = Invoke-EditorWithTimeout -Exe $editor -TimeoutSeconds $TimeoutSeconds -Arguments @(
    (Quote $ProjectFile),
    ('-ExecutePythonScript=' + (Quote $scriptPath)),
    '-unattended', '-UseFixedTimeStep', '-FPS=120', '-nosplash', '-windowed', '-ResX=1280', '-ResY=720',
    ('-ABSLOG=' + (Quote $log)))

try { $data = Get-Content -Raw -Encoding UTF8 $out | ConvertFrom-Json }
catch {
    Write-Output "NO RESULT ($($_.Exception.Message)) - see $log"
    Write-Output 'NOT OK'
    exit 2
}
# Most smokes write {"checks": {...}, "ok": ...}; some write checks as a list of {"name", "passed"};
# some scripts write their booleans flat.
$checks = New-Object 'System.Collections.Generic.Dictionary[string,object]'
if ($data.checks -is [System.Array]) {
    foreach ($check in $data.checks) { $checks[[string]$check.name] = $check.passed }
}
elseif ($data.checks -is [System.Management.Automation.PSCustomObject]) {
    foreach ($property in $data.checks.PSObject.Properties) { $checks[$property.Name] = $property.Value }
}
else {
    foreach ($property in $data.PSObject.Properties) {
        if ($property.Value -is [bool] -and $property.Name -ne 'ok' -and $property.Name -ne 'error') {
            $checks[$property.Name] = $property.Value
        }
    }
}
$names = [string[]]@($checks.Keys)
[Array]::Sort($names, [StringComparer]::Ordinal)
foreach ($name in $names) { if (-not $checks[$name]) { Write-Output "FAIL $name" } }
if ($data.error) { Write-Output "ERROR $($data.error)" }
if (($data.ok -is [bool]) -and $data.ok) {
    Write-Output 'OK'
    exit 0
}
Write-Output 'NOT OK'
exit 1
