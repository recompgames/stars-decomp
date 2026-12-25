import unittest

import gen_gamefn


class Render(unittest.TestCase):
    def test_sorted_with_selector(self):
        text = gen_gamefn.render("H\n", ["DECOMP(2, 0x0010, b, FAR_CDECL)\nDECOMP(1, 0x00ff, a, FAR_PASCAL)\n"])
        self.assertLess(text.index("FN_a = 0x000800ff"), text.index("FN_b = 0x00100010"))

    def test_one_name_for_two_functions_is_refused(self):
        with self.assertRaises(SystemExit):
            gen_gamefn.render("", ["DECOMP(1, 0x0001, a, X)\nDECOMP(1, 0x0002, a, X)\n"])

    def test_file_is_up_to_date(self):
        path = gen_gamefn.SRC / "gamefn.h"
        text = path.read_text()
        sources = [p.read_text() for p in sorted(gen_gamefn.SRC.glob("seg*.c"))]
        self.assertEqual(gen_gamefn.render(text[: text.index("/* Segment ")], sources), text)


if __name__ == "__main__":
    unittest.main()
