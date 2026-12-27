"""Installs the SDK as a customer does, and runs the first example of README.md with it.

    python3 scripts/consumer.py fetch dist/permit-cpp-1.0.0.tar.gz
    python3 scripts/consumer.py package dist/permit-cpp-1.0.0.tar.gz
    python3 scripts/consumer.py vcpkg dist/permit-cpp-1.0.0.tar.gz
    python3 scripts/consumer.py registry

`fetch` takes the archive with FetchContent, `package` installs it for find_package, `vcpkg` builds
it with the port in ports/, and `registry` builds the released version that versions/ lists. The
example has to ask a stand-in for the PDP for a decision. The last two ways need vcpkg: VCPKG_ROOT
or VCPKG_INSTALLATION_ROOT names its folder.
"""

import argparse
import hashlib
import json
import os
import platform
import re
import secrets
import shlex
import shutil
import subprocess
import sys
import tarfile
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PORT = "permitio-permit-cpp"
# Without the debug build of libcurl and OpenSSL, which nobody runs here.
TRIPLETS = {
    ("Linux", "x86_64"): "x64-linux-release",
    ("Linux", "aarch64"): "arm64-linux-release",
    ("Darwin", "arm64"): "arm64-osx-release",
    ("Windows", "AMD64"): "x64-windows",
    ("Windows", "ARM64"): "arm64-windows",
}


class ConsumerError(Exception):
    """What is wrong, for a person."""


def run(*command: str | Path, env: dict[str, str] | None = None) -> None:
    """Runs a command and shows it. A failure stops everything."""
    print("+", *command, flush=True)
    # CMake would take an empty CMAKE_GENERATOR for a name.
    given = {name: value for name, value in os.environ.items() if value}
    subprocess.run(command, check=True, env={**given, **(env or {})})


def build(source: Path, folder: Path, *options: str, env: dict[str, str] | None = None) -> None:
    """Configures and builds the project in `source`."""
    run("cmake", "-S", source, "-B", folder, "-DCMAKE_BUILD_TYPE=Release", *options, env=env)
    run("cmake", "--build", folder, "--config", "Release", "--parallel", "4")


def first_example() -> str:
    """Returns the first C++ block of README.md, which has to be a whole program."""
    text = (ROOT / "README.md").read_text(encoding="utf-8")
    block = re.search(r"^```cpp\n(.*?)^```", text, re.DOTALL | re.MULTILINE)
    if block is None or "int main(" not in block[1]:
        raise ConsumerError("The first C++ example of README.md has to be a program with a main.")
    return block[1]


def make_project(folder: Path) -> Path:
    """Makes the project of a customer: the one of the tests, with the example of the README."""
    project = folder / "customer"
    project.mkdir()
    shutil.copyfile(ROOT / "tests/consumer/CMakeLists.txt", project / "CMakeLists.txt")
    (project / "main.cpp").write_text(first_example(), encoding="utf-8")
    return project


def decide(folder: Path) -> None:
    """Runs the built example, which has to get a decision from a stand-in for the PDP."""
    key = f"permit_key_{secrets.token_hex(16)}"
    decisions = 0

    class Pdp(BaseHTTPRequestHandler):
        """Allows everything that has the right key."""

        protocol_version = "HTTP/1.1"

        def do_POST(self) -> None:
            nonlocal decisions
            self.rfile.read(int(self.headers.get("Content-Length", "0")))
            if self.headers.get("Authorization") != f"Bearer {key}":
                status, reply = 401, {"detail": "wrong key"}
            elif self.path != "/allowed":
                status, reply = 404, {"detail": "unknown path"}
            else:
                decisions += 1
                status, reply = 200, {"allow": True}
            body = json.dumps(reply).encode()
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

    with ThreadingHTTPServer(("127.0.0.1", 0), Pdp) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        url = f"http://127.0.0.1:{server.server_port}"
        try:
            run(
                *("ctest", "--test-dir", folder, "--build-config", "Release"),
                *("--no-tests=error", "--verbose"),
                env={"PERMIT_API_KEY": key, "PERMIT_PDP_URL": url, "PERMIT_API_URL": url},
            )
        finally:
            server.shutdown()
    if decisions == 0:
        raise ConsumerError("The example of README.md did not ask the PDP for a decision.")


def fetch(archive: Path, folder: Path, url: str | None) -> None:
    """Uses FetchContent, as the README says."""
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    built = folder / "build"
    build(
        make_project(folder),
        built,
        "-DPERMIT_FROM=archive",
        # A path, because CMake does not understand file:///D:/ of Windows.
        f"-DPERMIT_URL={url or archive.as_posix()}",
        f"-DPERMIT_SHA256={digest}",
    )
    decide(built)


def package(archive: Path, folder: Path) -> None:
    """Installs the SDK with CMake, and finds it with find_package."""
    with tarfile.open(archive) as files:
        files.extractall(folder, filter="data")
    source = folder / archive.name.removesuffix(".tar.gz")
    build(source, folder / "sdk", "-DBUILD_TESTING=OFF")
    installed = folder / "installed"
    run("cmake", "--install", folder / "sdk", "--config", "Release", "--prefix", installed)
    built = folder / "build"
    build(
        make_project(folder),
        built,
        "-DPERMIT_FROM=package",
        f"-DPermit_ROOT={installed.as_posix()}",
    )
    decide(built)


def vcpkg_folder() -> Path | None:
    """Returns where vcpkg is. Only a person's machine may do without it."""
    folder = os.environ.get("VCPKG_ROOT") or os.environ.get("VCPKG_INSTALLATION_ROOT")
    if folder:
        return Path(folder)
    if os.environ.get("CI"):
        raise ConsumerError("There is no vcpkg. Set VCPKG_ROOT to its folder.")
    print("Not tried, because there is no vcpkg here. Set VCPKG_ROOT to its folder.")
    return None


def build_with_vcpkg(
    vcpkg: Path, folder: Path, project: Path, *options: str, env: dict[str, str] | None = None
) -> None:
    """Builds the project with the libcurl of vcpkg, and with the SDK from a port."""
    pinned = json.loads((ROOT / ".github/vcpkg/vcpkg.json").read_text(encoding="utf-8"))
    manifest = {"dependencies": [PORT], "builtin-baseline": pinned["builtin-baseline"]}
    (project / "vcpkg.json").write_text(json.dumps(manifest), encoding="utf-8")
    toolchain = (vcpkg / "scripts/buildsystems/vcpkg.cmake").as_posix()
    built = folder / "build"
    build(
        project,
        built,
        "-DPERMIT_FROM=package",
        f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
        f"-DVCPKG_TARGET_TRIPLET={TRIPLETS[platform.system(), platform.machine()]}",
        *options,
        env=env,
    )
    decide(built)


def overlay(archive: Path, folder: Path) -> None:
    """Uses the port with the archive, which nobody has published yet."""
    if (vcpkg := vcpkg_folder()) is None:
        return
    port = folder / "ports" / PORT
    shutil.copytree(ROOT / "ports" / PORT, port)
    digest = hashlib.sha512(archive.read_bytes()).hexdigest()
    recipe = port / "portfile.cmake"
    text, count = re.subn(r"SHA512 [0-9a-f]+", f"SHA512 {digest}", recipe.read_text("utf-8"))
    if count != 1:
        raise ConsumerError(f"ports/{PORT}/portfile.cmake needs one line with SHA512.")
    recipe.write_text(text, encoding="utf-8")
    manifest = json.loads((port / "vcpkg.json").read_text(encoding="utf-8"))
    manifest["version"] = archive.name.removeprefix("permit-cpp-").removesuffix(".tar.gz")
    (port / "vcpkg.json").write_text(json.dumps(manifest), encoding="utf-8")
    # vcpkg does not download a file that is here already with the right checksum.
    downloads = folder / "downloads"
    downloads.mkdir()
    shutil.copy(archive, downloads)
    build_with_vcpkg(
        vcpkg,
        folder,
        make_project(folder),
        f"-DVCPKG_OVERLAY_PORTS={port.parent.as_posix()}",
        env={"VCPKG_DOWNLOADS": str(downloads)},
    )


def registry(folder: Path) -> None:
    """Uses this repository as a registry of vcpkg, with the version that it lists last."""
    baseline = json.loads((ROOT / "versions/baseline.json").read_text(encoding="utf-8"))
    if PORT not in baseline["default"]:
        print("Not tried, because versions/ lists no released version yet.")
        return
    if (vcpkg := vcpkg_folder()) is None:
        return
    head = subprocess.run(
        ["git", "-C", ROOT, "rev-parse", "HEAD"], check=True, capture_output=True, text=True
    ).stdout.strip()
    source = {
        "kind": "git",
        "repository": ROOT.as_uri(),
        "baseline": head,
        "packages": [PORT],
    }
    project = make_project(folder)
    (project / "vcpkg-configuration.json").write_text(
        json.dumps({"registries": [source]}), encoding="utf-8"
    )
    build_with_vcpkg(vcpkg, folder, project)


def main() -> int:
    """Tries one way, and returns the exit code."""
    parser = argparse.ArgumentParser(
        description="Installs the SDK as a customer does, and runs the first example of README.md."
    )
    ways = parser.add_subparsers(dest="way", required=True)
    for name in ("fetch", "package", "vcpkg"):
        way = ways.add_parser(name)
        way.add_argument("archive", type=lambda text: Path(text).resolve(strict=True))
        if name == "fetch":
            way.add_argument("--url", help="where to get the same archive from")
    ways.add_parser("registry")
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temporary:
        folder = Path(temporary).resolve()
        try:
            if options.way == "fetch":
                fetch(options.archive, folder, options.url)
            elif options.way == "package":
                package(options.archive, folder)
            elif options.way == "vcpkg":
                overlay(options.archive, folder)
            else:
                registry(folder)
        except ConsumerError as error:
            print(f"::error::{error}", file=sys.stderr)
            return 1
        except subprocess.CalledProcessError as error:
            print(
                f"::error::The way '{options.way}' failed with exit code {error.returncode} of this"
                f" command: {shlex.join(map(str, error.cmd))}",
                file=sys.stderr,
            )
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
