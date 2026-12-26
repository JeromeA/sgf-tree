import unittest

from sgf_tree import dumps, loads


class CodecTest(unittest.TestCase):
    def test_round_trip_nested_variations_and_unrecognised_properties(self):
        rows = [
            (None, {"FF": ("4",), "XC": ("A ] note \\", "B")}),
            (0, {"B": ("aa",)}),
            (1, {"W": ("bb",)}),
            (1, {"W": ("cc",)}),
            (0, {"B": ("dd",)}),
        ]
        self.assertEqual(loads(dumps(rows)), rows)

    def test_reports_parse_errors(self):
        for text in ("", "(;C[broken)", "(;)(;)"):
            with self.subTest(text=text), self.assertRaises(ValueError):
                loads(text)


    def test_application_records_may_have_a_higher_variation_limit(self):
        text = "(;FF[4]" + "(;C[branch]" * 150 + ")" * 151
        with self.assertRaises(ValueError):
            loads(text)
        self.assertEqual(len(loads(text, max_depth=150)), 151)
