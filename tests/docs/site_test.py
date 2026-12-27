"""Checks the pages of the documentation site, without building it.

Run `python3 -B tests/docs/site_test.py`. It needs Python 3.11 and awk. `scripts/reference.sh`
builds the site, and Doxygen then reports a link to a page or a heading that does not exist. These
tests find what it does not report.
"""

import re
import subprocess
import tempfile
import unittest
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DOXYFILE = (ROOT / "docs/Doxyfile").read_text(encoding="utf-8")
ON_GITHUB = "https://github.com/permitio/permit-cpp/blob/v"

FENCE = re.compile(r"^( *)```.*?^\1```$", re.M | re.S)
LINK = re.compile(r"\]\(([^)\s]+)\)|^\[[^\]]+\]: (\S+)", re.M)


def setting(name: str) -> list[str]:
    """Returns the values of a setting of Doxygen."""
    found = re.search(rf"^{name} *= (.+)$", DOXYFILE, re.M)
    assert found is not None
    return found[1].split()


def site_pages() -> list[str]:
    """Returns the pages of the site that are Markdown files."""
    files: list[Path] = []
    for path in (ROOT / name for name in setting("INPUT")):
        files += path.glob("*.md") if path.is_dir() else [path]
    pages = {file.relative_to(ROOT).as_posix() for file in files}
    return sorted(pages - set(setting("EXCLUDE")))


def prose_of(page: str) -> str:
    """Returns a page without its code."""
    return FENCE.sub("", (ROOT / page).read_text(encoding="utf-8"))


def anchors(page: str) -> list[str]:
    """Returns the names that a link to a heading can have, as GitHub makes them."""
    titles = re.findall(r"^#{1,6} (.+)$", prose_of(page), re.M)
    return [re.sub(r"[^\w -]", "", title.lower()).replace(" ", "-") for title in titles]


def links_of(text: str) -> list[str]:
    """Returns where the links of a page go."""
    return sorted({inline or reference for inline, reference in LINK.findall(text)})


def filtered(page: str, folder: Path = ROOT) -> str:
    """Returns a page as Doxygen reads it."""
    command = ["awk", "-f", str(ROOT / "docs/links.awk"), page]
    return subprocess.run(command, cwd=folder, capture_output=True, text=True, check=True).stdout


class PagesTest(unittest.TestCase):
    """The pages as they are in the repository."""

    maxDiff = None

    def test_has_the_guides_the_migration_guide_and_the_changelog(self) -> None:
        guides = {f"docs/{file.name}" for file in (ROOT / "docs").glob("*.md")}
        others = {"README.md", "MIGRATION.md", "CHANGELOG.md", "SECURITY.md"}

        self.assertEqual(guides - {"docs/adding-operations.md"} | others, set(site_pages()))
        self.assertEqual(["README.md"], setting("USE_MDFILE_AS_MAINPAGE"))

    def test_each_guide_is_in_the_menu(self) -> None:
        menu = (ROOT / "docs/reference.dox").read_text(encoding="utf-8")
        listed = re.findall(r"^- @subpage md_docs_2([\w-]+)$", menu, re.M)

        guides = [page for page in site_pages() if page.startswith("docs/")]
        self.assertEqual(guides, sorted(f"docs/{name}.md" for name in listed))

    def test_each_relative_link_leads_to_a_file(self) -> None:
        for page in site_pages():
            for link in links_of(prose_of(page)):
                if not re.match(r"#|[a-z]+:", link):
                    with self.subTest(page, link=link):
                        self.assertTrue(((ROOT / page).parent / link.partition("#")[0]).exists())

    def test_a_heading_with_a_link_has_a_name_of_its_own(self) -> None:
        """Doxygen takes the first heading of all pages with the name. It reads the README first."""
        self.assertEqual("README.md", setting("INPUT")[0])
        headings = Counter(anchor for page in site_pages() for anchor in anchors(page))
        for page in site_pages():
            for link in links_of(prose_of(page)):
                file, _, anchor = link.partition("#")
                if anchor and not re.match(r"[a-z]+:", link):
                    target = ((ROOT / page).parent / file if file else ROOT / page).resolve()
                    if target.relative_to(ROOT).as_posix() in set(site_pages()) - {"README.md"}:
                        with self.subTest(page, link=link):
                            self.assertEqual(1, headings[anchor])


class FilterTest(unittest.TestCase):
    """docs/links.awk, through which Doxygen reads each page."""

    def check(self, page: str, text: str, wanted: str) -> None:
        with tempfile.TemporaryDirectory() as name:
            folder = Path(name)
            for file, content in (
                ("include/permit/version.h", '#pragma once\n#define PERMIT_VERSION "1.2.3"\n'),
                (page, text),
            ):
                (folder / file).parent.mkdir(parents=True, exist_ok=True)
                (folder / file).write_text(content, encoding="utf-8")
            self.assertEqual(wanted, filtered(page, folder))

    def test_a_link_within_the_site_stays(self) -> None:
        for page, link in (
            ("docs/checks.md", "errors.md#time-limits"),
            ("docs/checks.md", "../README.md"),
            ("docs/checks.md", "../MIGRATION.md#setup"),
            ("docs/checks.md", "#one-object"),
            ("docs/checks.md", "https://docs.permit.io/a.html"),
            ("README.md", "docs/errors.md"),
            ("SECURITY.md", "mailto:someone@example.com"),
        ):
            with self.subTest(page, link=link):
                self.check(page, f"See [this]({link}).\n", f"See [this]({link}).\n")

    def test_a_link_to_another_file_goes_to_github(self) -> None:
        for page, link, path in (
            ("docs/checks.md", "../examples/check.cpp", "examples/check.cpp"),
            ("docs/checks.md", "adding-operations.md", "docs/adding-operations.md"),
            ("README.md", "docs/adding-operations.md#tests", "docs/adding-operations.md#tests"),
            ("README.md", "CONTRIBUTING.md", "CONTRIBUTING.md"),
        ):
            with self.subTest(page, link=link):
                address = f"{ON_GITHUB}1.2.3/{path}"
                self.check(
                    page,
                    f"[A](#a), [this]({link}) and [that]({link}).\n",
                    f"[A](#a), [this]({address}) and [that]({address}).\n",
                )

    def test_code_stays_as_it_is(self) -> None:
        code = "```cpp\nstd::cout << names[0](examples);\n```\n"
        self.check("README.md", f"{code}[a](LICENSE)\n", f"{code}[a]({ON_GITHUB}1.2.3/LICENSE)\n")

    def test_stops_without_a_version(self) -> None:
        with (
            tempfile.TemporaryDirectory() as folder,
            self.assertRaises(subprocess.CalledProcessError) as caught,
        ):
            filtered("README.md", Path(folder))
        self.assertIn("version.h names no version", caught.exception.stderr)

    def test_each_file_on_github_exists_and_no_line_moves(self) -> None:
        for page in site_pages():
            text = filtered(page)
            with self.subTest(page):
                self.assertEqual(
                    (ROOT / page).read_text(encoding="utf-8").count("\n"), text.count("\n")
                )
            for path in re.findall(rf"\({ON_GITHUB}[\d.]+/([^)#]+)", text):
                with self.subTest(page, path=path):
                    self.assertTrue((ROOT / path).exists())


if __name__ == "__main__":
    unittest.main()
