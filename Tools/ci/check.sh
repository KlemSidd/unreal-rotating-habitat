#!/usr/bin/env bash
# Every check that needs no Unreal Engine. CI's "Checks (no engine)" job runs exactly this.
#
#   bash Tools/ci/check.sh
#
# Needs python3, clang-format 18.1.8 (pip install clang-format==18.1.8) and shellcheck on PATH.
# It does not compile the plugin; Tools/ci/build_and_test.sh does that against an engine.
set -euo pipefail

PLUGIN_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$PLUGIN_DIR"

echo "== plugin descriptor"
python3 Tools/ci/check_uplugin.py

echo "== source rules"
python3 Tools/ci/check_source.py

echo "== license headers"
missing=0
while IFS= read -r f; do
  if [[ "$(head -n 1 "$f")" != *"MIT License"* ]]; then
    echo "missing license header: $f"
    missing=1
  fi
done < <(git ls-files '*.h' '*.cpp' '*.cs')
if [ "$missing" -ne 0 ]; then
  exit 1
fi

echo "== clang-format"
git ls-files '*.h' '*.cpp' | xargs clang-format --dry-run --Werror

echo "== shellcheck"
shellcheck Tools/ci/*.sh

echo "all engine-free checks passed"
