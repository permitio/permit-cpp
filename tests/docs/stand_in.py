"""A local server that answers as the Permit API and a PDP do.

It knows the operations of `api-specs/ir.json`. A reply has the keys of the path and the fields of
the request, and else an example value of the right type. Each check is allowed, a list has one
page, and a task is done.
"""

import json
import re
import sys
import threading
import time
from collections.abc import Mapping, Sequence
from dataclasses import dataclass, field
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any
from urllib.parse import parse_qsl, unquote, urlsplit

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "api-specs"))

from permit_cases.examples import Examples  # noqa: E402

KIT = json.loads((ROOT / "api-specs/ir.json").read_text(encoding="utf-8"))
MODELS = {model["name"]: model for model in KIT["models"]}
EXAMPLES = Examples(KIT["models"])

# The question for the project and the environment of the API key.
SCOPE = "GET /v2/api-key/scope"


@dataclass(frozen=True)
class Reply:
    """What to send for a request, as it is."""

    status: int
    body: Any = None
    headers: Mapping[str, str] = field(default_factory=dict)
    # The seconds before the reply.
    delay: float = 0


@dataclass(frozen=True)
class Turns:
    """One answer for each request of the same kind. The last one stays."""

    answers: Sequence[Any]


@dataclass(frozen=True)
class Request:
    """A request that came in. `line` is such as `GET /v2/x`, with the query."""

    line: str
    body: Any
    headers: Mapping[str, str]


def is_value_of(kind: dict[str, Any], value: Any) -> bool:
    """Returns whether a value of a request can stand in a reply where this type is."""
    match kind["kind"]:
        case "any":
            return True
        case "list":
            return isinstance(value, list) and all(is_value_of(kind["items"], v) for v in value)
        case "map":
            return isinstance(value, dict) and all(
                is_value_of(kind["values"], v) for v in value.values()
            )
        case "boolean":
            return isinstance(value, bool)
        case "integer":
            return isinstance(value, int)
        case "model" | "union" | "date-time":
            return False
        case _:
            return isinstance(value, str)


def example(kind: dict[str, Any], given: Mapping[str, Any]) -> Any:
    """Returns an example value of a type, with the fields that `given` names."""
    if kind["kind"] != "model":
        return EXAMPLES.value("item", kind, full=False)
    found = EXAMPLES.model(kind["name"], full=False)
    for part in MODELS[kind["name"]]["fields"]:
        name = part["name"]
        if name in given and is_value_of(part["type"], given[name]):
            found[name] = given[name]
        elif part["type"].get("name") == "TaskStatus":
            found[name] = "success"
        elif part["secret"]:
            found.setdefault(name, EXAMPLES.value(name, part["type"], full=False))
    return found


def keys_in(template: str, path: str) -> dict[str, str] | None:
    """Returns the keys in a path by the fields that hold them, or None for another path.

    `{user_id}` is the `user` of a role assignment, and the `key` of a user if it comes last.
    """
    match = re.fullmatch(re.sub(r"\{\w+\}", "([^/]+)", template), path)
    if match is None:
        return None
    values = [unquote(text) for text in match.groups()]
    names = [name.removesuffix("_id") for name in re.findall(r"\{(\w+)\}", template)]
    keys = dict(zip(names, values, strict=True))
    return {**keys, "key": values[-1]} if template.endswith("}") else keys


def find(method: str, path: str) -> tuple[dict[str, Any], dict[str, str]] | None:
    """Returns the operation and the keys in the path.

    `/users/bulk` also fits `/users/{user_id}`, so the path with the fewest keys counts.
    """
    found = []
    for operation in KIT["operations"]:
        for template in (operation["path"], operation["container_path"]):
            if operation["http_method"] != method or template is None:
                continue
            keys = keys_in(template, path)
            if keys is not None:
                found.append((operation, keys))
    return min(found, key=lambda pair: len(pair[1]), default=None)


def body_of(reply: dict[str, Any], given: Mapping[str, Any], sent: Any, answer: Any) -> Any:
    """Returns the body of a reply. `answer` has the items of a list, or fields of an object."""
    kind = reply["type"]
    if kind["kind"] in ("list", "page"):
        parts = answer if isinstance(answer, list) else [answer or {}]
        items = [example(kind["items"], {**given, **part}) for part in parts]
        if given.get("page", "1") != "1":
            items = []
        if "page" not in reply["shapes"]:
            return items
        return {"data": items, "total_count": len(parts), "page_count": 1}
    if kind["kind"] == "map":
        return answer or {}
    if reply["field"] is None:
        return {**example(kind, given), **(answer or {})}
    if isinstance(answer, list):
        return {reply["field"]: answer}
    if MODELS[kind["name"]]["fields"][0]["type"]["kind"] == "union":
        # The roles that inherit from a role, or that it inherits from: a list, or a page of it.
        return {reply["field"]: [example(reply["result"]["items"], {})]}
    # One answer for each question of the request, or one result of a search.
    body = {**example(kind, {}), **(answer or {})}
    asked = sent if isinstance(sent, list) else sent.get(reply["field"])
    if isinstance(asked, list):
        body[reply["field"]] = body[reply["field"]] * len(asked)
    return body


def reply_to(request: Request, answers: Mapping[str, Any], turn: int = 0) -> Reply:
    """Returns the reply to a request. `answers` has what a sample needs, by `POST /path`.

    An answer is a Reply, the items of a list, or more fields of an object. `turn` is the number of
    earlier requests of the same kind.
    """
    method, target = request.line.split(" ", 1)
    url = urlsplit(target)
    answer = answers.get(f"{method} {unquote(url.path)}")
    if isinstance(answer, Turns):
        answer = answer.answers[min(turn, len(answer.answers) - 1)]
    if isinstance(answer, Reply):
        return answer
    if request.line == SCOPE:
        ids = {"organization_id": "o", "project_id": "p", "environment_id": "e"}
        return Reply(200, ids)
    found = find(method, url.path)
    if found is None:
        return Reply(501, {"detail": f"The spec kit has no {method} {url.path}."})
    operation, keys = found
    given = {**keys, **dict(parse_qsl(url.query))}
    if isinstance(request.body, dict):
        given |= request.body
    reply = operation["reply"]
    # The highest status is that of a new object, or of a reply without a body.
    status = max(reply["statuses"])
    if reply["type"] is None:
        return Reply(status, {} if "empty_object" in reply["shapes"] else None)
    return Reply(status, body_of(reply, given, request.body or {}, answer))


class Server(ThreadingHTTPServer):
    """A server that does not mind a client that is gone."""

    daemon_threads = True

    def handle_error(self, request: Any, client_address: Any) -> None:
        """Shows an error, unless the client closed the connection."""
        if not isinstance(sys.exception(), ConnectionError):
            super().handle_error(request, client_address)


class StandIn:
    """The server. It runs until the end of a `with` block."""

    def __init__(self) -> None:
        self.answers: Mapping[str, Any] = {}
        self.requests: list[Request] = []
        self._lock = threading.Lock()
        self._server = Server(("127.0.0.1", 0), self._handler())
        self.url = f"http://127.0.0.1:{self._server.server_port}"

    def __enter__(self) -> "StandIn":
        threading.Thread(target=self._server.serve_forever, daemon=True).start()
        return self

    def __exit__(self, *_: object) -> None:
        self._server.shutdown()
        self._server.server_close()

    def start(self, answers: Mapping[str, Any]) -> None:
        """Forgets the requests, and takes the answers for the next program."""
        with self._lock:
            self.answers, self.requests = answers, []

    def _handler(self) -> type[BaseHTTPRequestHandler]:
        stand_in = self

        class Handler(BaseHTTPRequestHandler):
            """Reads one request, and sends its reply."""

            protocol_version = "HTTP/1.1"

            def answer(self) -> None:
                text = self.rfile.read(int(self.headers.get("Content-Length", "0")))
                body = json.loads(text) if text else None
                request = Request(f"{self.command} {self.path}", body, dict(self.headers))
                with stand_in._lock:
                    turn = sum(earlier.line == request.line for earlier in stand_in.requests)
                    stand_in.requests.append(request)
                    answers = stand_in.answers
                reply = reply_to(request, answers, turn)
                time.sleep(reply.delay)
                data = b"" if reply.body is None else json.dumps(reply.body).encode()
                self.send_response(reply.status)
                for name, value in reply.headers.items():
                    self.send_header(name, value)
                if reply.status != 204:
                    self.send_header("Content-Type", "application/json")
                    self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)

            do_GET = do_POST = do_PUT = do_PATCH = do_DELETE = answer

            def log_message(self, format: str, *args: object) -> None:
                """Writes nothing."""

        return Handler
