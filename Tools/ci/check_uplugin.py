#!/usr/bin/env python3
"""Sanity checks on RotatingHabitat.uplugin that need no engine.

- valid JSON, FileVersion 3
- VersionName is semantic (x.y.z) and matches the newest CHANGELOG release
- no EngineVersion pin, so one source tree loads in every supported engine
- every module listed has Source/<Module>/<Module>.Build.cs, and vice versa
"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main() -> int:
    errors = []
    plugin = json.loads((ROOT / "RotatingHabitat.uplugin").read_text(encoding="utf-8"))
    if plugin.get("FileVersion") != 3:
        errors.append("FileVersion must be 3")
    version = plugin.get("VersionName", "")
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        errors.append(f"VersionName {version!r} is not x.y.z")
    if "EngineVersion" in plugin:
        errors.append("EngineVersion pins one engine; leave it out so 5.8 and 5.9 both load the plugin")
    changelog = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    released = re.findall(r"^## \[(\d+\.\d+\.\d+)\]", changelog, flags=re.M)
    if not released or released[0] != version:
        errors.append(f"newest CHANGELOG release {released[:1]} does not match VersionName {version}")
    listed = {m["Name"] for m in plugin.get("Modules", [])}
    on_disk = {p.parent.name for p in (ROOT / "Source").glob("*/*.Build.cs")}
    if listed != on_disk:
        errors.append(f"modules in .uplugin {sorted(listed)} differ from Source/ {sorted(on_disk)}")
    for error in errors:
        print("error:", error)
    if not errors:
        print(f"RotatingHabitat.uplugin {version}: ok")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
