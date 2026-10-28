# Runs the FlightControl automation tests headless against the compiled editor module and prints
# each test, as run_tests.sh does.
# Usage: Scripts\run_tests.bat [TestFilter]   (default: FlightControl)
param([string]$Filter = 'FlightControl')
. "$PSScriptRoot\FlightEnv.ps1"

try { $editorCmd = Get-EngineTool 'UE_CMD' 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe' }
catch { Write-Output $_.Exception.Message; exit 2 }

$out = Join-Path $ProjectRoot 'Saved\FlightTests'
$report = Join-Path $out 'report'
$log = Join-Path $out 'run.log'
if (Test-Path $report) { Remove-Item -Recurse -Force $report }
New-Item -ItemType Directory -Force $out | Out-Null
$timeout = 3600
if ($env:TEST_TIMEOUT) { $timeout = [int]$env:TEST_TIMEOUT }

$null = Invoke-EditorWithTimeout -Exe $editorCmd -TimeoutSeconds $timeout -StdOut $log -StdErr (Join-Path $out 'run.err.log') -Arguments @(
    (Quote $ProjectFile),
    ('-ExecCmds="Automation RunTests ' + $Filter + '"'),
    '-TestExit="Automation Test Queue Empty"',
    ('-ReportExportPath=' + (Quote $report)),
    '-unattended', '-nullrhi', '-nosplash', '-nosound', '-stdout', '-FullStdOutLogOutput')

try { $data = Get-Content -Raw -Encoding UTF8 (Join-Path $report 'index.json') | ConvertFrom-Json }
catch {
    Write-Output "NO REPORT ($($_.Exception.Message)) - see $log"
    exit 2
}
foreach ($test in $data.tests) {
    Write-Output ('{0,-8} {1}' -f $test.state, $test.fullTestPath)
    if ($test.state -ne 'Success') {
        foreach ($entry in $test.entries) {
            Write-Output ('         {0}: {1}' -f $entry.event.type, $entry.event.message)
        }
    }
}
$ok = [int]$data.succeeded
$bad = [int]$data.failed
$skipped = [int]$data.notRun
Write-Output ('RESULT succeeded={0} failed={1} notRun={2}' -f $ok, $bad, $skipped)
if ($ok -gt 0 -and $bad -eq 0 -and $skipped -eq 0) { exit 0 }
exit 1
