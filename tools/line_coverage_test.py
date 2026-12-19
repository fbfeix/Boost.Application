#!/usr/bin/env python3
"""The coverage gate counts header lines and fails under the given floor."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import line_coverage  # noqa: E402


APPLICATION = "/src/include/boost/application/aspects/update.hpp"
OUTSIDE = "/src/test/update_test.cpp"


def document(path, lines):
    return {"files": [{"file": path, "lines": lines}]}


class SummarizeTest(unittest.TestCase):
    def test_ignores_files_outside_the_library_headers(self):
        covered, total = line_coverage.summarize([
            document(APPLICATION, [{"line_number": 1, "count": 1}]),
            document(OUTSIDE, [{"line_number": 1, "count": 0}]),
        ])
        self.assertEqual((covered, total), (1, 1))

    def test_a_later_translation_unit_can_cover_a_line(self):
        covered, total = line_coverage.summarize([
            document(APPLICATION, [{"line_number": 4, "count": 0}]),
            document(APPLICATION, [{"line_number": 4, "count": 3}]),
        ])
        self.assertEqual((covered, total), (1, 1))

    def test_exactly_the_floor_passes_and_one_line_under_fails(self):
        self.assertFalse(line_coverage.below_floor(9, 10, 90))
        self.assertTrue(line_coverage.below_floor(8, 10, 90))

    def test_an_empty_measurement_fails(self):
        self.assertTrue(line_coverage.below_floor(0, 0, 90))


class CommandTest(unittest.TestCase):
    def test_json_input_exits_with_the_floor(self):
        payload = document(APPLICATION, [
            {"line_number": number, "count": 1 if number < 9 else 0}
            for number in range(10)
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "one.json"
            path.write_text(json.dumps(payload), encoding="utf-8")
            passed = subprocess.run(
                [sys.executable, str(line_coverage.SCRIPT), "--json", str(path), "--min", "90"],
                check=False, capture_output=True, text=True)
            failed = subprocess.run(
                [sys.executable, str(line_coverage.SCRIPT), "--json", str(path), "--min", "91"],
                check=False, capture_output=True, text=True)
        self.assertEqual(passed.returncode, 0, passed.stderr)
        self.assertIn("9/10", passed.stdout)
        self.assertEqual(failed.returncode, 1)
        self.assertIn("below 91%", failed.stderr)


if __name__ == "__main__":
    unittest.main()
