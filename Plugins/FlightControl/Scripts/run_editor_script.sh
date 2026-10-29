#!/usr/bin/env bash
# Runs one editor Python script in a fresh editor window and prints its failed checks.
# The script writes its JSON result and quits the editor itself.
# Usage: Scripts/run_editor_script.sh <script.py> <result json, relative to Saved/> [timeout seconds]
set -u
if [ "$#" -lt 2 ]; then
  echo "Usage: $0 <script.py> <result json, relative to Saved/> [timeout seconds]" >&2
  exit 2
fi
SCRIPT="$1"
RESULT="$2"
TIMEOUT="${3:-900}"
if [ ! -f "$SCRIPT" ]; then
  echo "No such script: $SCRIPT" >&2
  exit 2
fi
PLUGIN_DIR="$(cd "$(dirname "$0")/.." && pwd)"
ROOT="$(cd "$PLUGIN_DIR/../.." && pwd)"
PROJECTS=("$ROOT"/*.uproject)
if [ "${#PROJECTS[@]}" -ne 1 ] || [ ! -f "${PROJECTS[0]}" ]; then
  echo "Expected exactly one .uproject in $ROOT" >&2
  exit 2
fi
PROJECT="${PROJECTS[0]}"
UE_ROOT="${UE_ROOT:-/d/Program Files/Epic Games/UE_5.7}"
UE_ROOT="$(cygpath -u "$UE_ROOT")"
UE_EDITOR="${UE_EDITOR:-$UE_ROOT/Engine/Binaries/Win64/UnrealEditor.exe}"
SCRIPT_ABS="$(cd "$(dirname "$SCRIPT")" && pwd)/$(basename "$SCRIPT")"
OUT="$ROOT/Saved/$RESULT"
LOG="$ROOT/Saved/SmokeLogs/$(basename "$SCRIPT" .py).log"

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
  echo "Close this project's Unreal Editor first."
  exit 3
fi

mkdir -p "$(dirname "$OUT")" "$(dirname "$LOG")"
rm -f "$OUT"
# timeout ends only the editor it starts (by PID), never another editor.
FLIGHT_QUIT_WHEN_DONE=1 FLIGHT_RESULT="$(cygpath -w "$OUT")" \
  timeout "$TIMEOUT" "$UE_EDITOR" "$(cygpath -w "$PROJECT")" \
  -ExecutePythonScript="$(cygpath -w "$SCRIPT_ABS")" \
  -unattended -UseFixedTimeStep -FPS=120 -nosplash -windowed -ResX=1280 -ResY=720 \
  -ABSLOG="$(cygpath -w "$LOG")" > /dev/null 2>&1
EDITOR_EXIT=$?
echo "editor exit=$EDITOR_EXIT"
if [ "$EDITOR_EXIT" -eq 124 ]; then
  echo "TIMEOUT"
fi
python - "$OUT" "$LOG" <<'PY'
import io, json, sys
path, log = sys.argv[1], sys.argv[2]
try:
    data = json.load(io.open(path, encoding="utf-8-sig"))
except (OSError, ValueError) as error:
    print("NO RESULT (%s) - see %s" % (error, log))
    print("NOT OK")
    sys.exit(2)
# Most smokes write {"checks": {...}, "ok": ...}; some write checks as a list of {"name", "passed"};
# some scripts write their booleans flat.
checks = data.get("checks")
if isinstance(checks, list):
    checks = {c.get("name"): c.get("passed") for c in checks}
elif not isinstance(checks, dict):
    checks = {k: v for k, v in data.items() if isinstance(v, bool) and k not in ("ok", "error")}
for name, passed in sorted(checks.items()):
    if not passed:
        print("FAIL", name)
if data.get("error"):
    print("ERROR", data["error"])
ok = data.get("ok") is True
print("OK" if ok else "NOT OK")
sys.exit(0 if ok else 1)
PY
