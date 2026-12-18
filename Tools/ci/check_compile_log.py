#!/usr/bin/env python3
"""Fail when an engine build log holds a deprecation or unsafe-cast diagnostic in this plugin's files.

Engine headers are full of both, so warnings as errors would be noise. Only a diagnostic whose file
is under Source/RotatingHabitat* (and not under Engine/Source or Engine/Plugins) fails.

  check_compile_log.py <log> [<log> ...]
  check_compile_log.py --self-test

Fails on:
- Clang: "path:line:col: warning: ..." whose message holds "deprecated" (any case), or one of
  [-Wfloat-conversion], [-Wimplicit-float-conversion], [-Wimplicit-int-float-conversion],
  [-Wimplicit-int-conversion], [-Wc++11-narrowing]
- MSVC: "path(line): warning C4996" (deprecated), C4244 or C4838 (conversions)
"note:" lines and "In file included from" lines never fail by themselves.
"""

import re
import sys

CLANG = re.compile(r"^(?P<path>.+?):\d+(?::\d+)?: warning: (?P<message>.*)$")
MSVC = re.compile(r"^(?P<path>.+?)\(\d+(?:,\d+)?\)\s*: warning C(?:4996|4244|4838)\b")
CLANG_CAST_FLAGS = (
    "[-Wfloat-conversion]",
    "[-Wimplicit-float-conversion]",
    "[-Wimplicit-int-float-conversion]",
    "[-Wimplicit-int-conversion]",
    "[-Wc++11-narrowing]",
)
ENGINE_MARKERS = ("Engine/Source", "Engine\\Source", "Engine/Plugins", "Engine\\Plugins")
PLUGIN_MARKERS = ("Source/RotatingHabitat", "Source\\RotatingHabitat")


def is_plugin_file(path: str) -> bool:
    if any(marker in path for marker in ENGINE_MARKERS):
        return False
    return any(marker in path for marker in PLUGIN_MARKERS)


def plugin_diagnostics(lines):
    """Yield every line that is a deprecation or unsafe-cast diagnostic located in a plugin file."""
    for line in lines:
        line = line.rstrip("\r\n")
        match = MSVC.match(line)
        if match is None:
            match = CLANG.match(line)
            if match is None:
                continue
            message = match.group("message")
            if "deprecated" not in message.lower() and not any(flag in message for flag in CLANG_CAST_FLAGS):
                continue
        if is_plugin_file(match.group("path")):
            yield line


def self_test() -> int:
    plugin_cpp = "Source/RotatingHabitat/Private/RotatingHabitatShapeComponent.cpp"
    cast = "implicit conversion loses integer precision: 'int' to 'uint8' [-Wimplicit-int-conversion]"
    cases = [
        (f"{plugin_cpp}:10:5: warning: 'Bar' is deprecated: use Baz [-Wdeprecated-declarations]", True),
        ("C:\\Plugin\\Source\\RotatingHabitatVehicles\\Private\\Bar.cpp(12): warning C4996: 'Old': was declared deprecated", True),
        ("Source/RotatingHabitatVehicles/Private/Bar.cpp(12): warning C4996: 'Old': was declared deprecated", True),
        ("Source/RotatingHabitat/Private/Bar.cpp(12): warning C4244: 'argument': conversion from 'double' to 'float'", True),
        ("Source/RotatingHabitat/Private/Bar.cpp(12): warning C4838: conversion from 'double' to 'float' requires a narrowing", True),
        (f"In file included from {plugin_cpp}:1:\n"
         "/opt/ue/Engine/Source/Runtime/Core/Public/Foo.h:20:3: warning: 'Old' is deprecated [-Wdeprecated-declarations]", False),
        (f"{plugin_cpp}:10:5: warning: unused variable 'X' [-Wunused-variable]", False),
        (f"{plugin_cpp}:10:5: note: 'Bar' has been explicitly marked deprecated here", False),
        (f"{plugin_cpp}:51:30: warning: {cast}", True),
        (f"{plugin_cpp}:51:30: warning: implicit conversion from 'double' to 'float' [-Wimplicit-float-conversion]", True),
        (f"/opt/ue/Engine/Source/Runtime/Chaos/Public/VehicleUtility.h:68:30: warning: {cast}", False),
        ("", False),
    ]
    failed = False
    for text, expect_fail in cases:
        got = bool(list(plugin_diagnostics(text.splitlines())))
        if got != expect_fail:
            print(f"error: self-test expected fail={expect_fail}, got {got} for: {text!r}")
            failed = True
    if failed:
        return 1
    print("self-test ok")
    return 0


def main(argv) -> int:
    if argv == ["--self-test"]:
        return self_test()
    if not argv:
        print("usage: check_compile_log.py <log> [<log> ...] | --self-test", file=sys.stderr)
        return 2
    errors = []
    for path in argv:
        with open(path, encoding="utf-8", errors="replace") as handle:
            errors.extend(f"{path}: {line}" for line in plugin_diagnostics(handle))
    for error in errors:
        print("error: deprecation or unsafe cast in plugin code:", error)
    if not errors:
        print("compile logs: no plugin deprecations or unsafe casts")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
