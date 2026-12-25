"""Tests of extract_game_data.py. The parser and the unpacker run on data made here; RealFile needs the original program and is skipped without it.

STARS_EXE names the program when it is not original/stars26i.exe below the current folder.
"""
import contextlib
import io
import json
import os
import struct
import tempfile
import unittest
from pathlib import Path

import extract_game_data as x

EXE = Path(os.environ.get("STARS_EXE", "original/stars26i.exe"))


def ne_file(segments):
    """A small NE program: segments is a list of (bytes, relocation records or None)."""
    ne, shift = 0x40, 4
    head = bytearray(0x40)
    head[0:2] = b"NE"
    table_at = 0x40
    struct.pack_into("<H", head, 0x1C, len(segments))
    struct.pack_into("<H", head, 0x22, table_at)
    struct.pack_into("<H", head, 0x32, shift)
    table, body, at = b"", b"", ne + table_at + 8 * len(segments)
    at += -at % 16
    start = at
    for raw, relocations in segments:
        table += struct.pack("<4H", at >> shift, len(raw), 0x100 if relocations is not None else 0, len(raw))
        if relocations is not None:
            raw += struct.pack("<H", len(relocations)) + b"".join(struct.pack("<BBHHH", *r) for r in relocations)
        raw += b"\0" * (-len(raw) % 16)
        body += raw
        at += len(raw)
    dos = bytearray(b"MZ" + bytes(0x3E))
    struct.pack_into("<I", dos, 0x3C, ne)
    front = bytes(dos + head) + table
    return front + bytes(start - len(front)) + body


def pack(text, characters):
    """The half bytes of a text."""
    halves = []
    for c in text:
        n = characters.index(c)
        halves += [15] * (n // 15) + [n % 15]
    return halves


def table_segment(texts, characters):
    """The four parts of a table of packed texts one behind the other, and where they start."""
    blocks, lengths, body = [], [], b""
    for first in range(0, len(texts), 64):
        blocks.append(len(body))
        halves = []
        for text in texts[first:first + 64]:
            packed = pack(text, characters)
            lengths.append(len(packed))
            halves += packed
        halves += [0] * (len(halves) % 2)
        body += bytes(a << 4 | b for a, b in zip(halves[::2], halves[1::2]))
    start = characters.encode("latin-1")
    at_blocks, at_lengths = len(start), len(start) + 2 * len(blocks)
    raw = start + struct.pack(f"<{len(blocks)}H", *blocks) + bytes(lengths) + body
    return raw, (0, at_blocks, at_lengths, at_lengths + len(lengths))


class Parser(unittest.TestCase):
    def test_segments(self):
        image = x.NeImage(ne_file([(b"first", None), (b"second one", None)]))
        self.assertEqual(image.segments, {1: b"first", 2: b"second one"})
        self.assertEqual(image.bytes(2, 7, 3), b"one")

    def test_outside_of_a_segment(self):
        image = x.NeImage(ne_file([(b"first", None)]))
        for segment, offset, size in ((1, 3, 3), (1, -1, 1), (2, 0, 1)):
            with self.assertRaises(x.ExtractError):
                image.bytes(segment, offset, size)

    def test_relocation_chain(self):
        raw = bytearray(32)
        struct.pack_into("<H", raw, 4, 20)       # the first site leads to the second
        struct.pack_into("<H", raw, 20, 0xFFFF)  # the end of the chain
        image = x.NeImage(ne_file([(bytes(raw), [(2, 0, 4, 1, 0), (3, 4, 10, 1, 0)])]))
        self.assertEqual(sorted(image.patched[1]), [4, 5, 10, 11, 12, 13, 20, 21])
        self.assertEqual(image.bytes(1, 14, 6), bytes(6))
        with self.assertRaisesRegex(x.ExtractError, "relocation"):
            image.bytes(1, 18, 4)

    def test_other_files(self):
        for data in (b"", b"text", b"MZ" + bytes(100)):
            with self.assertRaises(x.ExtractError):
                x.NeImage(data)
        with self.assertRaises(x.ExtractError):
            x.NeImage(ne_file([(b"first", None)])[:-20])


class Texts(unittest.TestCase):
    CHARACTERS = "".join(map(chr, range(97, 123))) + " ABCDEFGHIJ"

    def test_values_of_more_than_one_half_byte(self):
        # b = 1, p = 15 = F 0, G = 33 = F F 3
        self.assertEqual(x.unpack_half_bytes(bytes([0x1F, 0x0F, 0xF3]), 0, 6, self.CHARACTERS.encode()), "bpG")

    def test_start_in_the_low_half(self):
        self.assertEqual(x.unpack_half_bytes(bytes([0x21, 0x30]), 1, 2, self.CHARACTERS.encode()), "bd")

    def test_blocks(self):
        texts = [f"text {'ABCDEFGHIJ'[n % 10]} " + "z" * (n % 3) for n in range(150)]
        texts[70] = ""
        raw, places = table_segment(texts, self.CHARACTERS)
        image = x.NeImage(ne_file([(raw, None)]))
        self.assertEqual(x.packed_texts(image, 1, *places, len(texts)), texts)

    def test_registration_texts_are_left_out(self):
        texts, omitted = x.without_registration(["Planet", "Your Serial number", "Unregistered"])
        self.assertEqual((texts, omitted), (["Planet", None, None], [1, 2]))


class Records(unittest.TestCase):
    def common(self):
        return struct.pack("<H6b32s6H", 3, 1, 2, 3, 4, 5, 6, b"Thing\0junk", 10, 20, 1, 2, 3, 77)

    def test_part(self):
        record = x.part(self.common() + struct.pack("<4h", 2, 433, 8, -1))
        self.assertEqual((record["name"], record["mass"], record["minerals"]["germanium"], record["tech"]["biotechnology"]), ("Thing", 10, 3, 6))
        self.assertEqual([record[k] for k in ("value", "power", "initiative", "kind")], [2, 433, 8, -1])
        self.assertNotIn("power", x.part(self.common() + struct.pack("<h", -5)))

    def test_engine(self):
        record = x.part(self.common() + struct.pack("<13h", 4, *range(12)))
        self.assertEqual((record["kind"], record["fuel_use"]), (4, list(range(12))))

    def test_hull(self):
        slots = struct.pack("<HBBHBB", 1, 0, 2, 6144, 0, 3) + bytes(56)
        raw = self.common() + struct.pack("<3H", 100, 200, 300) + slots + struct.pack("<BHBB", 2, 0x841, 0x34, 0x12) + bytes(range(16))
        record = x.hull(raw)
        self.assertEqual((len(raw), record["hold"], record["fuel"], record["armor"], record["initiative"]), (143, 100, 200, 300, 1))
        self.assertEqual(record["slots"], [{"categories": 1, "max": 2, "place": 0}, {"categories": 6144, "max": 3, "place": 1}])

    def test_goals(self):
        self.assertEqual(x.goals(bytes([2 * 32 + 5])), [{"field": 2, "level": 5}])


class Program(unittest.TestCase):
    def run_main(self, data):
        with tempfile.TemporaryDirectory() as folder:
            exe, out, errors = Path(folder, "a.exe"), Path(folder, "out"), io.StringIO()
            if data is not None:
                exe.write_bytes(data)
            with contextlib.redirect_stderr(errors):
                status = x.main(["--exe", str(exe), "--out", str(out)])
            return status, errors.getvalue(), out.exists()

    def test_wrong_version(self):
        status, errors, written = self.run_main(ne_file([(b"first", None)]))
        self.assertEqual((status, written), (2, False))
        self.assertIn("not the supported version", errors)

    def test_no_file(self):
        self.assertEqual(self.run_main(None)[::2], (2, False))


@unittest.skipUnless(EXE.exists(), "needs the original program (original/stars26i.exe or STARS_EXE)")
class RealFile(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()):
            assert x.main(["--exe", str(EXE), "--out", folder]) == 0
            cls.written = {path.stem: path.read_text(encoding="utf-8") for path in Path(folder).iterdir()}
        cls.tables = {name: json.loads(text) for name, text in cls.written.items()}

    def test_numbers_of_records(self):
        counts = self.tables["manifest"]["counts"]
        self.assertEqual(sum(n for name, n in counts.items() if name.startswith("parts.")), 202)
        self.assertEqual([counts[k] for k in ("texts.strings", "messages", "planet_names", "tutorial.paragraphs")], [1313, 385, 999, 640])
        for table in self.tables["parts"].values():
            self.assertEqual([item["number"] for item in table["items"]], list(range(1, len(table["items"]) + 1)))

    def test_tables_of_segment_2_touch(self):
        """The part, hull and template tables fill 2:0x000f to 2:0x507b without a gap."""
        places = [(at, count * size) for _, _, count, size, at in x.PART_TABLES]
        places += [(at, count * size) for count, size, at in (x.SHIP_HULLS, x.STARBASE_HULLS, x.SHIP_TEMPLATES, x.STARBASE_TEMPLATES)]
        end = 0x0F
        for at, size in sorted(places):
            self.assertEqual(at, end)
            end += size
        self.assertEqual(end, 0x507C)

    def test_items_with_a_rule_of_their_own(self):
        """The item numbers that src/stars.h and src/game/parts.c name."""
        parts, hulls = self.tables["parts"], self.tables["hulls"]
        for table, item, name in (("engines", 15, "Galaxy Scoop"), ("scanners", 6, "Chameleon Scanner"), ("armor", 7, "Depleted Neutronium"),
                                  ("beams", 18, "Multi Contained Munition"), ("mining_robots", 7, "Orbital Adjuster"), ("planetary", 14, "Genesis Device")):
            self.assertEqual(parts[table]["items"][item]["name"], name)
        self.assertEqual([hulls["ship_hulls"][n]["name"] for n in (4, 15, 29, 30)], ["Scout", "Colony Ship", "Nubian", "Mini Morph"])

    def test_design_lists_fit_their_hulls(self):
        """The lists of slot kinds of the computer players have one entry for each slot of the hull that the C uses them with."""
        hulls, lists = self.tables["hulls"], self.tables["ai"]["design_lists"]
        for kind, offset, hull in (("kind_0", 0, 6), ("kind_0", 178, 5), ("kind_0", 288, 29), ("kind_1", 0, 15), ("kind_2", 54, 9), ("kind_2", 98, 1),
                                   ("kind_2", 117, 3), ("kind_4", 0, 6), ("kind_4", 109, 29), ("kind_5", 235, 29), ("kind_5", 173, 15)):
            entry = next(e for e in lists[kind] if e["offset"] == offset)
            self.assertEqual(len(entry["slot_kinds"]), len(hulls["ship_hulls"][hull]["slots"]), (kind, offset))
        kinds = len(self.tables["ai"]["slot_kinds"])
        self.assertTrue(all(k < kinds for table in lists.values() for e in table for k in e["slot_kinds"]))

    def test_templates_fit_their_hulls(self):
        hulls = self.tables["hulls"]
        for design in hulls["ship_templates"] + hulls["starbase_templates"]:
            hull = hulls["ship_hulls"][design["hull"]] if design["hull"] < 32 else hulls["starbase_hulls"][design["hull"] - 32]
            self.assertEqual(len(design["slots"]), len(hull["slots"]), design["name"])
            for slot, place in zip(design["slots"], hull["slots"]):
                self.assertTrue(slot["count"] <= place["max"] and (slot["count"] == 0 or slot["category"] & place["categories"]), design["name"])

    def test_rules(self):
        rules = self.tables["rules"]
        self.assertEqual((rules["research_level_costs"][0], len(rules["research_level_costs"])), (0, 27))
        self.assertEqual(len(set(rules["random_seed_values"])), 128)
        self.assertEqual(rules["constants"]["distance_round_up"]["value"], 0.99999)
        self.assertEqual({len(squares) - int(n) for n, squares in rules["battle_start_squares"].items()}, {0})
        self.assertTrue(all(s["x"] < 10 and s["y"] < 10 for squares in rules["battle_start_squares"].values() for s in squares))

    def test_nothing_about_registration(self):
        for name in ("texts", "messages", "tutorial"):
            self.assertNotRegex(self.written[name].lower(), "serial|registr")


if __name__ == "__main__":
    unittest.main()
