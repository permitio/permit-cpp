"""Tests the files as a whole, and the real API."""

import json
import re
import unittest
from itertools import pairwise
from pathlib import Path

import emitter
from small_ir import files

_ROOT = Path(emitter.__file__).resolve().parent.parent


class FilesTest(unittest.TestCase):
    """What the kit gets."""

    def test_another_format_stops_the_emitter(self) -> None:
        with self.assertRaisesRegex(ValueError, "reads format 1 of ir.json, and not 2"):
            emitter.emit({"format": 2, "models": [], "operations": []})

    def test_the_lists_of_sources_name_every_source(self) -> None:
        written = files()
        for folder, variable in (
            ("src/generated", "PERMIT_GENERATED_SOURCES"),
            ("tests/generated", "PERMIT_GENERATED_TEST_SOURCES"),
        ):
            text = written[f"{folder}/sources.cmake"]
            self.assertIn(f"set({variable}\n", text)
            named = re.findall(r'"\$\{CMAKE_CURRENT_LIST_DIR\}/(.*)"', text)
            sources = [
                path.removeprefix(f"{folder}/")
                for path in written
                if path.startswith(folder) and path.endswith(".cpp")
            ]
            self.assertEqual(sorted(named), sorted(sources))


class RealApiTest(unittest.TestCase):
    """The files of the pinned API."""

    written: dict[str, str]

    @classmethod
    def setUpClass(cls) -> None:
        text = (_ROOT / "api-specs" / "ir.json").read_text(encoding="utf-8")
        cls.written = emitter.emit(json.loads(text))

    def test_every_model_and_operation_is_there(self) -> None:
        def count(path: str, pattern: str) -> int:
            return len(re.findall(pattern, self.written[path], flags=re.MULTILINE))

        self.assertEqual(count("include/permit/models/enums.h", r"^class \w+ \{"), 21)
        self.assertEqual(count("include/permit/models/objects.h", r"^struct \w+ \{"), 153)
        self.assertEqual(count("src/generated/routes.h", r"^inline constexpr Route "), 204)

    def test_every_file_is_in_a_folder_for_generated_files(self) -> None:
        for path in self.written:
            self.assertIn(path.rpartition("/")[0], emitter.DIRECTORIES)

    def test_no_line_is_too_long_or_ends_with_a_space(self) -> None:
        for path, text in self.written.items():
            for number, line in enumerate(text.splitlines(), start=1):
                with self.subTest(path, line=number):
                    self.assertTrue(line.isascii())
                    self.assertLessEqual(len(line), 100)
                    self.assertEqual(line, line.rstrip())

    def test_every_field_has_a_text(self) -> None:
        lines = self.written["include/permit/models/objects.h"].splitlines()
        member = re.compile(r"  [A-Z a-z:<>,0-9_]+ \w+(\{.*\}| = .*)?;")
        for before, line in pairwise(lines):
            if member.fullmatch(line):
                self.assertTrue(before.startswith("  /// "), line)

    def test_every_value_has_a_text(self) -> None:
        lines = self.written["include/permit/models/enums.h"].splitlines()
        constants = [
            (before, line.strip(" ,"))
            for before, line in pairwise(lines)
            if re.fullmatch(r"    \w+,?", line)
        ]
        without = [name for before, name in constants if not before.startswith("    /// ")]

        # No source says when the API sends these two.
        self.assertEqual(["empty_decision_logs", "missing_request_attribute"], without)
        self.assertGreater(len(constants), 90)


if __name__ == "__main__":
    unittest.main()
