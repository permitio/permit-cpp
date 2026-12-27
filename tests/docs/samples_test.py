"""Builds and runs every C++ sample of README.md, docs/ and the headers, and all of examples/.

Run `python3 -B tests/docs/samples_test.py`. It needs Python 3.11, CMake, libcurl and a C++17
compiler, as the SDK does. It builds the SDK in `build/docs`, which takes some minutes the first
time. `CMAKE_BUILD_PARALLEL_LEVEL` sets how many files are compiled at once.

`sample_cases.py` has what each sample has to do. The programs talk to the server of `stand_in.py`.
"""

import json
import os
import re
import subprocess
import tempfile
import unittest
from collections.abc import Mapping
from dataclasses import dataclass
from functools import cache
from pathlib import Path
from typing import Any

from sample_cases import CASES, DENY, EXAMPLES, Case
from stand_in import KIT, ROOT, SCOPE, Reply, Request, StandIn, example, find, reply_to

BUILD = ROOT / "build/docs"
PAGES = ["README.md", *sorted(f"docs/{file.name}" for file in (ROOT / "docs").glob("*.md"))]
# Its samples are parts of the sources of the SDK.
WITHOUT_SAMPLES = "docs/adding-operations.md"
HEADERS = sorted(
    file.relative_to(ROOT).as_posix() for file in (ROOT / "include/permit").rglob("*.h")
)

FENCE = re.compile(r"^( *)```(\S*)\n(.*?)^\1```$", re.M | re.S)
HEADING = re.compile(r"^#{1,3} (.+)$", re.M)
# The code in a comment of a header, and the class or the function that follows the comment.
COMMENTED = re.compile(r"(?:^ */// {5}.*\n)+", re.M)
DECLARED = re.compile(r"^(?! *///)(?:.*\b(?:class|struct) (\w+)(?: : .*)? \{$|.*?(\w+)\()", re.M)

INCLUDES = """\
#include <chrono>
#include <cstdint>
#include <exception>
#include <future>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/permit.h>
"""
PROJECT = """\
cmake_minimum_required(VERSION 3.22...4.4)
project(permit_docs LANGUAGES CXX)
find_package(Permit REQUIRED CONFIG)
if(NOT MSVC)
  # A sample can name a value that only its reader uses.
  add_compile_options(-Wall -Wextra -Werror -Wno-unused-variable)
endif()
link_libraries(Permit::Permit)
"""


@dataclass(frozen=True)
class Block:
    """A block of code. `line` is where the code starts in the file.

    In a header, `heading` is the name of what the comment describes.
    """

    page: str
    heading: str
    language: str
    code: str
    line: int

    @property
    def is_program(self) -> bool:
        """Whether it is a whole file."""
        return "int main(" in self.code


@cache
def text_of(page: str) -> str:
    """Returns a file of the repository."""
    return (ROOT / page).read_text(encoding="utf-8")


def prose_of(page: str) -> str:
    """Returns a page without its code, with the same number of lines."""
    return FENCE.sub(lambda match: "\n" * match[0].count("\n"), text_of(page))


@cache
def blocks(page: str) -> list[Block]:
    """Returns the code of a page, without the spaces in front of code in a list."""
    text = text_of(page)
    headings = [(match.start(), match[1]) for match in HEADING.finditer(prose_with_places(page))]
    found = []
    for match in FENCE.finditer(text):
        heading = [title for start, title in headings if start < match.start()][-1]
        code = re.sub(rf"^{match[1]}", "", match[3], flags=re.M)
        line = text[: match.start(3)].count("\n") + 1
        found.append(Block(page, heading, match[2], code, line))
    return found


def prose_with_places(page: str) -> str:
    """Returns a page with spaces in place of its code, so that each place stays the same."""
    return FENCE.sub(lambda match: re.sub(r"[^\n]", " ", match[0]), text_of(page))


def header_blocks(page: str) -> list[Block]:
    """Returns the code in the comments of a header."""
    text = text_of(page)
    found = []
    for match in COMMENTED.finditer(text):
        declared = DECLARED.search(text, match.end())
        assert declared is not None
        code = re.sub(r"^ */// {5}", "", match[0], flags=re.M)
        line = text[: match.start()].count("\n") + 1
        found.append(Block(page, declared[1] or declared[2], "cpp", code, line))
    return found


@cache
def samples() -> dict[tuple[str, str, int], Block]:
    """Returns the C++ samples as `sample_cases.CASES` names them."""
    found: dict[tuple[str, str, int], Block] = {}
    code = [block for page in PAGES if page != WITHOUT_SAMPLES for block in blocks(page)]
    code += [block for header in HEADERS for block in header_blocks(header)]
    for block in code:
        if block.language == "cpp":
            number = 1
            while (block.page, block.heading, number) in found:
                number += 1
            found[block.page, block.heading, number] = block
    return found


def tables(page: str) -> list[list[list[str]]]:
    """Returns the rows of each table of a page, without the head. A row is a list of cells."""
    found = re.findall(r"(?:^\|.*\n)+", prose_of(page), re.M)
    rows = [[re.split(r" ?\| ?", row)[1:-1] for row in table.splitlines()[2:]] for table in found]
    return rows


def anchors(page: str) -> set[str]:
    """Returns the names that a link to a heading can have, as GitHub makes them."""
    titles = HEADING.findall(prose_with_places(page))
    return {re.sub(r"[^\w -]", "", title.lower()).replace(" ", "-") for title in titles}


def names(text: str) -> list[str]:
    """Returns the texts in backquotes."""
    return re.findall(r"`([^`]+)`", text)


def snake(name: str) -> str:
    """Returns the C++ name of a method of the spec kit."""
    name = re.sub(r"(?<=[a-z0-9])([A-Z])", r"_\1", name).lower()
    return "remove" if name == "delete" else name


def write(path: Path, text: str) -> None:
    """Writes a file, unless it is the same already: the build then has nothing to do."""
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")


def run(*command: str | Path) -> None:
    """Runs a step of the build. Raises an error with the end of its output if it fails."""
    done = subprocess.run(command, capture_output=True, text=True)
    if done.returncode != 0:
        raise AssertionError(f"{command} failed:\n{(done.stdout + done.stderr)[-6000:]}")


def cmake_build(folder: Path) -> None:
    """Builds a project that is configured."""
    jobs = os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL", "4")
    run("cmake", "--build", folder, "--parallel", jobs)


def source_of(number: int, block: Block, case: Case) -> str:
    """Returns a function for a sample that is no whole program."""
    code = f'#line {block.line} "{block.page}"\n{block.code}'
    before, inside = (code, case.call) if case.call else ("", code)
    return (
        f"namespace sample_{number} {{\n{before}\n"
        f"void run([[maybe_unused]] const permit::Client& client) {{ {{\n{inside}\n}} }}\n}}\n"
    )


@cache
def programs() -> dict[tuple[str, str, int], list[str]]:
    """Builds everything, and returns the command for each sample."""
    project, commands = PROJECT, {}
    parts: dict[str, list[tuple[int, str]]] = {}
    for number, (key, block) in enumerate(samples().items()):
        if block.is_program:
            target = f"program_{number}"
            code = f'#line {block.line} "{block.page}"\n{block.code}'
            write(BUILD / f"source/{target}.cpp", code)
            project += f"add_executable({target} {target}.cpp)\n"
            commands[key] = [str(BUILD / "built" / target)]
        else:
            place = "headers" if block.page in HEADERS else block.page.removesuffix(".md")
            target = "samples_" + re.sub(r"\W", "_", place)
            parts.setdefault(target, []).append((number, source_of(number, block, CASES[key])))
            commands[key] = [str(BUILD / "built" / target), str(number)]
    for target, sources in parts.items():
        calls = "\n".join(
            f'    if (name == "{number}") sample_{number}::run(client);' for number, _ in sources
        )
        main = (
            "int main(int, char** arguments) {\n  const std::string name = arguments[1];\n"
            f"  try {{\n    const permit::Client client;\n{calls}\n"
            "  } catch (const std::exception& error) {\n"
            '    std::cerr << "Nobody caught: " << error.what();\n    return 1;\n  }\n}\n'
        )
        write(
            BUILD / f"source/{target}.cpp", INCLUDES + "".join(code for _, code in sources) + main
        )
        project += f"add_executable({target} {target}.cpp)\n"
    for file in example_files():
        project += f'add_executable(example_{file.stem} "{file.as_posix()}")\n'
    write(BUILD / "source/CMakeLists.txt", project)
    debug, installed = "-DCMAKE_BUILD_TYPE=Debug", BUILD / "installed"
    run("cmake", "-S", ROOT, "-B", BUILD / "sdk", debug, "-DBUILD_TESTING=OFF")
    cmake_build(BUILD / "sdk")
    run("cmake", "--install", BUILD / "sdk", "--config", "Debug", "--prefix", installed)
    package = f"-DPermit_ROOT={installed}"
    run("cmake", "-S", BUILD / "source", "-B", BUILD / "built", debug, package)
    cmake_build(BUILD / "built")
    return commands


def example_files() -> list[Path]:
    """Returns the programs in examples/."""
    return sorted((ROOT / "examples").glob("*.cpp"))


def in_order(line: str) -> str:
    """Returns a request with the parts of its query in the order of their names."""
    path, _, query = line.partition("?")
    return f"{path}?{'&'.join(sorted(query.split('&')))}"


def without_times(output: str) -> str:
    """Returns an output with the same time everywhere."""
    return re.sub(r"\d+ ms", "N ms", output)


class PagesTest(unittest.TestCase):
    """What can be checked without a compiler."""

    maxDiff = None

    def test_each_sample_has_a_case(self) -> None:
        self.assertEqual(sorted(samples()), sorted(CASES))

    def test_each_block_names_its_language(self) -> None:
        for page in PAGES:
            for block in blocks(page):
                with self.subTest(page, line=block.line):
                    self.assertIn(block.language, ("bash", "cmake", "cpp", "json", "sh", "text"))

    def test_commands_and_json_are_valid(self) -> None:
        for block in (block for page in PAGES for block in blocks(page)):
            with self.subTest(block.page, line=block.line):
                if block.language == "json":
                    json.loads(block.code)
                elif block.language in ("bash", "sh"):
                    done = subprocess.run(
                        ["bash", "-n"], input=block.code, capture_output=True, text=True
                    )
                    self.assertEqual((0, ""), (done.returncode, done.stderr))

    def test_has_each_file_and_heading_that_a_link_names(self) -> None:
        for page in PAGES:
            links = re.findall(r"\]\(([^)\s]+)\)|^\[[^\]]+\]: (\S+)", prose_of(page), re.M)
            for link in sorted({inline or reference for inline, reference in links}):
                if link.startswith("https:"):
                    continue
                file, _, anchor = link.partition("#")
                target = (ROOT / page).parent / file if file else ROOT / page
                with self.subTest(page, link=link):
                    self.assertTrue(target.exists())
                    if anchor:
                        name = target.resolve().relative_to(ROOT).as_posix()
                        self.assertIn(anchor, anchors(name))

    def test_each_reference_of_a_link_is_defined_and_used(self) -> None:
        for page in PAGES:
            prose = prose_of(page)
            defined = set(re.findall(r"^\[([^\]]+)\]: ", prose, re.M))
            used = set(re.findall(r"\]\[([^\]]+)\]", prose))
            with self.subTest(page):
                self.assertEqual(defined, used)

    def test_each_guide_is_in_the_readme(self) -> None:
        linked = set(re.findall(r"\((docs/[\w-]+\.md)", prose_of("README.md")))
        self.assertEqual(set(PAGES) - {"README.md", WITHOUT_SAMPLES}, linked)


class FactsTest(unittest.TestCase):
    """Compares what the pages say with the headers, the build files and the spec kit."""

    maxDiff = None

    def test_settings_have_each_member_and_its_variable(self) -> None:
        header = text_of("include/permit/client_options.h")
        body = re.search(r"^struct ClientOptions \{\n(.*?)^\};", header, re.M | re.S)
        assert body is not None
        members = re.findall(r"^  [\w:<>]+ (\w+)[ {]", body[1], re.M)
        rows = tables("docs/settings.md")[0]

        self.assertEqual(sorted(members), sorted(names(row[0])[0] for row in rows))
        variables = {names(row[1])[0] for row in rows if row[1]}
        self.assertEqual(set(re.findall(r"PERMIT_\w+_(?:KEY|URL)\b", header)), variables)
        self.assertEqual(
            [[*row[:3]] for row in rows[:3]], [row[:3] for row in tables("README.md")[3]]
        )

    def test_errors_have_each_class(self) -> None:
        classes = re.findall(r"^class (\w+)", text_of("include/permit/errors.h"), re.M)
        rows = tables("docs/errors.md")[0]

        self.assertEqual(sorted(classes), sorted(names(row[0])[0] for row in rows))

    def test_each_part_of_the_client_has_an_example(self) -> None:
        services = re.findall(r"\w+Service (\w+)\(\) const;", text_of("include/permit/client.h"))
        linked = re.findall(r"\[`(\w+)`\]\(examples/(\w+)\.cpp\)", text_of("README.md"))

        self.assertEqual(sorted((name, name) for name in services), sorted(linked))
        self.assertEqual({"check", *services}, {file.stem for file in example_files()})

    def test_early_access_parts_are_named(self) -> None:
        text = re.search(r"Some parts are early access.*?\n\n", text_of("README.md"), re.S)
        assert text is not None
        early = {snake(row["service"]) for row in KIT["operations"] if row["stage"] != "ga"}

        self.assertEqual(early, set(names(text[0])) - {"login_as"})

    def test_only_the_container_has_the_calls_that_the_pages_name(self) -> None:
        pdp = [row for row in KIT["operations"] if row["server"] == "pdp"]
        only = {snake(row["method"]) for row in pdp if row["container_only"]}

        table = tables("docs/checks.md")[0]
        self.assertEqual(only, {names(row[1])[0] for row in table if row[2] == "No"})
        choice = next(row for row in tables("README.md")[5] if "check_url" in row[0])
        self.assertEqual(only | {"get_all_local_role_assignments"}, set(names(choice[0])))

    def test_the_calls_that_wait_are_those_of_the_spec_kit(self) -> None:
        waits: dict[str, set[str]] = {}
        for row in KIT["operations"]:
            if row["waits_for_sync"]:
                waits.setdefault(snake(row["service"]), set()).add(snake(row["method"]))
        rows = tables("docs/facts-through-the-pdp.md")[0]

        self.assertEqual(waits, {names(row[0])[0]: set(names(row[1])) for row in rows})

    def test_the_writes_that_are_sent_again_are_those_of_the_spec_kit(self) -> None:
        # The page has words for reads, removals and checks, and names each other call.
        writes = {
            f"{snake(row['service'])}().{snake(row['method'])}"
            for row in KIT["operations"]
            if row["resend"]["rule"] == "if_failed"
            and row["server"] == "api"
            and row["http_method"] not in ("GET", "DELETE")
        }

        self.assertEqual(writes, set(names(tables("docs/http-client.md")[0][0][0])))

    def test_the_removals_that_fail_when_repeated_are_those_of_the_headers(self) -> None:
        fail = set()
        for file in (ROOT / "include/permit/services").glob("*.h"):
            header = file.read_text(encoding="utf-8")
            for comment, method in re.findall(r"((?:^ +///.*\n)+).*?(\w+)\(", header, re.M):
                text = re.sub(r"\s*/// ?", " ", comment)
                if re.search(r"(also if|although) an earlier (attempt|request)", text):
                    fail.add(f"{file.stem}().{method}")
        page = prose_of("docs/http-client.md")
        named = re.search(r"These throw `NotFoundError`.*?\. ", page, re.S)
        assert named is not None

        self.assertEqual(fail, set(names(named[0])) - {"NotFoundError"})

    def test_versions_are_those_of_the_build(self) -> None:
        readme, build = text_of("README.md"), text_of("CMakeLists.txt")
        version = re.search(r'PERMIT_VERSION "([\d.]+)"', text_of("include/permit/version.h"))
        curl = re.search(r"find_package\(CURL ([\d.]+) ", build)
        assert version is not None and curl is not None
        archives = re.findall(r"/v([\d.]+)/permit-cpp-([\d.]+)\.tar\.gz", readme)
        named, now = (
            [int(part) for part in text.split(".")] for text in (archives[0][0], version[1])
        )

        self.assertEqual([(archives[0][0], archives[0][0])], archives)
        self.assertIn(f"This page describes version {archives[0][0]}.", readme)
        # The checksum of a new version is known only after its release, and the README has it then.
        self.assertLessEqual(named, now)
        self.assertIn(f"libcurl {curl[1]}", readme.replace("\n", " "))
        for minimum in re.findall(r"cmake_minimum_required\(.*\)", readme):
            self.assertIn(minimum, build)


class StandInTest(unittest.TestCase):
    """The server that answers the programs."""

    def test_knows_each_operation(self) -> None:
        for operation in KIT["operations"]:
            method, body = operation["http_method"], operation["body"]
            for template in filter(None, (operation["path"], operation["container_path"])):
                path = re.sub(r"\{\w+\}", "a-key", template)
                with self.subTest(method, path=path):
                    found = find(method, path)
                    assert found is not None
                    self.assertEqual(operation["id"], found[0]["id"])
                    sent = example(body["type"], {}) if body else None
                    reply = reply_to(Request(f"{method} {path}", sent, {}), {})
                    self.assertIn(reply.status, operation["reply"]["statuses"])


class RunTest(unittest.TestCase):
    """Builds the programs once, and runs each of them."""

    maxDiff = None

    @classmethod
    def setUpClass(cls) -> None:
        cls.commands = programs()
        cls.server = cls.enterClassContext(StandIn())
        cls.folder = Path(cls.enterClassContext(tempfile.TemporaryDirectory()))
        # A sample of the settings names this file.
        (cls.folder / "certificates.pem").write_text("not read, because no URL is https\n")

    def run_program(
        self, command: list[str], answers: Mapping[str, Any], **variables: str | None
    ) -> tuple[int, str, list[Request]]:
        """Returns the exit code, the output and the requests. None takes a variable away."""
        given = {
            "PERMIT_API_KEY": "key-of-a-test",
            "PERMIT_API_URL": self.server.url,
            "PERMIT_PDP_URL": self.server.url,
            **variables,
        }
        environment = {name: value for name, value in os.environ.items() if "proxy" not in name}
        environment |= {name: value for name, value in given.items() if value is not None}
        self.server.start(answers)
        done = subprocess.run(
            command,
            cwd=self.folder,
            env=environment,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=60,
        )
        return done.returncode, done.stdout, list(self.server.requests)

    def test_each_sample_does_what_its_page_says(self) -> None:
        for key, case in CASES.items():
            with self.subTest(key):
                code, output, requests = self.run_program(self.commands[key], case.answers)

                self.assertEqual(without_times(case.output), without_times(output))
                self.assertEqual(0, code)
                sent = [request for request in requests if request.line != SCOPE]
                if isinstance(case.answers.get("POST /allowed"), Reply) and not case.requests:
                    continue  # A call that was cancelled may have sent its request.
                wanted = [row if isinstance(row, tuple) else (row, None) for row in case.requests]
                self.assertEqual(
                    [in_order(row[0]) for row in wanted], [in_order(r.line) for r in sent]
                )
                for (line, body), request in zip(wanted, sent, strict=True):
                    if body is not None:
                        self.assertEqual((line, body), (line, request.body))
                if case.headers:
                    self.assertLessEqual(case.headers.items(), sent[0].headers.items())

    def test_each_output_on_a_page_is_that_of_a_sample(self) -> None:
        for page in PAGES:
            outputs = {without_times(case.output) for key, case in CASES.items() if key[0] == page}
            for block in blocks(page):
                if block.language == "text":
                    with self.subTest(page, line=block.line):
                        self.assertIn(without_times(block.code), outputs)

    def test_each_example_works(self) -> None:
        for file in example_files():
            with self.subTest(file.stem):
                command = [str(BUILD / "built" / f"example_{file.stem}")]
                code, output, requests = self.run_program(command, EXAMPLES.get(file.stem, {}))

                self.assertEqual(0, code, output)
                self.assertNotEqual([], [r.line for r in requests if r.line != SCOPE], output)

    def test_the_check_example_gives_access_only_for_a_decision(self) -> None:
        command = [str(BUILD / "built/example_check")]
        answers = {
            "Here is the report\n": {},
            "No access\n": {"POST /allowed": DENY},
            "The check failed. ": {"POST /allowed": Reply(200, {"result": True})},
        }
        for start, answer in answers.items():
            with self.subTest(start):
                code, output, _ = self.run_program(command, answer)

                self.assertEqual(0, code)
                self.assertTrue(output.startswith(start), output)
                self.assertEqual(start == "Here is the report\n", "report" in output)

    def test_the_check_of_the_header_gives_access_only_for_a_decision(self) -> None:
        command = self.commands["include/permit/client.h", "check", 1]
        failed = "No access, because the check failed: check: "
        # Nothing listens on port 1.
        pdp = "http://localhost:1"
        for start, answers, url in (
            ("Here is the report\n", {}, self.server.url),
            ("No access\n", {"POST /allowed": DENY}, self.server.url),
            (failed, {"POST /allowed": Reply(200, {"result": True})}, self.server.url),
            (failed, {}, pdp),
        ):
            with self.subTest(start, url=url):
                code, output, _ = self.run_program(command, answers, PERMIT_PDP_URL=url)

                self.assertEqual(0, code)
                self.assertTrue(output.startswith(start), output)
                self.assertEqual(start.startswith("Here"), "Here is the report" in output)

    def test_the_first_program_explains_what_is_wrong(self) -> None:
        """The table of the texts in the guide for the first program."""
        command = self.commands["README.md", "Check your first permission", 1]
        rows = [names(row[0])[0] for row in tables("docs/getting-started.md")[2]]
        # Nothing listens on port 1.
        pdp = "http://localhost:1"
        found = [
            self.run_program(command, {}, PERMIT_API_KEY=None),
            self.run_program(command, {}, PERMIT_PDP_URL=pdp),
            self.run_program(command, {"POST /allowed": Reply(403)}),
            self.run_program(command, {"POST /allowed": Reply(500)}),
        ]

        for text, (code, output, _) in zip(rows, found, strict=True):
            with self.subTest(text):
                self.assertEqual(1, code)
                start = text.replace("http://localhost:7766", pdp)
                self.assertTrue(output.startswith(start), output)

    def test_the_build_files_of_the_readme_work(self) -> None:
        whole, package = (b.code for b in blocks("README.md") if b.language == "cmake")
        key = ("README.md", "Check your first permission", 1)
        for name, text, option in (
            # Only the download is replaced. The library itself is built already.
            ("fetch", whole, f"-DFETCHCONTENT_SOURCE_DIR_PERMIT={ROOT}"),
            (
                "package",
                "cmake_minimum_required(VERSION 3.22...4.4)\nproject(my_app LANGUAGES CXX)\n"
                f"add_executable(my_app main.cpp)\n{package}",
                f"-DPermit_ROOT={BUILD / 'installed'}",
            ),
        ):
            write(BUILD / name / "CMakeLists.txt", text)
            write(BUILD / name / "main.cpp", samples()[key].code)
            run("cmake", "-S", BUILD / name, "-B", BUILD / name / "built", option)
        cmake_build(BUILD / "package/built")
        code, output, _ = self.run_program([str(BUILD / "package/built/my_app")], {})

        self.assertEqual((0, "Allowed\n"), (code, output))


if __name__ == "__main__":
    unittest.main()
