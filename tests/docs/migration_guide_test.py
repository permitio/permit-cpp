"""Checks MIGRATION.md and its agent skill against the headers of the SDK and the spec kit.

Run `python3 -B tests/docs/migration_guide_test.py`. It needs Python 3.11 and a C++17 compiler:
the one in `CXX`, or `c++`. It compiles the code of the guide and does not run it.
"""

import json
import os
import re
import subprocess
import unittest
from dataclasses import dataclass
from functools import cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GUIDE = (ROOT / "MIGRATION.md").read_text(encoding="utf-8")
SKILL = ".agents/skills/permit-cpp-migrate/SKILL.md"

# Applications name these IDs in their tickets and reports, so an ID never changes. The compiler
# does not report the first ones.
SILENT = [f"CPP-1-{number:02}" for number in range(1, 10)]
IDS = SILENT + [f"CPP-1-{number}" for number in range(20, 31)]

HEADING = re.compile(r"^#{2,3} (.+)$", re.M)
FENCE = re.compile(r"^(?:([^\n]+):\n\n)?```(\w+)\n(.*?)^```$", re.M | re.S)
CODE = re.compile(r"`([^`]+)`")

INCLUDES = """
#include <chrono>
#include <cstdint>
#include <future>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include <permit/permit.h>
"""


@dataclass(frozen=True)
class Block:
    """A block of code with the words above it. `line` is where the code starts in the file."""

    label: str | None
    language: str
    code: str
    line: int


@dataclass(frozen=True)
class Section:
    """The text under a heading, up to the next one. `line` is the one of the heading."""

    title: str
    text: str
    line: int

    @property
    def id(self) -> str | None:
        """The ID of a change, or None for another heading."""
        match = re.match(r"(CPP-1-\d\d) · ", self.title)
        return match and match[1]

    @property
    def blocks(self) -> list[Block]:
        """The code."""
        return [
            Block(match[1], match[2], match[3], self.line + self.text[: match.start(3)].count("\n"))
            for match in FENCE.finditer(self.text)
        ]

    @property
    def prose(self) -> str:
        """The text without the code and the tables."""
        return re.sub(r"^\|.*$", "", FENCE.sub("", self.text), flags=re.M)

    @property
    def tables(self) -> list[list[dict[str, str]]]:
        """The rows of each table. A row has the cell for the head of each column."""
        tables = []
        for table in re.findall(r"(?:^\|.*\n)+", FENCE.sub("", self.text), re.M):
            heads, _, *rows = (
                [c.strip() for c in row.split("|")[1:-1]] for row in table.splitlines()
            )
            tables.append([dict(zip(heads, row, strict=True)) for row in rows])
        return tables


def sections(text: str) -> list[Section]:
    """Returns the parts of a page of Markdown."""
    found = list(HEADING.finditer(text))
    ends = [match.start() for match in found[1:]] + [len(text)]
    return [
        Section(match[1], text[match.end() : end], text[: match.start()].count("\n") + 1)
        for match, end in zip(found, ends, strict=True)
    ]


def anchors(text: str) -> list[str]:
    """Returns the names that a link to a heading can have, as GitHub makes them."""
    titles = [re.sub(r"[^\w -]", "", section.title.lower()) for section in sections(text)]
    return [title.replace(" ", "-") for title in titles]


ENTRIES = [section for section in sections(GUIDE) if section.id]
ENTRY = {section.id: section for section in ENTRIES}


@cache
def headers() -> str:
    """Returns every public header, without the comments."""
    files = sorted((ROOT / "include").rglob("*.h"))
    return "\n".join(re.sub(r"//.*", "", file.read_text(encoding="utf-8")) for file in files)


@cache
def services() -> dict[str, str]:
    """Returns the class of each service by the method of Client that returns it."""
    return {name: kind for kind, name in re.findall(r"(\w+Service) (\w+)\(\) const;", headers())}


def compile_errors(program: str) -> list[tuple[str, str]]:
    """Returns the place of each error, as `#line` names it, and its text."""
    compiler = os.environ.get("CXX", "c++")
    version = subprocess.run([compiler, "--version"], capture_output=True, text=True, check=True)
    command = [compiler, "-std=c++17", "-fsyntax-only", "-Werror", "-I", str(ROOT / "include")]
    if "clang" in version.stdout:
        command.append("-ferror-limit=0")
    command += ["-x", "c++", "-"]
    run = subprocess.run(command, input=INCLUDES + program, capture_output=True, text=True)
    errors = re.findall(r"^(.+?:\d+):\d+: (?:fatal )?error: (.+)$", run.stderr, re.M)
    if run.returncode != 0 and not errors:
        raise RuntimeError(f"{compiler} failed: {run.stderr}")
    return errors


def declaration(name: str, number: int) -> str:
    """Returns C++ that compiles only if the SDK has the name, such as `UsersService::sync`."""
    owner, _, member = name.partition("::")
    if not member:
        return f"namespace name_{number} {{ using permit::{name}; }}"
    if re.search(rf"template <[^>]+>\s+(?:class|struct) {owner}\b", headers()):
        owner += "<int>"
    base = f"permit::{owner}"
    return f"struct Name{number} : {base} {{ using {base}::{member}; }};"


def missing(names: set[str]) -> list[str]:
    """Returns the names that the headers do not have."""
    lines = [f'#line 1 "{name}"\n{declaration(name, i)}' for i, name in enumerate(sorted(names))]
    return sorted({place.removesuffix(":1") for place, _ in compile_errors("\n".join(lines))})


def names_in(code: str) -> set[str]:
    """Returns the classes, and the members with their class, that a piece of code names."""
    found = set(re.findall(r"\bpermit::(\w+)", code))
    for owner, member in re.findall(r"\b([A-Z]\w+)::(\w+)", code):
        if not re.match(r"OAI|OpenAPI|Permit$|Q[A-Z]|Qt6", owner):
            found.add(f"{owner}::{member}")
    found |= {f"Client::{method}" for method in re.findall(r"(?<!/)\bclient\.(\w+)", code)}
    for service, method in re.findall(r"\b(\w+)\(\)(?:\.(\w+))?", code):
        if service in services():
            found.add(f"{services()[service]}::{method}" if method else f"Client::{service}")
    return found


def snake(name: str) -> str:
    """Returns the C++ name of a name of the spec kit."""
    return re.sub(r"(?<=[a-z0-9])([A-Z])", r"_\1", name).lower()


def camel(name: str) -> str:
    """Returns the name that the old client gave an operation, such as `getUser`."""
    first, *words = name.split("_")
    return first + "".join(word.capitalize() for word in words)


@cache
def operations() -> list[dict[str, str]]:
    """Returns the operations of the spec kit, with their C++ service and method."""
    kit = json.loads((ROOT / "api-specs/ir.json").read_text(encoding="utf-8"))
    return [
        {
            **{key: row[key] for key in ("id", "server", "http_method", "path")},
            "service": snake(row["service"]),
            "method": "remove" if row["method"] == "delete" else snake(row["method"]),
        }
        for row in kit["operations"]
    ]


class GuideTest(unittest.TestCase):
    maxDiff = None

    def test_has_each_id_once_and_the_silent_changes_first(self) -> None:
        titles = [section.id or section.title for section in sections(GUIDE)]
        start = titles.index("Changes that the compiler does not report") + 1

        self.assertEqual(IDS, [entry.id for entry in ENTRIES])
        self.assertEqual([*SILENT, "Setup"], titles[start : start + len(SILENT) + 1])

    def test_has_old_and_new_code_for_each_change(self) -> None:
        for entry in ENTRIES:
            labels = [block.label for block in entry.blocks]
            with self.subTest(entry.id):
                self.assertEqual(["Before", "1.0"], labels[:2])
                # A block with Qt cannot be compiled here.
                self.assertLessEqual(set(labels[2:]), {"In a Qt application"})

    def test_has_each_heading_and_file_that_a_link_names(self) -> None:
        links = re.findall(r"\]\(([^)\s]+)\)|^\[[^\]]+\]: (\S+)", GUIDE, re.M)
        for link in sorted({inline or reference for inline, reference in links}):
            if link.startswith("https:"):
                continue
            file, _, anchor = link.partition("#")
            with self.subTest(link):
                text = (ROOT / file).read_text(encoding="utf-8") if file else GUIDE
                self.assertIn(anchor, ["", *anchors(text)])

    def test_new_code_compiles(self) -> None:
        blocks = [b for e in ENTRIES for b in e.blocks if (b.label, b.language) == ("1.0", "cpp")]
        samples = [
            f"void sample_{block.line}([[maybe_unused]] const permit::Client& client) {{ {{\n"
            f'#line {block.line} "MIGRATION.md"\n{block.code}}} }}'
            for block in blocks
        ]

        self.assertEqual([], compile_errors("\n".join(samples)))
        self.assertGreater(len(blocks), 15)

    def test_the_target_of_the_new_build_file_exists(self) -> None:
        build = (ROOT / "src/CMakeLists.txt").read_text(encoding="utf-8")
        code = ENTRY["CPP-1-20"].blocks[1].code

        self.assertIn("find_package(Permit 1.0 REQUIRED)", code)
        for target in re.findall(r"Permit::\w+", code):
            self.assertIn(f"add_library({target} ALIAS", build)


class NewNamesTest(unittest.TestCase):
    maxDiff = None

    # The columns that name what an application used before.
    OLD = ("Before", "Other names", "Route", "Request")

    def cells(self) -> list[str]:
        rows = [row for entry in ENTRIES for table in entry.tables for row in table]
        return [cell for row in rows for head, cell in row.items() if head not in self.OLD]

    def test_classes_and_methods_exist(self) -> None:
        texts = self.cells() + [entry.prose for entry in ENTRIES]
        names = set().union(*(names_in(code) for text in texts for code in CODE.findall(text)))

        self.assertEqual([], missing(names))
        self.assertGreater(len(names), 100)

    def test_other_methods_of_the_calls_exist(self) -> None:
        names = set()
        for row in ENTRY["CPP-1-27"].tables[0]:
            kind = services()[CODE.findall(row["1.0"])[0].removesuffix("()")]
            others = re.findall(r"`\w+` is `(\w+)`(?: or `(\w+)`)?", row["Other names"])
            names |= {f"{kind}::{method}" for pair in others for method in pair if method}

        self.assertEqual([], missing(names))

    def test_names_without_a_class_exist(self) -> None:
        """Names such as `list` in a table, `per_page` in the text, and `page.total_count`."""
        cells = {code for text in self.cells() for code in CODE.findall(text)}
        prose = {code for entry in ENTRIES for code in CODE.findall(entry.prose)}
        names = {code.removesuffix("()") for code in cells}
        names |= {code for code in prose if "_" in code}
        names = {name for name in names if re.fullmatch(r"[a-z][a-z0-9_]*", name)}
        for code in cells | prose:
            if re.match(r"[a-z]\w*\.[a-z]", code):
                names |= set(re.findall(r"\.([a-z_]+)", code))
        names -= {"find_package", "add_subdirectory", "https_proxy", "all_proxy", "has_value"}

        self.assertEqual([], sorted(names - set(re.findall(r"\w+", headers()))))
        self.assertGreater(len(names), 30)


class OldNamesTest(unittest.TestCase):
    maxDiff = None

    def test_each_old_call_has_its_new_name(self) -> None:
        """An old call has the name of its operation. The guide gives a rule and the exceptions."""
        rule = {"create", "get", "update", "remove", "list"}
        others, services_of_the_table = {}, set()
        for row in ENTRY["CPP-1-27"].tables[0]:
            service = CODE.findall(row["1.0"])[0].removesuffix("()")
            services_of_the_table.add(service)
            for old, new in re.findall(r"`(\w+)` is `(\w+)`", row["Other names"]):
                others[old] = (service, new)

        found = {}
        for row in operations():
            old, new = camel(row["id"]), (row["service"], row["method"])
            if old in others:
                found[old] = new
            elif row["service"] in services_of_the_table and row["method"] in rule:
                verb = re.sub(r"[A-Z].*", "", old).replace("delete", "remove")
                with self.subTest(old):
                    self.assertEqual(row["method"], verb)

        self.assertEqual(others, found)
        self.assertEqual((19, 20), (len(services_of_the_table), len(others)))

    def test_calls_without_a_replacement_are_not_in_the_sdk(self) -> None:
        gone = [call for r in ENTRY["CPP-1-29"].tables[0] for call in CODE.findall(r["Before"])[1:]]
        gone += [call for r in ENTRY["CPP-1-28"].tables[0] for call in CODE.findall(r["Before"])]

        # The old client had 153 calls, and 92 of them are in the SDK.
        self.assertEqual(153 - 92, len(set(gone)))
        self.assertEqual(set(), set(gone) & {camel(row["id"]) for row in operations()})

    def test_routes_lead_to_the_service_of_the_operation(self) -> None:
        pdp, api, _ = ENTRY["CPP-1-30"].tables
        methods = {f"client.{row['method']}" for row in operations() if row["service"] == "permit"}
        for row in pdp[:8]:
            http_method, path = CODE.findall(row["Route"])[0].split()
            found = {
                f"client.{o['method']}"
                for o in operations()
                if (o["http_method"], o["path"]) == (http_method, path) and o["service"] == "permit"
            }
            with self.subTest(row["Route"]):
                self.assertLessEqual(found, set(CODE.findall(row["1.0"])))
                self.assertEqual(1, len(found & methods))

        targets = {
            route: CODE.findall(r["1.0"])[0] for r in api for route in CODE.findall(r["Route"])
        }
        for row in operations():
            if row["server"] == "pdp":
                continue
            path = row["path"].replace("{proj_id}", "{p}").replace("{env_id}", "{e}")
            path = path.replace("{resource_id}", "{resource}")
            path = path.replace("{elements_config_id}", "{config}")
            route = max((r for r in targets if path.startswith(r)), key=len, default="")
            own = "client.get_scope" if row["service"] == "permit" else f"{row['service']}()"
            with self.subTest(row["id"]):
                self.assertEqual(own, targets.get(route))


class SkillTest(unittest.TestCase):
    def setUp(self) -> None:
        self.skill = (ROOT / SKILL).read_text(encoding="utf-8")

    def test_names_each_change_and_the_silent_ones_in_its_table(self) -> None:
        table = "".join(re.findall(r"^\s*\|.*$", self.skill, re.M))

        self.assertEqual(SILENT, sorted(set(re.findall(r"CPP-1-\d\d", table))))
        self.assertEqual(IDS, sorted(set(re.findall(r"CPP-1-\d\d", self.skill))))

    def test_new_names_exist(self) -> None:
        names = set().union(*(names_in(code) for code in CODE.findall(self.skill)))
        settings = re.findall(r"\w+", " ".join(re.findall(r"`options\.([\w.]+)", self.skill)))

        self.assertIn("Error", names)
        self.assertEqual([], missing(names))
        self.assertIn("max_retries", settings)
        self.assertEqual(set(), set(settings) - set(re.findall(r"\w+", headers())))

    def test_has_the_name_of_its_folder_and_leads_to_the_guide(self) -> None:
        name = Path(SKILL).parent.name

        self.assertTrue(self.skill.startswith(f"---\nname: {name}\ndescription: "))
        self.assertIn("https://github.com/permitio/permit-cpp/blob/main/MIGRATION.md", self.skill)
        self.assertIn(f"/blob/main/{SKILL}", GUIDE)


if __name__ == "__main__":
    unittest.main()
