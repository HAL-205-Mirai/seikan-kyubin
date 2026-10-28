#!/usr/bin/env bash
# Runs the FlightControl automation tests headless against the compiled editor module.
# Usage: Scripts/run_tests.sh [TestFilter]   (default: FlightControl)
set -u
FILTER="${1:-FlightControl}"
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
UE_CMD="${UE_CMD:-$UE_ROOT/Engine/Binaries/Win64/UnrealEditor-Cmd.exe}"
OUT="$ROOT/Saved/FlightTests"
rm -rf "$OUT/report"
mkdir -p "$OUT"
# Stop a hung run the way run_tests.ps1 does; the report is parsed below either way.
timeout "${TEST_TIMEOUT:-3600}" "$UE_CMD" "$(cygpath -w "$PROJECT")" \
  -ExecCmds="Automation RunTests $FILTER" \
  -TestExit="Automation Test Queue Empty" \
  -ReportExportPath="$(cygpath -w "$OUT/report")" \
  -unattended -nullrhi -nosplash -nosound -stdout -FullStdOutLogOutput \
  > "$OUT/run.log" 2>&1
TEST_EXIT=$?
if [ "$TEST_EXIT" -eq 124 ]; then
  echo "TIMEOUT"
fi
python - "$OUT/report/index.json" "$OUT/run.log" <<'PY'
import io, json, sys
report, log = sys.argv[1], sys.argv[2]
try:
    data = json.load(io.open(report, encoding="utf-8-sig"))
except (OSError, ValueError) as error:
    print("NO REPORT (%s) - see %s" % (error, log))
    sys.exit(2)
for test in data.get("tests", []):
    print("%-8s %s" % (test.get("state"), test.get("fullTestPath")))
    if test.get("state") != "Success":
        for entry in test.get("entries", []):
            event = entry.get("event", {})
            print("         %s: %s" % (event.get("type"), event.get("message")))
ok, bad, skipped = data.get("succeeded", 0), data.get("failed", 0), data.get("notRun", 0)
print("RESULT succeeded=%d failed=%d notRun=%d" % (ok, bad, skipped))
sys.exit(0 if ok > 0 and bad == 0 and skipped == 0 else 1)
PY
