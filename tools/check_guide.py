#!/usr/bin/env python3
"""Checks docs/REIMPLEMENTATION.md and docs/reimplementation/*.md against the sources: every path in backticks exists, every link leads to a file (and
heading), and every name in backticks with an underscore, and every Struct.field, occurs in the code, and "`function` (src/file.c)" names the file that
defines it. Prints file:line and exits 1 on a problem.

usage: check_guide.py [--root .]"""
import re
import sys
from pathlib import Path

CODE_DIRS = ("src", "runtime", "harness", "tools", "tests")
CODE_SUFFIXES = (".c", ".h", ".py", ".inc", ".java")
SPAN = re.compile(r"`([^`\n]+)`")
PATH = re.compile(r"^(?:src|runtime|harness|tools|tests|docs)/[\w./<>*-]+$")
NAME = re.compile(r"^[A-Za-z]\w*_\w+$")
FIELD = re.compile(r"^([A-Z]\w+)\.([a-z]\w*)(?:\[.*\])?$")
CREDIT = re.compile(r"`(\w+)` \(`?(src/[\w/]+\.c)")
DEFINED = re.compile(r"^DECOMP\([^,]+,[^,]+, *(\w+),", re.M)
LINK = re.compile(r"\]\(([^)#\s]*)(?:#([^)\s]+))?\)")


def slug(heading):
    return re.sub(r"[^\w\- ]", "", heading.strip().lower()).replace(" ", "-")


def headings(path):
    return {slug(m.group(1)) for m in re.finditer(r"^#+ +(.*)$", path.read_text(encoding="utf-8"), re.M)}


def check(root):
    root = Path(root)
    words, structs = set(), {}
    for d in CODE_DIRS:
        for p in (root / d).rglob("*"):
            if p.suffix in CODE_SUFFIXES and p.name != "check_guide.py" and p.name != "test_check_guide.py":
                words |= set(re.findall(r"\w+", p.read_text(encoding="utf-8", errors="replace")))
    home = {f: str(p.relative_to(root)) for p in (root / "src").rglob("*.c") for f in DEFINED.findall(p.read_text(encoding="utf-8"))}
    header = root / "src" / "stars.h"
    if header.is_file():
        structs = {m.group(1) for m in re.finditer(r"\bstruct (\w+)", header.read_text(encoding="utf-8"))}
    guide = sorted((root / "docs" / "reimplementation").glob("*.md"))
    if (root / "docs" / "REIMPLEMENTATION.md").is_file():
        guide.insert(0, root / "docs" / "REIMPLEMENTATION.md")
    errs = [] if guide else ["no guide found"]
    for p in guide:
        fenced = False
        for n, line in enumerate(p.read_text(encoding="utf-8").splitlines(), start=1):
            if line.lstrip().startswith("```"):
                fenced = not fenced
            if fenced:
                continue
            where = f"{p.relative_to(root)}:{n}"
            for span in SPAN.findall(line):
                field = FIELD.match(span)
                if PATH.match(span):
                    if not re.search(r"[<>*]", span) and not (root / span).exists():
                        errs.append(f"{where}: no file {span}")
                elif field and field.group(1) in structs:
                    if field.group(2) not in words:
                        errs.append(f"{where}: no field {span}")
                elif NAME.match(span) and span not in words:
                    errs.append(f"{where}: no name {span}")
            for name, file in CREDIT.findall(line):
                if home.get(name, file) != file:
                    errs.append(f"{where}: {name} is in {home[name]}")
            for target, anchor in LINK.findall(line):
                if re.match(r"\w+:", target):
                    continue
                file = (p.parent / target) if target else p
                if not file.exists():
                    errs.append(f"{where}: dead link {target}")
                elif anchor and file.suffix == ".md" and anchor not in headings(file):
                    errs.append(f"{where}: no heading {target}#{anchor}")
    return errs


def main(argv):
    errs = check(argv[1] if len(argv) == 2 and argv[0] == "--root" else ".")
    print("\n".join(errs) if errs else "check_guide: ok")
    return 1 if errs else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
