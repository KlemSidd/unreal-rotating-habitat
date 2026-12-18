#!/usr/bin/env python3
"""Fail unless an Unreal automation report ran RotatingHabitat tests and all passed.

    check_report.py <Report/index.json>
"""

import json
import sys
from pathlib import Path


def main() -> int:
    path = Path(sys.argv[1])
    if not path.exists():
        print(f"no automation report at {path}")
        return 1
    # Unreal writes the report with a UTF-8 BOM on some platforms.
    report = json.loads(path.read_text(encoding="utf-8-sig"))
    tests = [t for t in report.get("tests", []) if t.get("fullTestPath", "").startswith("RotatingHabitat.")]
    if not tests:
        print("no RotatingHabitat tests ran")
        return 1
    failed = 0
    for test in tests:
        state = test.get("state")
        print(f"{state:8} {test['fullTestPath']}")
        for entry in test.get("entries", []):
            event = entry.get("event", {})
            if event.get("type") in ("Error", "Warning") or (event.get("type") == "Info" and "drift" in event.get("message", "")):
                print(f"         {event.get('type')}: {event.get('message')}")
        if state != "Success":
            failed += 1
    print(f"{len(tests) - failed}/{len(tests)} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
