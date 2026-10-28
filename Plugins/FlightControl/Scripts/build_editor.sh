#!/usr/bin/env bash
# Compiles the unrealprojEditor target. Close this project's Unreal Editor first:
# Live Coding holds a global lock and the module DLL is loaded.
set -u
PLUGIN_DIR="$(cd "$(dirname "$0")/.." && pwd)"
ROOT="$(cd "$PLUGIN_DIR/../.." && pwd)"
PROJECTS=("$ROOT"/*.uproject)
if [ "${#PROJECTS[@]}" -ne 1 ] || [ ! -f "${PROJECTS[0]}" ]; then
  echo "Expected exactly one .uproject in $ROOT" >&2
  exit 2
fi
PROJECT="${PROJECTS[0]}"
TARGET="$(basename "$PROJECT" .uproject)Editor"
UE_ROOT="${UE_ROOT:-/d/Program Files/Epic Games/UE_5.7}"
UE_ROOT="$(cygpath -u "$UE_ROOT")"
BUILD_BAT="${UE_BUILD:-$UE_ROOT/Engine/Build/BatchFiles/Build.bat}"
LOG_DIR="$ROOT/Saved/Build"
mkdir -p "$LOG_DIR"

# True when an editor (or UnrealEditor-Cmd) has this project open.
project_editor_open() {
  local project_win
  project_win="$(cygpath -w "$PROJECT")"
  FLIGHT_PROJECT_PATH="$project_win" powershell.exe -NoProfile -NonInteractive -Command '
    $project = $env:FLIGHT_PROJECT_PATH
    $open = @(Get-CimInstance Win32_Process | Where-Object {
      ($_.Name -eq "UnrealEditor.exe" -or $_.Name -eq "UnrealEditor-Cmd.exe") -and
      $_.CommandLine -and
      $_.CommandLine.IndexOf($project, [System.StringComparison]::OrdinalIgnoreCase) -ge 0
    })
    if ($open.Count -gt 0) { exit 0 } else { exit 1 }
  '
}

if project_editor_open; then
  echo "Close this project's Unreal Editor first (Live Coding lock)."
  exit 3
fi
"$BUILD_BAT" "$TARGET" Win64 Development -Project="$(cygpath -w "$PROJECT")" \
  -WaitMutex -FromMsBuild > "$LOG_DIR/build.log" 2>&1
grep -E "error C[0-9]+|error LNK[0-9]+|: error|: fatal error" "$LOG_DIR/build.log" | head -40
if grep -q "Result: Succeeded" "$LOG_DIR/build.log"; then
  echo "BUILD OK"
else
  echo "BUILD FAILED - see $LOG_DIR/build.log"
  exit 1
fi
