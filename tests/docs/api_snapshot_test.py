"""Compares the public headers with api/permit-cpp.txt, and tests how that file is made."""

import re
import sys
import tempfile
import unittest
from pathlib import Path

_ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(_ROOT / "scripts"))

import api_snapshot  # noqa: E402  # It is found only with the line above.


class PublicApiTest(unittest.TestCase):
    """The headers of this checkout."""

    maxDiff = None

    def test_the_snapshot_has_the_public_api(self) -> None:
        self.assertTrue(api_snapshot.SNAPSHOT.is_file(), "Run python3 scripts/api_snapshot.py")
        self.assertEqual(
            api_snapshot.SNAPSHOT.read_text(encoding="utf-8"),
            api_snapshot.snapshot(),
            "The public API changed. If you want that, run python3 scripts/api_snapshot.py",
        )

    def test_no_header_shows_what_the_sdk_is_built_with(self) -> None:
        headers = api_snapshot.headers()
        self.assertIn("permit/client.h", headers)
        for name, text in headers.items():
            with self.subTest(name):
                self.assertIsNone(re.search(r"curl|nlohmann", text, re.IGNORECASE))


class SnapshotTest(unittest.TestCase):
    """What a header leaves in the snapshot."""

    def test_comments_and_empty_lines_are_left_out(self) -> None:
        code = "/// A text.\nint a();  // One.\n\n/* Two\n   lines. */\nint b(/* c */);\n"
        self.assertEqual(api_snapshot.without_comments(code), "int a();\nint b( );\n")

    def test_a_text_keeps_what_looks_like_a_comment(self) -> None:
        for code in (
            'auto url = "https://example.com";',
            r'auto quoted = "\"//";',
            'auto raw = R"x("/* )" */)x";',
            "auto quote = '\"', slash = '/';",
        ):
            with self.subTest(code):
                self.assertEqual(api_snapshot.without_comments(f"{code}  // End.\n"), f"{code}\n")

    def test_a_separator_in_a_number_starts_no_text(self) -> None:
        code = "int a = 60'000;  // It's a minute.\nint b;\n"
        self.assertEqual(api_snapshot.without_comments(code), "int a = 60'000;\nint b;\n")

    def test_every_header_has_its_name_above_it(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            services = Path(folder) / "include/permit/services"
            services.mkdir(parents=True)
            (services.parent / "z.h").write_text("int z;\n", encoding="utf-8")
            (services / "a.h").write_text("// Only this.\nint a;\n", encoding="utf-8")
            self.assertEqual(
                api_snapshot.snapshot(Path(folder)),
                "==> permit/services/a.h <==\nint a;\n\n==> permit/z.h <==\nint z;\n",
            )


if __name__ == "__main__":
    unittest.main()
