# Runs one editor Python script in a fresh editor window and prints its failed checks. The script
# writes its JSON result and quits the editor itself. If a save backup is still pending once the
# editor has exited (it was killed on timeout, crashed, or its own restore failed), puts the player's
# saves back and fails the run.
# Usage: Scripts\run_editor_script.bat <script.py> <result json, relative to Saved\> [timeout seconds]
param([string]$Script, [string]$Result, [int]$TimeoutSeconds = 900)

# The arguments are checked before FlightEnv.ps1, which throws when it cannot find the project or the
# engine and would hide a plain mistake in the script path.
if (-not $Script -or -not $Result) {
    Write-Output 'Usage: Scripts\run_editor_script.bat <script.py> <result json, relative to Saved\> [timeout seconds]'
    exit 2
}
if (-not (Test-Path -LiteralPath $Script -PathType Leaf)) {
    Write-Output "No such script: $Script"
    exit 2
}

. "$PSScriptRoot\FlightEnv.ps1"

try { $editor = Get-EngineTool 'UE_EDITOR' 'Engine\Binaries\Win64\UnrealEditor.exe' }
catch { Write-Output $_.Exception.Message; exit 2 }

if (Test-ProjectEditorOpen) {
    Write-Output "Close this project's Unreal Editor first."
    exit 3
}

$scriptPath = (Resolve-Path -LiteralPath $Script).Path
$out = Join-Path $ProjectRoot "Saved\$Result"
$log = Join-Path $ProjectRoot ('Saved\SmokeLogs\' + [IO.Path]::GetFileNameWithoutExtension($Script) + '.log')
New-Item -ItemType Directory -Force (Split-Path $out), (Split-Path $log) | Out-Null
if (Test-Path $out) { Remove-Item -Force $out }

$env:FLIGHT_QUIT_WHEN_DONE = '1'
$env:FLIGHT_RESULT = $out

$exitCode = Invoke-EditorWithTimeout -Exe $editor -TimeoutSeconds $TimeoutSeconds -Arguments @(
    (Quote $ProjectFile),
    ('-ExecutePythonScript=' + (Quote $scriptPath)),
    '-unattended', '-UseFixedTimeStep', '-FPS=120', '-nosplash', '-windowed', '-ResX=1280', '-ResY=720',
    ('-ABSLOG=' + (Quote $log)))
$timedOut = ($exitCode -eq 124)

# The script puts the player's saves back before it quits. A manifest still pending here means the run
# could not (a timeout kill, a crash, or a failed restore), so the runner restores and fails the run.
$saveFailure = $false
$manifest = Join-Path $ProjectRoot 'Saved\FlightTests\save_backup\manifest.txt'
if (Test-Path $manifest) {
    try { $restoreExit = Restore-PlayerSaves }
    catch {
        Write-Output "ERROR restoring the player's saves: $($_.Exception.Message)"
        $restoreExit = 1
    }
    if ($restoreExit -eq 0) {
        Write-Output 'SAVES RESTORED BY THE RUNNER'
    }
    else {
        Write-Output "ERROR could not restore the player's saves (save_guard exit $restoreExit)"
    }
    $saveFailure = $true
}

$data = $null
$noResult = $false
try { $data = Get-Content -Raw -Encoding UTF8 $out | ConvertFrom-Json }
catch {
    Write-Output "NO RESULT ($($_.Exception.Message)) - see $log"
    Write-Output 'NOT OK'
    $noResult = $true
}
$resultOk = $false
if (-not $noResult) {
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
        $resultOk = $true
    }
    else {
        Write-Output 'NOT OK'
    }
}

# A timeout is reported last and always fails the run, even when the result already says OK.
if ($timedOut) {
    Write-Output 'TIMEOUT: the editor did not exit in time'
    exit 1
}
if ($saveFailure) {
    Write-Output "NOT OK (the runner had to restore the player's saves)"
    exit 1
}
if ($noResult) { exit 2 }
if ($resultOk) { exit 0 }
exit 1
