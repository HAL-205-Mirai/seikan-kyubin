# Builds the project's editor target (named after the .uproject: SeikanKyubinEditor). Close this
# project's Unreal Editor first: Live Coding holds a global lock and the module DLL is loaded.
# Usage: Scripts\build_editor.bat
. "$PSScriptRoot\FlightEnv.ps1"

try { $build = Get-EngineTool 'UE_BUILD' 'Engine\Build\BatchFiles\Build.bat' }
catch { Write-Output $_.Exception.Message; exit 2 }

if (Test-ProjectEditorOpen) {
    Write-Output "Close this project's Unreal Editor first (Live Coding lock)."
    exit 3
}

$logDir = Join-Path $ProjectRoot 'Saved\Build'
New-Item -ItemType Directory -Force $logDir | Out-Null
$log = Join-Path $logDir 'build.log'
$err = Join-Path $logDir 'build.err.log'
if (Test-Path $log) { Remove-Item -Force $log }
if (Test-Path $err) { Remove-Item -Force $err }

try {
    $process = Start-Process -FilePath $build -ArgumentList (@(
        $EditorTarget, 'Win64', 'Development',
        (Quote "-Project=$ProjectFile"), '-WaitMutex', '-FromMsBuild') -join ' ') `
        -NoNewWindow -PassThru -RedirectStandardOutput $log -RedirectStandardError $err
    $process.WaitForExit()
}
catch { Write-Output $_.Exception.Message; exit 2 }
if (Test-Path $err) {
    Get-Content -Encoding UTF8 $err | Add-Content -Encoding UTF8 $log
    Remove-Item -Force $err
}

$errors = @(Select-String -Path $log -Pattern 'error C[0-9]+|error LNK[0-9]+|: error|: fatal error' |
    Select-Object -First 40 -ExpandProperty Line)
$errors | ForEach-Object { Write-Output $_ }
if (Select-String -Path $log -Pattern 'Result: Succeeded' -Quiet) {
    Write-Output 'BUILD OK'
    exit 0
}
Write-Output "BUILD FAILED - see $log"
exit 1
