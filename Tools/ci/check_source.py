#!/usr/bin/env python3
"""Reject known Unreal C++ anti-patterns in Source/ without an engine.

Scans every Source/**/*.h and Source/**/*.cpp (not Build.cs). Comments are
removed before the code rules run, so prose cannot trip them. Each finding is
printed as `error: <id>: <path>:<line>: <message>`.

    check_source.py               scan the repository
    check_source.py --self-test   scan the repository, then prove every rule
                                  fires on a synthetic file that breaks only it
"""

import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

MONOLITHIC_HEADERS = {"Engine.h", "EngineMinimal.h", "UnrealEd.h", "Core.h", "Slate.h", "Editor.h"}
WORLD_SCAN = r"\b(GetAllActorsOfClass|GetAllActorsWithInterface|GetAllActorsOfClassWithTag|TActorIterator|TObjectIterator|ForEachObjectOfClass)\b"
BANNED_CALL = re.compile(r"\b(malloc\s*\(|free\s*\(|goto\b|dynamic_cast\b|throw\b|try\b)")
C_STYLE_CAST = re.compile(r"(?<![\w>])\((float|double|int|int32|int64|uint8|uint16|uint32|uint64|bool)\)")
# A member declaration: raw A*/U* pointer, no parentheses (so not a function), ends the statement.
RAW_UOBJECT = re.compile(r"\b[AU][A-Z][A-Za-z0-9]*\s*\*(?!\*)\s*[A-Za-z_]\w*[^()]*;\s*$")
PHYSICS_THREAD_FILE = "RotatingHabitatVehicleSimulation.cpp"
PHYSICS_THREAD_BANNED = re.compile(
    r"\b(ARotatingHabitat|NewObject|SpawnActor|LoadObject|StaticLoadObject|TActorIterator)\b|\bGetOwner\s*\(|\bCast\s*<\s*[UA]"
)
GENERATED_MACRO = re.compile(r"\b(UCLASS|USTRUCT|UENUM|UINTERFACE)\s*\(")
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*(?:"([^"]*)"|<([^>]*)>|(.*))', re.M)

RULES = [
    "global-using",
    "monolithic-include",
    "cpp-first-include",
    "generated-last",
    "inline-generated",
    "public-includes-private",
    "world-scan",
    "raw-uobject-member",
    "new-uobject",
    "banned-call",
    "c-style-cast",
    "actor-tick",
    "physics-thread-uobject",
    "pragma-once",
    "warning-suppression",
]


def strip_comments(text: str, blank_strings: bool) -> str:
    """Remove // and /* */ comments, keeping every newline so line numbers hold.

    With blank_strings, the inside of string and character literals is blanked too.
    """
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        two = text[i : i + 2]
        if two == "//":
            while i < n and text[i] != "\n":
                i += 1
        elif two == "/*":
            end = text.find("*/", i + 2)
            end = n if end == -1 else end + 2
            out.append("".join("\n" if ch == "\n" else " " for ch in text[i:end]))
            i = end
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            literal = text[i:j]
            if blank_strings and len(literal) > 2:
                literal = literal[0] + " " * (len(literal) - 2) + literal[-1]
            out.append(literal)
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def includes(stripped: str):
    """(line, path or raw text) for every #include, in order."""
    found = []
    for match in INCLUDE.finditer(stripped):
        line = stripped.count("\n", 0, match.start()) + 1
        found.append((line, match.group(1) or match.group(2) or (match.group(3) or "").strip()))
    return found


def find_header(root: Path, name: str):
    for candidate in sorted((root / "Source").rglob(name)):
        return candidate
    return None


def scan_file(root: Path, path: Path):
    rel = path.relative_to(root).as_posix()
    parts = rel.split("/")
    is_header = path.suffix == ".h"
    in_tests = "Tests" in parts[:-1] and "Private" in parts[:-1]
    in_public = "Public" in parts[:-1]
    raw = path.read_text(encoding="utf-8")
    with_strings = strip_comments(raw, blank_strings=False)
    code = strip_comments(raw, blank_strings=True)
    code_lines = code.split("\n")
    errors = []

    def add(rule, line, message):
        errors.append((rule, rel, line, message))

    inc = includes(with_strings)

    for number, line in enumerate(code_lines, 1):
        if re.match(r"using\s", line):
            add("global-using", number, "file-scope using; put it inside a function (unity builds leak it)")
        if not in_tests:
            for hit in re.finditer(WORLD_SCAN, line):
                add("world-scan", number, f"{hit.group(1)} scans the world; keep a registry instead")
        if is_header and not in_tests and RAW_UOBJECT.search(line):
            add("raw-uobject-member", number, "raw UObject pointer member; use TObjectPtr or TWeakObjectPtr")
        if re.search(r"\bnew\s+[UA][A-Z]", line):
            add("new-uobject", number, "new on a UObject; use NewObject or SpawnActor")
        hit = BANNED_CALL.search(line)
        if hit:
            add("banned-call", number, f"{hit.group(1).strip()} is not allowed")
        hit = C_STYLE_CAST.search(line)
        if hit:
            add("c-style-cast", number, f"C-style cast {hit.group(0)}; use static_cast")
        if re.search(r"PrimaryActorTick\s*\.\s*bCanEverTick\s*=\s*true\b", line):
            add("actor-tick", number, "actor tick enabled; habitats are driven by their components")
        if re.search(r"#\s*pragma\s+(warning|clang\s+diagnostic)\b", line):
            add("warning-suppression", number, "do not suppress warnings; fix them")
        if path.name == PHYSICS_THREAD_FILE:
            hit = PHYSICS_THREAD_BANNED.search(line)
            if hit:
                add("physics-thread-uobject", number, f"{hit.group(0).strip()} on the physics thread")

    for line, name in inc:
        if name in MONOLITHIC_HEADERS:
            add("monolithic-include", line, f"{name} is monolithic; include what you use")
        if in_public and re.search(r"(^|/)Private(/|$)", name):
            add("public-includes-private", line, f"public file includes private path {name}")

    if path.suffix == ".cpp" and not in_tests and not path.name.endswith("Module.cpp") and inc:
        first_line, first = inc[0]
        if first != f"{path.stem}.h":
            add("cpp-first-include", first_line, f'first include must be "{path.stem}.h", not {first}')

    if GENERATED_MACRO.search(code) and (not inc or ".generated.h" not in inc[-1][1]):
        add("generated-last", inc[-1][0] if inc else 1, "the .generated.h include must be the last include")

    if path.suffix == ".cpp" and not in_tests and inc and inc[0][1].endswith(".h"):
        header = find_header(root, Path(inc[0][1]).name)
        if header is not None:
            header_code = strip_comments(header.read_text(encoding="utf-8"), blank_strings=True)
            if "GENERATED_BODY" in header_code and f"UE_INLINE_GENERATED_CPP_BY_NAME({header.stem})" not in code:
                add("inline-generated", 1, f"missing #include UE_INLINE_GENERATED_CPP_BY_NAME({header.stem})")

    if is_header and not any(re.match(r"\s*#\s*pragma\s+once\b", l) for l in raw.split("\n")[:15]):
        add("pragma-once", 1, "header needs #pragma once in its first 15 lines")

    return errors


def scan(root: Path):
    errors = []
    for path in sorted((root / "Source").rglob("*")):
        if path.suffix in (".h", ".cpp"):
            errors.extend(scan_file(root, path))
    return errors


def report(errors) -> None:
    for rule, rel, line, message in errors:
        print(f"error: {rule}: {rel}:{line}: {message}")


LICENSE = "// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.\n\n"
HEADER = LICENSE + '#pragma once\n\n#include "CoreMinimal.h"\n'
CPP = LICENSE + '#include "Foo.h"\n'

# One synthetic file set per rule. Each breaks that rule and nothing else.
FIXTURES = {
    "global-using": {"Source/M/Public/Foo.h": HEADER + "\nusing namespace UE::Math;\n"},
    "monolithic-include": {"Source/M/Public/Foo.h": HEADER + '#include "Engine.h"\n'},
    "cpp-first-include": {"Source/M/Private/Foo.cpp": LICENSE + '#include "Other.h"\n'},
    "generated-last": {
        "Source/M/Public/Foo.h": HEADER + '#include "Other.h"\n\nUCLASS()\nclass UFoo\n{\n};\n',
    },
    "inline-generated": {
        "Source/M/Public/Foo.h": HEADER + '#include "Foo.generated.h"\n\nUCLASS()\nclass UFoo\n{\n\tGENERATED_BODY()\n};\n',
        "Source/M/Private/Foo.cpp": CPP,
    },
    "public-includes-private": {"Source/M/Public/Foo.h": HEADER + '#include "Private/Bar.h"\n'},
    "world-scan": {"Source/M/Private/Foo.cpp": CPP + "\nvoid Scan()\n{\n\tGetAllActorsOfClass(World, Class, Out);\n}\n"},
    "raw-uobject-member": {"Source/M/Public/Foo.h": HEADER + "\nclass FFoo\n{\n\tAActor* Owner;\n};\n"},
    "new-uobject": {"Source/M/Private/Foo.cpp": CPP + "\nvoid Make()\n{\n\tnew UFoo();\n}\n"},
    "banned-call": {"Source/M/Private/Foo.cpp": CPP + "\nvoid Drop(void* P)\n{\n\tfree(P);\n}\n"},
    "c-style-cast": {"Source/M/Private/Foo.cpp": CPP + "\nconst auto X = (float)3;\n"},
    "actor-tick": {"Source/M/Private/Foo.cpp": CPP + "\nAFoo::AFoo()\n{\n\tPrimaryActorTick.bCanEverTick = true;\n}\n"},
    "physics-thread-uobject": {
        "Source/M/Private/RotatingHabitatVehicleSimulation.cpp": LICENSE
        + '#include "RotatingHabitatVehicleSimulation.h"\n\nvoid Tick()\n{\n\tGetOwner();\n}\n',
    },
    "pragma-once": {"Source/M/Public/Foo.h": LICENSE + '#include "CoreMinimal.h"\n'},
    "warning-suppression": {"Source/M/Public/Foo.h": HEADER + "\n#pragma warning(disable : 4100)\n"},
}

CLEAN = {
    "Source/M/Public/Foo.h": HEADER,
    # Every rule's trigger text, but only inside comments and strings.
    "Source/M/Private/Foo.cpp": CPP
    + '\n// using namespace X; new UFoo(); free(P); (float)1; GetAllActorsOfClass\n'
    + '/* #pragma warning(disable : 1) goto try throw */\n'
    + 'const char* Text = "free(P) // new UFoo";\n',
}


def write_files(root: Path, files) -> None:
    for rel, content in files.items():
        target = root / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(content, encoding="utf-8")


def self_test() -> int:
    failures = []
    real = scan(ROOT)
    if real:
        report(real)
        failures.append("the real tree has findings")
    for rule in RULES:
        if rule not in FIXTURES:
            failures.append(f"no fixture for rule {rule}")
            continue
        with tempfile.TemporaryDirectory() as tmp:
            write_files(Path(tmp), FIXTURES[rule])
            ids = {e[0] for e in scan(Path(tmp))}
        if rule not in ids:
            failures.append(f"rule {rule} did not fire on its fixture")
        elif ids != {rule}:
            failures.append(f"fixture for {rule} also tripped {sorted(ids - {rule})}")
    with tempfile.TemporaryDirectory() as tmp:
        write_files(Path(tmp), CLEAN)
        clean = scan(Path(tmp))
    if clean:
        report(clean)
        failures.append("the clean fixture reported errors")
    for failure in failures:
        print("error: self-test:", failure)
    if failures:
        return 1
    print("self-test ok")
    return 0


def main() -> int:
    if sys.argv[1:] == ["--self-test"]:
        return self_test()
    if sys.argv[1:]:
        print("usage: check_source.py [--self-test]", file=sys.stderr)
        return 2
    errors = scan(ROOT)
    report(errors)
    if not errors:
        print("source checks: ok")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
