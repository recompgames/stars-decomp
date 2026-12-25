#!/usr/bin/env python3
"""Extract the data tables of Stars! 2.6i from your own copy of the program into JSON files.

usage: extract_game_data.py [--exe original/stars26i.exe] [--out re/gamedata]

Only the tables that a re-implementation needs and that are not in src/ are read; docs/reimplementation/data-tables.md
describes the source tables and the layout of the files. The output is game data: keep it on your own computer, never commit it.
The program file is only read. Texts about serial numbers and registration are left out (their numbers are listed as omitted).
Exit status: 0 = written, 2 = the file is missing or not the supported version.
"""
import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

SUPPORTED_SIZE = 3216832
SUPPORTED_SHA256 = "5770dade2db0e11918631d5c128c0bf7ab48e371f7b2267a4ff02531bb8e198e"
DGROUP = 35  # the NE segment with the initialized data; "DS:n" in the sources is offset n in it
MINERALS = ("ironium", "boranium", "germanium")
FIELDS = ("energy", "weapons", "propulsion", "construction", "electronics", "biotechnology")


class ExtractError(Exception):
    pass


# ---- the NE file ----------------------------------------------------------------------------------------------------------------------------

class NeImage:
    """The segments of a Win16 NE program, and the bytes in them that the loader patches (relocations)."""

    def __init__(self, data):
        self.data = data
        if data[:2] != b"MZ" or len(data) < 0x40:
            raise ExtractError("not a program file (no MZ header)")
        ne = self._u32(data, 0x3C)
        if data[ne:ne + 2] != b"NE":
            raise ExtractError("not a 16-bit Windows program (no NE header)")
        count, table, shift = self._u16(data, ne + 0x1C), ne + self._u16(data, ne + 0x22), self._u16(data, ne + 0x32)
        self.segments, self.patched = {}, {}
        for n in range(1, count + 1):
            sector, length, flags, _ = self._unpack("<4H", data, table + 8 * (n - 1))
            start = sector << shift
            length = (length or 0x10000) if sector else 0
            if start + length > len(data):
                raise ExtractError(f"segment {n} ends behind the end of the file")
            self.segments[n] = data[start:start + length]
            self.patched[n] = self._relocation_sites(n, start + length) if flags & 0x100 and sector else set()

    @staticmethod
    def _unpack(form, data, at):
        try:
            return struct.unpack_from(form, data, at)
        except struct.error:
            raise ExtractError(f"the file ends inside a structure at 0x{at:x}") from None

    def _u16(self, data, at):
        return self._unpack("<H", data, at)[0]

    def _u32(self, data, at):
        return self._unpack("<I", data, at)[0]

    def _relocation_sites(self, n, at):
        """Every byte offset of the segment that a relocation changes. Records that are not additive form chains in the segment."""
        width = {0: 1, 2: 2, 3: 4, 5: 2, 11: 6, 13: 4}
        segment, sites = self.segments[n], set()
        for k in range(self._u16(self.data, at)):
            source, flags, site, _, _ = self._unpack("<BBHHH", self.data, at + 2 + 8 * k)
            seen = set()
            while site != 0xFFFF and site not in seen and site < len(segment):
                seen.add(site)
                sites.update(range(site, site + width.get(source & 15, 4)))
                if flags & 4 or site + 2 > len(segment):
                    break
                site = self._u16(segment, site)
        return sites

    def bytes(self, segment, offset, size):
        """Bytes of a segment. A relocation inside them would mean that the file does not have the values the program sees."""
        if offset < 0 or offset + size > len(self.segments.get(segment, b"")):
            raise ExtractError(f"{segment}:0x{offset:04x} + {size} is outside of the segment")
        if not self.patched[segment].isdisjoint(range(offset, offset + size)):
            raise ExtractError(f"{segment}:0x{offset:04x} + {size}: a relocation lies inside the table")
        return self.segments[segment][offset:offset + size]

    def values(self, form, segment, offset, count):
        """count little-endian values of one struct code (b B h H i I f d)."""
        form = f"<{count}{form}"
        return list(struct.unpack(form, self.bytes(segment, offset, struct.calcsize(form))))

    def text(self, segment, offset):
        """A text with a 0 at its end."""
        end = self.segments[segment].index(0, offset)
        return self.bytes(segment, offset, end - offset).decode("latin-1")


# ---- packed texts ---------------------------------------------------------------------------------------------------------------------------

def unpack_half_bytes(packed, first, count, characters):
    """string_by_number (src/base/services.c): count half bytes from number `first` on, high half first; they are added up until one is
    not 15, and the sum is an index into the list of characters."""
    out, total = bytearray(), 0
    for n in range(first, first + count):
        half = packed[n // 2] >> 4 if n % 2 == 0 else packed[n // 2] & 15
        total += half
        if half != 15:
            out.append(characters[total])
            total = 0
    return out.decode("latin-1")


def packed_texts(image, segment, characters_at, blocks_at, lengths_at, texts_at, count):
    """A table of packed texts: a list of characters, a word per 64 texts (offset from texts_at), a byte per text (its half bytes)."""
    characters = image.bytes(segment, characters_at, blocks_at - characters_at)
    blocks = image.values("H", segment, blocks_at, (count + 63) // 64)
    lengths = image.bytes(segment, lengths_at, count)
    texts = []
    for n in range(count):
        block = n // 64
        first, size = sum(lengths[block * 64:n]), lengths[n]
        packed = image.bytes(segment, texts_at + blocks[block], (first + size + 1) // 2)
        texts.append(unpack_half_bytes(packed, first, size, characters))
    return texts


REGISTRATION = re.compile(r"serial|regist|shareware|activat|\bkey ?code|usurper|validate your copy|black market|freedom fighters", re.I)


def without_registration(texts):
    """The texts with None for those about serial numbers and what the game does to players without one, and the numbers of these."""
    omitted = [n for n, text in enumerate(texts) if REGISTRATION.search(text)]
    return [None if n in set(omitted) else text for n, text in enumerate(texts)], omitted


# ---- records --------------------------------------------------------------------------------------------------------------------------------

def c_text(raw):
    return raw.split(b"\0", 1)[0].decode("latin-1")


def common_part(raw):
    """The first 52 bytes of every part and hull (struct PartRecord, src/game/fleet_rules.c)."""
    number, *tech = struct.unpack_from("<H6b", raw)
    mass, resources, *minerals, picture = struct.unpack_from("<6H", raw, 40)
    return {"number": number, "name": c_text(raw[8:40]), "tech": dict(zip(FIELDS, tech)), "mass": mass, "resources": resources,
            "minerals": dict(zip(MINERALS, minerals)), "picture": picture}


def slots_of(raw):
    count = raw[0x7A]
    if count > 16:
        raise ExtractError(f"a record with {count} slots")
    return [dict(zip(("category", "item", "count"), struct.unpack_from("<HBB", raw, 0x3A + 4 * n))) for n in range(count)]


def hull(raw):
    record = common_part(raw)
    hold, fuel, strength = struct.unpack_from("<3H", raw, 0x34)
    traits, end, start = struct.unpack_from("<HBB", raw, 0x7B)
    places = raw[0x7F:0x8F]
    slots = [{"categories": s["category"], "max": s["count"], "place": places[n]} for n, s in enumerate(slots_of(raw))]
    record.update(hold=hold, fuel=fuel, armor=strength, initiative=traits & 63, traits=traits, hold_start=start, hold_end=end, slots=slots)
    return record


def design(raw):
    """struct ShipDesign, the ready-made ones."""
    hull_number, = struct.unpack_from("<H", raw)
    mass, resources, *minerals, picture, dock, _, strength = struct.unpack_from("<9H", raw, 0x28)
    return {"hull": hull_number, "name": c_text(raw[8:40]), "mass": mass, "resources": resources, "minerals": dict(zip(MINERALS, minerals)),
            "picture": picture, "dock_capacity": dock, "strength": strength, "slots": slots_of(raw), "flags": raw[0x7C]}


def race(raw):
    """struct Player, as far as a race fills it."""
    signed = struct.unpack("<192b", raw)
    return {"name": c_text(raw[0x80:0xA0]), "plural_name": c_text(raw[0xA0:0xC0]), "record_flags": raw[6], "status_flags": raw[7],
            "env_center": signed[0x10:0x13], "env_low": signed[0x13:0x16], "env_high": signed[0x16:0x19], "growth_rate": signed[0x19],
            "tech_levels": signed[0x1A:0x20], "research_percent": signed[0x38], "research_fields": raw[0x39], "attrs": signed[0x3E:0x4E],
            "trait_bits": struct.unpack_from("<I", raw, 0x4E)[0], "raw": raw.hex()}


def records(image, segment, offset, size, count, decode):
    return [decode(image.bytes(segment, offset + n * size, size)) for n in range(count)]


# name, DesignSlot.category, count, bytes of a record, offset in segment 2: part_tables of src/game/parts.c
PART_TABLES = [
    ("engines", 1, 16, 78, 19356), ("scanners", 2, 16, 56, 17812), ("shields", 4, 10, 54, 17272), ("armor", 8, 12, 54, 18708),
    ("beams", 16, 24, 60, 9868), ("torpedoes", 32, 12, 60, 11308), ("bombs", 64, 15, 58, 12028), ("mining_robots", 128, 8, 54, 14788),
    ("mine_layers", 256, 10, 54, 15220), ("orbital", 512, 16, 56, 15), ("electrical", 2048, 17, 54, 16354), ("mechanical", 4096, 11, 54, 15760),
    ("terraforming", 8192, 20, 54, 12898), ("planetary", 32768, 15, 54, 13978),
]
SHIP_HULLS, STARBASE_HULLS = (32, 143, 5292), (5, 143, 1475)
SHIP_TEMPLATES, STARBASE_TEMPLATES = (22, 141, 2190), (4, 141, 911)


def part(raw):
    record = common_part(raw)
    if len(raw) == 78:
        kind, *fuel = struct.unpack_from("<13h", raw, 52)
        record.update(kind=kind, fuel_use=fuel)
    else:
        record.update(zip(("value", "power", "initiative", "kind"), struct.unpack_from(f"<{(len(raw) - 52) // 2}h", raw, 52)))
    return record


def extract_parts(image):
    return {name: {"category": category, "items": records(image, 2, at, size, count, part)} for name, category, count, size, at in PART_TABLES}


def extract_hulls(image):
    def table(where, decode):
        count, size, at = where
        return records(image, 2, at, size, count, decode)
    return {"ship_hulls": table(SHIP_HULLS, hull), "starbase_hulls": table(STARBASE_HULLS, hull),
            "ship_templates": table(SHIP_TEMPLATES, design), "starbase_templates": table(STARBASE_TEMPLATES, design)}


# ---- texts ----------------------------------------------------------------------------------------------------------------------------------

def extract_texts(image):
    texts, omitted = without_registration(packed_texts(image, 8, 56, 140, 182, 1495, 1313))
    return {"strings": texts, "omitted": omitted}


def extract_planet_names(image):
    return packed_texts(image, 8, 28950, 29002, 29034, 30033, 999)


def extract_messages(image):
    count = 385
    texts, omitted = without_registration(packed_texts(image, 6, 4085, 4157, 4171, 4556, count))
    values = image.values("b", 6, 0x0E74, count)
    return {"messages": [{"id": n, "values": values[n], "format": texts[n]} for n in range(count)], "omitted": omitted}


def queue(raw):
    return {"kind": raw[0], "count": raw[1], "items": list(struct.unpack_from("<12H", raw, 2))}


def extract_tutorial(image):
    paragraphs, omitted = without_registration(packed_texts(image, 31, 522, 598, 618, 1258, 640))
    names = ("load_colonists", "unload_colonists", "load_all", "unload_all")
    return {"paragraphs": paragraphs, "omitted": omitted, "default_queues": records(image, 31, 430, 26, 2, queue),
            "transport_orders": {name: image.values("H", 31, 482 + 10 * n, 5) for n, name in enumerate(names)}}


# ---- races, rules, computer players ---------------------------------------------------------------------------------------------------------

def extract_races(image):
    computer = records(image, 15, 97, 192, 24, race)
    return {"standard": records(image, DGROUP, 3554, 192, 7, race), "computer": [computer[4 * kind:4 * kind + 4] for kind in range(6)],
            "random_names": [image.text(DGROUP, at) for at in image.values("H", DGROUP, 5086, 24)]}


def battle_plan(raw):
    return {"flags": raw[1], "targets": raw[2], "attack_who": raw[3], "name": c_text(raw[4:36])}


CONSTANTS = [  # DS offset, type, name: the floating point numbers of the formulas that src/ reads from the data segment
    (8024, "d", "a_third"), (8032, "d", "planet_value_round"), (8040, "d", "resources_tenth"), (8048, "d", "resources_round"),
    (8056, "d", "fuel_almost_one"), (8064, "d", "fuel_per_kt"), (8072, "d", "distance_round_up"), (8080, "d", "fuel_one"),
    (0x1FD4, "f", "planet_turn_quarter"), (0x1FE0, "d", "planet_turn_ten_thousand"), (0x1FE8, "d", "planet_turn_hundred"),
    (0x1FF0, "d", "planet_turn_half"), (8196, "d", "raid_half"), (8204, "d", "raid_one"), (8212, "f", "raid_ten_thousand"),
    (8224, "d", "race_points_percent"), (8232, "d", "race_points_immune_width"), (8240, "d", "race_points_tenth"), (8248, "d", "race_points_half"),
    (8272, "d", "ai_rounding"), (0x207C, "d", "just_below_one"), (8324, "d", "gate_nearly_one"), (8340, "d", "ai_damage_per_kt"),
    (8348, "d", "ai_loss_two_drivers"), (8356, "d", "ai_loss_one_driver"), (8364, "d", "ai_spread"), (8372, "d", "ai_half_spread"),
    (8380, "d", "ai_own_packet_years"), (8388, "d", "ai_attack_packet_years"), (8396, "d", "ai_rest_two_drivers"), (8404, "d", "ai_rest_one_driver"),
]


def extract_rules(image):
    squares, start, at = image.bytes(30, 774, 136), {}, 0
    for players in range(1, 17):
        start[players] = [{"x": s & 15, "y": s >> 4} for s in squares[at:at + players]]
        at += players
    mines = image.values("h", 22, 3694, 18)
    minefields = [{"type": name, "hit_chance": mines[n], "fleet_damage": mines[3 + 2 * n:5 + 2 * n], "engine_damage": mines[9 + 2 * n:11 + 2 * n],
                   "safe_warp": mines[15 + n]} for n, name in enumerate(("standard", "heavy", "speed_trap"))]
    return {
        "random_seed_values": image.values("h", 8, 0x8554, 128),
        "research_level_costs": image.values("I", 27, 1614, 27),
        "minefields": minefields,
        "battle_start_squares": start,
        "default_battle_plans": records(image, 15, 4705, 36, 5, battle_plan),
        "colonists_by_starbase_hull": image.values("i", DGROUP, 2196, 5),
        "race_attribute_highest": image.values("b", 28, 768, 16),
        "race_attribute_lowest": image.values("b", 28, 784, 16),
        "race_points_research": dict(zip(range(1, 7), image.values("h", 28, 708, 6))),
        "race_points_lesser_traits": image.values("h", 28, 720, 14),
        "race_points_primary_traits": image.values("h", 28, 748, 10),
        "constants": {name: {"offset": at, "type": {"d": "double", "f": "float"}[form], "value": image.values(form, DGROUP, at, 1)[0],
                             "bits": image.bytes(DGROUP, at, struct.calcsize(form))[::-1].hex()} for at, form, name in CONSTANTS},
        "file_text_code": {"letter_codes": image.values("H", DGROUP, 0x1558, 26), "characters": image.bytes(DGROUP, 0x158C, 27).decode("latin-1"),
                           "signs": image.text(DGROUP, 5546)},
        "designer_lines": {"starbase_texts": image.values("H", 25, 141, 8), "starbase_categories": image.values("H", 25, 157, 8),
                           "ship_texts": image.values("H", 25, 173, 13), "ship_categories": image.values("H", 25, 199, 13),
                           "slot_kind_texts": image.values("H", 25, 225, 14), "slot_kind_categories": image.values("H", 25, 253, 14)},
        "browser_categories": image.values("H", 27, 1582, 16),
    }


def goals(raw):
    """choose_research (src/ai/ai_build.c): a byte is field * 32 + level."""
    return [{"field": g >> 5, "level": g & 31} for g in raw]


# segment, offset of the lists, offsets of the lists behind it and the end of the last one: src/ai/ai_player.c, ai_kinds_2_3_7.c, ai_kind_4.c, ai_kind_5.c
AI_LISTS = {
    "kind_0": (17, 548, [0, 7, 14, 21, 28, 35, 42, 49, 56, 63, 70, 77, 84, 91, 98, 103, 108, 115, 122, 129, 136, 143, 150, 157, 164, 171, 178, 182, 193,
                         204, 215, 226, 237, 248, 259, 270, 277, 288, 301]),
    "kind_1": (17, 925, [0, 2, 6, 13, 20, 27, 34, 41, 48, 59, 70, 81, 92, 101, 106, 111, 119, 123, 129, 141]),
    "kind_2": (19, 727, [0, 3, 12, 19, 26, 33, 40, 47, 54, 65, 76, 87, 98, 101, 105, 112, 117, 121]),
    "kind_4": (21, 4296, [0, 7, 14, 21, 28, 35, 42, 49, 56, 63, 70, 75, 80, 84, 91, 98, 109, 122, 129, 136, 143, 150, 157, 164, 171, 178, 185, 196, 207, 218,
                          229, 240, 251, 262, 275, 288, 301]),
    "kind_5": (20, 7265, [0, 7, 14, 21, 28, 35, 42, 49, 56, 63, 70, 74, 85, 96, 107, 118, 129, 140, 151, 162, 173, 175, 181, 187, 191, 194, 201, 208, 215,
                          222, 235, 248]),
}
AI_GOALS = {"kind_0": (17, 1085, 36), "kind_1": (17, 517, 31), "kind_2": (19, 709, 18), "kind_4": (21, 4254, 42), "kind_5": (20, 7575, 8)}
SLOT_KINDS = 45


def extract_ai(image):
    counts, kinds, at = image.bytes(DGROUP, 5644, SLOT_KINDS), [], 471
    for size in counts:
        kinds.append([{"category": 1 << (w & 15), "best_item": w >> 4 & 31, "tries": w >> 9 & 15} for w in image.values("H", 18, at, size)])
        at += 2 * size
    lists = {}
    for name, (segment, start, offsets) in AI_LISTS.items():
        lists[name] = [{"offset": a, "slot_kinds": list(image.bytes(segment, start + a, b - a))} for a, b in zip(offsets, offsets[1:])]
    slot_counts = [raw[0x7A] for raw in records(image, 2, STARBASE_HULLS[2], 143, 5, bytes)]
    used = {(0, 2), (12, 0)}  # the station and the fort of make_starbase_design
    used |= {(p, n + 1) for n, p in enumerate(image.bytes(18, 779, 3))} | {(p, n + 2) for n, p in enumerate(image.bytes(18, 782, 3))}
    starbases = [{"offset": p, "hull": h, "slot_kinds": list(image.bytes(18, 785 + p, slot_counts[h]))} for p, h in sorted(used)]
    return {"slot_kinds": kinds, "design_lists": lists, "starbase_lists": starbases,
            "kind_4_small_starbase_lists": dict(zip((1, 2, 3), image.bytes(18, 779, 3))),
            "kind_4_large_starbase_lists": dict(zip((2, 3, 4), image.bytes(18, 782, 3))),
            "packet_range_squared": image.values("i", 18, 771, 2),
            "research_goals": {name: goals(image.bytes(*where)) for name, where in AI_GOALS.items()}}


# ---- the program ----------------------------------------------------------------------------------------------------------------------------

FILES = {"parts": extract_parts, "hulls": extract_hulls, "texts": extract_texts, "messages": extract_messages, "planet_names": extract_planet_names,
         "tutorial": extract_tutorial, "races": extract_races, "rules": extract_rules, "ai": extract_ai}


def check_version(data):
    digest = hashlib.sha256(data).hexdigest()
    if len(data) != SUPPORTED_SIZE or digest != SUPPORTED_SHA256:
        raise ExtractError(f"this is not the supported version, Stars! 2.6i ({SUPPORTED_SIZE} bytes, SHA-256 {SUPPORTED_SHA256}); "
                           f"the file has {len(data)} bytes, SHA-256 {digest}")


def summary(tables):
    parts, hulls, texts, races, ai = (tables[name] for name in ("parts", "hulls", "texts", "races", "ai"))
    count = {f"parts.{name}": len(table["items"]) for name, table in parts.items()}
    count.update({f"hulls.{name}": len(rows) for name, rows in hulls.items()})
    count.update({"texts.strings": len(texts["strings"]), "texts.omitted": len(texts["omitted"]), "messages": len(tables["messages"]["messages"]),
                  "messages.omitted": len(tables["messages"]["omitted"]), "planet_names": len(tables["planet_names"]),
                  "tutorial.paragraphs": len(tables["tutorial"]["paragraphs"]), "tutorial.omitted": len(tables["tutorial"]["omitted"]),
                  "races.standard": len(races["standard"]), "races.computer": sum(map(len, races["computer"])),
                  "ai.slot_kinds": len(ai["slot_kinds"]), "ai.design_lists": sum(map(len, ai["design_lists"].values()))})
    return count


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--exe", type=Path, default=Path("original/stars26i.exe"))
    parser.add_argument("--out", type=Path, default=Path("re/gamedata"))
    args = parser.parse_args(argv)
    try:
        data = args.exe.read_bytes()
        check_version(data)
        image = NeImage(data)
        tables = {name: extract(image) for name, extract in FILES.items()}
        counts = summary(tables)
        tables["manifest"] = {"format": 1, "program": "Stars! 2.6i", "sha256": SUPPORTED_SHA256, "counts": counts}
        args.out.mkdir(parents=True, exist_ok=True)
        for name, table in tables.items():
            (args.out / f"{name}.json").write_text(json.dumps(table, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    except (ExtractError, OSError) as error:
        print(f"extract_game_data: {error}", file=sys.stderr)
        return 2
    for name, count in counts.items():
        print(f"{count:6} {name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
