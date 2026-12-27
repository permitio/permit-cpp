"""Writes the method, the path and the rule for a second try of each operation."""

from collections.abc import Iterable, Iterator
from typing import Any

from emitter_parts import files, names
from emitter_parts.texts import WIDTH

# The rule depends on the body here. The two services share a function for it.
_BY_HAND = frozenset(["assign_role", "assign_role_to_user"])


def header(operations: Iterable[dict[str, Any]]) -> str:
    """Returns src/generated/routes.h."""
    ordered = sorted(operations, key=lambda operation: str(operation["name"]))
    names.check_distinct("routes.h", (names.identifier(each["name"]) for each in ordered))
    return files.header(
        "PERMIT_GENERATED_ROUTES_H",
        '"core/route.h"',
        "permit::detail::routes",
        [line for operation in ordered for line in _route(operation)],
    )


def _route(operation: dict[str, Any]) -> Iterator[str]:
    name, resend = operation["name"], operation["resend"]
    if resend["exceptions"] and name not in _BY_HAND:
        raise ValueError(f"{name} is sent again by a rule that depends on its body.")
    waits = _bool(operation["waits_for_sync"])
    in_container_only = _bool(operation["container_only"] is not None)
    yield f"/// {operation['service']}.{operation['method']}"
    yield f"inline constexpr Route {names.identifier(name)}{{"
    yield f'    "{name}", "{operation["http_method"]}",'
    yield from _path(operation["path"])
    yield from _path(operation["container_path"] or "")
    yield f"    Resend::{resend['rule']}, {waits}, {in_container_only}}};"


def _path(path: str) -> Iterator[str]:
    """Yields the text of a path, on several lines if it is too long for one."""
    room = WIDTH - len('    "",')
    while len(path) > room:
        end = path.rindex("/", 0, room)
        yield f'    "{path[:end]}"'
        path = path[end:]
    yield f'    "{path}",'


def _bool(value: bool) -> str:
    return "true" if value else "false"
