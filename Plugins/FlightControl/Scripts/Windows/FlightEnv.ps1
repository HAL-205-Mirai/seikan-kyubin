# Shared helpers for the FlightControl Windows runners (Scripts\*.bat). Windows PowerShell 5.1, no Python or Git Bash needed.
# Dot-source it: . "$PSScriptRoot\FlightEnv.ps1"

$ErrorActionPreference = 'Stop'

# The plugin folder is Scripts\Windows\..\..; the repository root is the plugin folder's parent's parent.
$PluginRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$ProjectRoot = (Resolve-Path (Join-Path $PluginRoot '..\..')).Path
$ConfigFile = Join-Path $PluginRoot 'Scripts\testing.config.json'
$projects = @(Get-ChildItem -File -Filter *.uproject -Path $ProjectRoot)
if ($projects.Count -ne 1) { throw "Expected exactly one .uproject in $ProjectRoot" }
$ProjectFile = $projects[0].FullName
$EditorTarget = [IO.Path]::GetFileNameWithoutExtension($ProjectFile) + 'Editor'

# The engine root (the folder that contains Engine\): the ueRoot in Scripts\testing.config.json if set,
# otherwise UE_ROOT, otherwise the Epic Games Launcher install of the engine version named in the .uproject
# (registry), otherwise the default launcher folder.
function Find-UnrealEngine {
    if (Test-Path $ConfigFile) {
        try { $config = Get-Content -Raw -Encoding UTF8 $ConfigFile | ConvertFrom-Json }
        catch { throw "Could not read $($ConfigFile): $($_.Exception.Message)" }
        if ($config -and $config.ueRoot) {
            $ueRoot = [string]$config.ueRoot
            if (-not (Test-Path (Join-Path $ueRoot 'Engine'))) {
                throw "ueRoot in $($ConfigFile) is '$ueRoot' but it has no Engine folder."
            }
            return $ueRoot
        }
    }
    if ($env:UE_ROOT) {
        if (Test-Path (Join-Path $env:UE_ROOT 'Engine')) { return $env:UE_ROOT }
        throw "UE_ROOT is set to '$($env:UE_ROOT)' but it has no Engine folder."
    }
    $version = (Get-Content -Raw -Encoding UTF8 $ProjectFile | ConvertFrom-Json).EngineAssociation
    $key = "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$version"
    if (Test-Path $key) {
        $installed = (Get-ItemProperty $key).InstalledDirectory
        if ($installed -and (Test-Path (Join-Path $installed 'Engine'))) { return $installed }
    }
    $default = Join-Path $env:ProgramFiles "Epic Games\UE_$version"
    if (Test-Path (Join-Path $default 'Engine')) { return $default }
    throw "Unreal Engine $version not found. Install it with the Epic Games Launcher, or set ueRoot in Scripts\testing.config.json (see testing.config.json.example), or UE_ROOT, to the folder that contains Engine\."
}

# An engine executable, or the override in the named environment variable (UE_BUILD, UE_CMD, UE_EDITOR).
function Get-EngineTool([string]$OverrideVariable, [string]$RelativePath) {
    $override = [Environment]::GetEnvironmentVariable($OverrideVariable)
    if ($override) { return $override }
    return Join-Path (Find-UnrealEngine) $RelativePath
}

# True when an editor (or UnrealEditor-Cmd) has this project open.
function Test-ProjectEditorOpen {
    $open = @(Get-CimInstance Win32_Process |
        Where-Object {
            ($_.Name -eq 'UnrealEditor.exe' -or $_.Name -eq 'UnrealEditor-Cmd.exe') -and
            $_.CommandLine -and
            $_.CommandLine.IndexOf($ProjectFile, [StringComparison]::OrdinalIgnoreCase) -ge 0
        })
    return $open.Count -gt 0
}

# Starts an editor, waits up to TimeoutSeconds and returns its exit code, or 124 after a timeout
# (like coreutils timeout). Prints "editor exit=<code>"; after a timeout also prints TIMEOUT and
# stops only the editor this runner started.
# Arguments must already be quoted where they contain spaces: Windows PowerShell joins them with spaces.
function Invoke-EditorWithTimeout {
    param(
        [string]$Exe,
        [string[]]$Arguments,
        [int]$TimeoutSeconds,
        [string]$StdOut,
        [string]$StdErr
    )
    $start = @{ FilePath = $Exe; ArgumentList = ($Arguments -join ' '); PassThru = $true }
    if ($StdOut) {
        $start.NoNewWindow = $true
        $start.RedirectStandardOutput = $StdOut
        $start.RedirectStandardError = $StdErr
    }
    $process = Start-Process @start
    $null = $process.Handle  # keeps ExitCode readable after the process ends
    if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
        Write-Host 'editor exit=124'
        Write-Host 'TIMEOUT'
        # Kill only the process this runner started: never another editor of this project. The editor may have exited
        # between the wait timing out and the kill; that is not an error, and it must not skip the caller's restore.
        try { $process.Kill() } catch [System.InvalidOperationException] { }
        $process.WaitForExit()
        return 124
    }
    $process.WaitForExit()
    Write-Host ('editor exit=' + $process.ExitCode)
    return $process.ExitCode
}

# Puts the player's saves back from a backup the editor left pending: it died or was killed before its own
# restore. Runs save_guard.py with the engine's bundled Python and returns its exit code (0 also when there was
# nothing to restore). Its line (RESTORED / NOTHING TO RESTORE) and any error go to the console.
function Restore-PlayerSaves {
    $python = Join-Path (Find-UnrealEngine) 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe'
    $guard = Join-Path $PluginRoot 'Scripts\Editor\Lib\save_guard.py'
    $saves = Join-Path $ProjectRoot 'Saved\SaveGames'
    $backup = Join-Path $ProjectRoot 'Saved\FlightTests\save_backup'
    & $python -I $guard restore $saves $backup | Write-Host
    return $LASTEXITCODE
}

# Quotes one command-line argument for Start-Process.
function Quote([string]$Text) { return '"' + $Text + '"' }
