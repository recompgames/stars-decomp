import tempfile
import unittest
from pathlib import Path

import check_guide


class CheckGuide(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / "src").mkdir()
        (self.root / "docs" / "reimplementation").mkdir(parents=True)
        (self.root / "src" / "stars.h").write_text("struct Planet { int owner; };\n")
        (self.root / "src" / "a.c").write_text("void move_fleets(void) {}\n")
        self.page = self.root / "docs" / "reimplementation" / "turn.md"

    def errors(self, text):
        self.page.write_text(text)
        return check_guide.check(self.root)

    def test_good_page(self):
        self.assertEqual(self.errors("# The turn\n`move_fleets` (`src/a.c`), `Planet.owner`, [up](#the-turn), [web](https://x.y)\n"), [])

    def test_renamed_function(self):
        (self.root / "src" / "a.c").write_text("void move_all_fleets(void) {}\n")
        self.assertIn("no name move_fleets", self.errors("`move_fleets`\n")[0])

    def test_missing_file_field_link_and_heading(self):
        e = " ".join(self.errors("`src/b.c` `Planet.moons` [x](gone.md) [y](#nowhere)\n"))
        for part in ("no file src/b.c", "no field Planet.moons", "dead link gone.md", "no heading #nowhere"):
            self.assertIn(part, e)

    def test_function_in_another_file(self):
        (self.root / "src" / "b.c").write_text("DECOMP(9, 0x5220, find_limits, FAR_CDECL)\n")
        self.assertIn("find_limits is in src/b.c", self.errors("`find_limits` (src/a.c)\n")[0])
        self.assertEqual(self.errors("`find_limits` (src/b.c)\n"), [])

    def test_code_blocks_are_free(self):
        self.assertEqual(self.errors("```\n`no_such_name`\n```\n"), [])


if __name__ == "__main__":
    unittest.main()
