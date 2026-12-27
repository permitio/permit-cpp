#!/usr/bin/env python3
"""An HTTPS server on 127.0.0.1 for the tests of the HTTP client.

python3 tests/support/tls_server.py <openssl> <folder> <name> <subject>

It makes a new key and a certificate for the name, such as IP:127.0.0.1, and writes its port into the
file `port` of the folder. It sends the same reply to each request, and ends when its input ends.
"""

import contextlib
import shutil
import socket
import ssl
import subprocess
import sys
import threading
from pathlib import Path

# A file of its own, because the default one differs between systems.
CONFIG = """[req]
distinguished_name = subject
x509_extensions = extensions
prompt = no

[subject]
CN = {subject}

[extensions]
basicConstraints = critical, CA:TRUE
subjectAltName = {name}
"""
REPLY = b"HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}"


def run(openssl: str, *arguments: str | Path) -> str:
    """Returns what the command prints."""
    done = subprocess.run([openssl, *map(str, arguments)], capture_output=True, text=True)
    if done.returncode != 0:
        sys.exit(f"tls_server.py: {openssl} {arguments[0]} failed: {done.stderr}")
    return done.stdout


def make_certificate(openssl: str, folder: Path, name: str, subject: str) -> None:
    """Writes the files `key` and `certificate`, and the folder `trusted` with the certificate."""
    config = folder / "config"
    config.write_text(CONFIG.format(name=name, subject=subject))
    certificate = folder / "certificate"
    curve = ("-pkeyopt", "ec_paramgen_curve:prime256v1", "-pkeyopt", "ec_param_enc:named_curve")
    files = ("-config", config, "-keyout", folder / "key", "-out", certificate)
    run(openssl, "req", "-x509", "-nodes", "-days", "2", "-newkey", "ec", *curve, *files)
    # A TLS library finds a certificate in a folder by this name.
    subject_hash = run(openssl, "x509", "-noout", "-subject_hash", "-in", certificate).strip()
    (folder / "trusted").mkdir()
    shutil.copy(certificate, folder / "trusted" / f"{subject_hash}.0")


def serve(listener: socket.socket, context: ssl.SSLContext) -> None:
    """Replies once on each connection, and closes it, although the reply does not say so."""
    while True:
        connection, _ = listener.accept()
        connection.settimeout(10)
        # A client that does not trust the certificate ends the connection.
        with (
            contextlib.suppress(OSError),
            context.wrap_socket(connection, server_side=True) as tls,
            tls.makefile("rb") as request,
        ):
            while request.readline().strip():
                pass
            tls.sendall(REPLY)


def main(openssl: str, folder: Path, name: str, subject: str) -> None:
    make_certificate(openssl, folder, name, subject)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(folder / "certificate", folder / "key")
    listener = socket.create_server(("127.0.0.1", 0))
    threading.Thread(target=serve, args=(listener, context), daemon=True).start()
    # The file has its name only when it is complete.
    unfinished = folder / "port.new"
    unfinished.write_text(str(listener.getsockname()[1]))
    unfinished.replace(folder / "port")
    sys.stdin.read()


if __name__ == "__main__":
    if len(sys.argv) != 5:
        sys.exit("usage: tls_server.py <openssl> <folder> <name> <subject>")
    main(sys.argv[1], Path(sys.argv[2]), *sys.argv[3:])
