#!/usr/bin/env python3
"""Regenerates the FN_ lists of src/gamefn.h from the DECOMP lines in the .c files under src/. The text above the first list is kept: edit it in place.
Run it after a DECOMP function is added, moved or renamed. With --check nothing is written; exit 1 when the file is out of date."""
import pathlib
import re
import sys

SRC = pathlib.Path(__file__).resolve().parent.parent / "src"
LINE = re.compile(r"^DECOMP\((\d+), (0x[0-9a-fA-F]+), (\w+),", re.M)


def render(head, sources):
    """head: the text above the lists; sources: the texts of the .c files."""
    functions, places = {}, {}
    for text in sources:
        for seg, off, name in LINE.findall(text):
            place = (int(seg), int(off, 16))
            if places.setdefault(name, place) != place:
                raise SystemExit(f"gen_gamefn: {name} is the name of {places[name]} and of {place}")
            functions[place] = name
    out, segment = [head], 0
    for (seg, off), name in sorted(functions.items()):
        if seg != segment:
            out.append(("};\n" if segment else "") + f"/* Segment {seg} */\nenum {{\n")
            segment = seg
        out.append(f"  FN_{name} = 0x{seg << 19 | off:08x},\n")
    return "".join(out) + "};\n\n#endif /* STARS_SRC_GAMEFN_H */\n"


def main():
    path = SRC / "gamefn.h"
    old = path.read_text()
    new = render(old[: old.index("/* Segment ")], [p.read_text() for p in sorted(SRC.rglob("*.c"))])
    if "  FN_" not in new:
        raise SystemExit("gen_gamefn: no DECOMP line in any .c file under src/")
    if new == old:
        return 0
    if "--check" in sys.argv:
        print("gen_gamefn: src/gamefn.h is out of date, run python3 tools/gen_gamefn.py")
        return 1
    path.write_text(new)
    return 0


if __name__ == "__main__":
    sys.exit(main())
