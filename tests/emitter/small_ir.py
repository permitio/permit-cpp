"""A small IR for the tests of the emitter, with every key that the emitter reads."""

from typing import Any

import emitter

Json = dict[str, Any]
TEXT: Json = {"kind": "string"}


def field(name: str, kind: Json = TEXT, **changes: Any) -> Json:
    """Returns a field that can be left out and cannot be null."""
    return {
        "name": name,
        "sdk_name": name,
        "doc": f"The {name} of the pet.",
        "type": kind,
        "required": False,
        "nullable": False,
        "default": None,
        "clears": False,
        "secret": False,
        "redacted": False,
        "only_some_calls": False,
        "constraints": {},
        "refuses": [],
        **changes,
    }


def model(name: str, direction: str, *fields: Json, **changes: Any) -> Json:
    """Returns an object of the control plane."""
    return {
        "name": name,
        "spec": "control-plane",
        "stage": "ga",
        "internal": False,
        "direction": direction,
        "kind": "object",
        "doc": f"About {name}.",
        "required_arguments": [],
        "fields": list(fields),
        **changes,
    }


def enum(name: str, direction: str, *values: str, **changes: Any) -> Json:
    """Returns an enum of the control plane."""
    texts = {value: f"What {value} means." for value in values}
    changes = {"kind": "enum", "values": list(values), "value_docs": texts, **changes}
    described = model(name, direction, **changes)
    del described["fields"], described["required_arguments"]
    return described


def operation(name: str, sends: str | None = None, **changes: Any) -> Json:
    """Returns an operation of the service `pets`."""
    return {
        "id": f"{name}_with_a_longer_id",
        "name": name,
        "service": "pets",
        "method": name,
        "http_method": "POST",
        "path": "/v2/pets/{pet_id}",
        "container_path": None,
        "container_only": None,
        "body": {"type": {"kind": "model", "name": sends}} if sends else None,
        "resend": {"rule": "if_refused", "exceptions": []},
        "waits_for_sync": False,
        **changes,
    }


def files(*models: Json, operations: tuple[Json, ...] = ()) -> dict[str, str]:
    """Returns what the emitter writes, by the name of the file."""
    written = emitter.emit({"format": 1, "models": models, "operations": operations})
    return {path.removeprefix("include/permit/models/"): text for path, text in written.items()}


def part(text: str, start: str) -> str:
    """Returns the lines of a text from the one that starts with `start` to the next empty one."""
    lines = text.splitlines()
    first = next(number for number, line in enumerate(lines) if line.startswith(start))
    end = lines.index("", first) if "" in lines[first:] else len(lines)
    return "\n".join(lines[first:end])
