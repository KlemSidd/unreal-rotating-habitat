#!/usr/bin/env bash
# Build the plugin and run its automation tests against one Unreal Engine install.
#
#   Tools/ci/build_and_test.sh <engine root> [work dir]
#
# <engine root> holds Engine/ (for example /opt/unreal-engine or C:/UE_5.8).
# Steps:
#   1. RunUAT BuildPlugin -StrictIncludes: the strict, standalone plugin build Epic uses for releases.
#   2. A throwaway host project with the plugin in Plugins/, built for the editor.
#   3. "Automation RunTests RotatingHabitat" headless, then the JSON report is checked.
# Exits non-zero if any step fails or any test does not pass.
set -euo pipefail

ENGINE="$(cd "${1:?usage: build_and_test.sh <engine root> [work dir]}" && pwd)"
WORK="${2:-$(mktemp -d)}"
PLUGIN_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
PLUGIN="$PLUGIN_DIR/RotatingHabitat.uplugin"

case "$(uname -s)" in
  Linux)  PLATFORM=Linux; UAT="$ENGINE/Engine/Build/BatchFiles/RunUAT.sh"; BUILD="$ENGINE/Engine/Build/BatchFiles/Linux/Build.sh"; EDITOR="$ENGINE/Engine/Binaries/Linux/UnrealEditor-Cmd" ;;
  Darwin) PLATFORM=Mac;   UAT="$ENGINE/Engine/Build/BatchFiles/RunUAT.sh"; BUILD="$ENGINE/Engine/Build/BatchFiles/Mac/Build.sh";   EDITOR="$ENGINE/Engine/Binaries/Mac/UnrealEditor-Cmd" ;;
  *)      PLATFORM=Win64; UAT="$ENGINE/Engine/Build/BatchFiles/RunUAT.bat"; BUILD="$ENGINE/Engine/Build/BatchFiles/Build.bat"; EDITOR="$ENGINE/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ;;
esac

mkdir -p "$WORK"
# Engine containers may lack a system Python; the engine ships one.
PYTHON="$(command -v python3 || true)"
if [ -z "$PYTHON" ]; then
  PYTHON="$(find "$ENGINE/Engine/Binaries/ThirdParty/Python3" -path "*bin/python3" -type f 2>/dev/null | head -n 1 || true)"
fi
if [ -z "$PYTHON" ]; then
  echo "no python3 on PATH or in the engine" >&2
  exit 1
fi
echo "== engine $ENGINE"
echo "== work   $WORK"

echo "== 1/3 BuildPlugin"
"$UAT" BuildPlugin -Plugin="$PLUGIN" -Package="$WORK/Package" -TargetPlatforms="$PLATFORM" -Rocket -unattended -StrictIncludes 2>&1 | tee "$WORK/buildplugin.log"
"$PYTHON" "$PLUGIN_DIR/Tools/ci/check_compile_log.py" "$WORK/buildplugin.log"

echo "== 2/3 host project"
HOST="$WORK/HostProject"
rm -rf "$HOST"
mkdir -p "$HOST/Plugins"
cp -R "$PLUGIN_DIR" "$HOST/Plugins/RotatingHabitat"
rm -rf "$HOST/Plugins/RotatingHabitat/.git" "$HOST/Plugins/RotatingHabitat/Binaries" "$HOST/Plugins/RotatingHabitat/Intermediate"
cat > "$HOST/HostProject.uproject" <<'JSON'
{
	"FileVersion": 3,
	"Category": "",
	"Description": "Throwaway host for RotatingHabitat CI.",
	"Plugins": [
		{ "Name": "RotatingHabitat", "Enabled": true }
	]
}
JSON
"$BUILD" UnrealEditor "$PLATFORM" Development -Project="$HOST/HostProject.uproject" -WaitMutex 2>&1 | tee "$WORK/hostbuild.log"
"$PYTHON" "$PLUGIN_DIR/Tools/ci/check_compile_log.py" "$WORK/hostbuild.log"

echo "== 3/3 automation tests"
REPORT="$WORK/Report"
rm -rf "$REPORT"
set +e
"$EDITOR" "$HOST/HostProject.uproject" \
  -ExecCmds="Automation RunTests RotatingHabitat;Quit" \
  -ReportExportPath="$REPORT" \
  -nullrhi -unattended -nopause -nosplash -nosound -stdout -FullStdOutLogOutput -log="RotatingHabitatTests.log"
EDITOR_EXIT=$?
set -e
echo "editor exit $EDITOR_EXIT (the report decides)"
"$PYTHON" "$PLUGIN_DIR/Tools/ci/check_report.py" "$REPORT/index.json"
