"""Decides what each model and field of the IR becomes in C++."""

import json
import re
from collections.abc import Iterable, Iterator
from dataclasses import dataclass
from typing import Any

from emitter_parts import names
from emitter_parts.texts import Texts

Json = dict[str, Any]

# checks.h and auth_zen.h have them.
_BY_HAND = frozenset(
    """
    AuthZenDecision AuthZenEvaluation AuthZenMetadata AuthZenResource AuthZenSubject
    AuthorizedUserAssignment AuthorizedUsers CheckRequest LocalRoleAssignment ObjectPermissions
    Resource ResourceDetails TenantDetails User UserPermissionsQuery
    """.split()
)
_SIMPLE = {
    "any": "Json",
    "boolean": "bool",
    "date-time": "Timestamp",
    "integer": "std::int64_t",
    "string": "std::string",
    "uuid": "std::string",
}
_COPIED = frozenset(["bool", "Timestamp", "std::int64_t"])
_TEXTS = "std::vector<std::string>"
_ONE_OR_MORE = [{"kind": "string"}, {"kind": "list", "items": {"kind": "string"}}]
_MEMBERS_OF_AN_ENUM = ("Known", "is_known", "value")

# The API needs this field although it has a default.
_ALWAYS_SENT = frozenset([("RoleDerivationSettings", "no_direct_roles_on_object")])
_MECHANISM = "If it is not set, the call sends the one of `secret`. It throws if the two differ."
_SAYS = {
    ("ProxyConfigCreate", "auth_mechanism"): _MECHANISM,
    ("ProxyConfigUpdate", "auth_mechanism"): _MECHANISM,
}
_EARLY_ACCESS = "Early access: it can change in any version."
_NOT_BLANK = "A blank one throws std::invalid_argument."

# Fields without a text in the spec, whose name alone says too little.
_WITHOUT_A_TEXT = {
    "assignments_created": "The number of role assignments that were created.",
    "assignments_removed": "The number of role assignments that were removed.",
    "created": "What was created.",
    "created_at": "When it was created.",
    "has_decision_logs": "Whether there are decision logs.",
    "is_active": "Whether it is active.",
    "last_used_at": "When it was last used.",
    "mau": "The number of monthly active users.",
    "num_shards": "The number of shards.",
    "updated": "What was changed.",
    "updated_at": "When it was last changed.",
}


@dataclass(frozen=True)
class Enum:
    """A text with known values."""

    name: str
    doc: tuple[str, ...]
    constants: dict[str, str]
    """The values, by the name of the constant."""
    sent: bool
    """An argument of a call can have it."""
    returned: bool
    """A result can have it."""
    written: bool
    """A model that is sent holds it."""
    read: bool
    """A model that is returned holds it."""


@dataclass(frozen=True)
class Member:
    """One field of a model."""

    json: str
    """The name in JSON."""
    name: str
    """The name in C++."""
    kind: str
    """The type of the value."""
    declared: str
    """The type of the member: `kind`, or a wrapper that can be empty."""
    start: str
    """What follows the name in the struct, such as `{}` or ` = false`."""
    doc: str
    read: str
    """The statement that reads it from `in` into `value`."""
    write: tuple[str, ...]
    """The statements that write it from `value` to `out`."""
    argument: bool = False
    """The constructor takes it."""
    hidden: bool = False
    """It can hold a credential or personal data."""

    @property
    def moved(self) -> bool:
        """Returns whether a constructor moves the value."""
        return self.kind not in _COPIED


@dataclass(frozen=True)
class Object:
    """A JSON object with fixed fields."""

    name: str
    doc: tuple[str, ...]
    members: tuple[Member, ...]
    """The arguments of the constructor first."""
    sent: bool
    returned: bool

    @property
    def arguments(self) -> list[Member]:
        """Returns what the constructor takes."""
        return [member for member in self.members if member.argument]

    @property
    def by_json_name(self) -> list[Member]:
        """Returns the members in the order in which they are read and written."""
        return sorted(self.members, key=lambda member: member.json)


@dataclass(frozen=True)
class Models:
    """The models to write."""

    enums: list[Enum]
    """By name."""
    objects: list[Object]
    """By name, but those that others hold come first."""


def build(ir: Json) -> Models:
    """Returns the models of the control plane. Stops at everything that it does not know."""
    return _Planner(ir).build()


class _Planner:
    def __init__(self, ir: Json) -> None:
        public = [model for model in ir["models"] if not model["internal"]]
        for model in public:
            if model["kind"] not in ("enum", "object"):
                raise ValueError(f"{model['name']} is of the unknown kind {model['kind']}.")
            if model["spec"] != "control-plane" and model["name"] not in _BY_HAND:
                raise ValueError(
                    f"{model['name']} is a new model of the PDP. Write it by hand, and add its"
                    " name to the list in api-specs/emitter_parts/plan.py."
                )
        self._models = {
            model["name"]: model for model in public if model["spec"] == "control-plane"
        }
        self._methods = _methods_that_send(ir)
        self._texts = Texts(
            {
                model["name"]: {
                    field["name"]: names.identifier(field["sdk_name"])
                    for field in model.get("fields", [])
                }
                for model in public
            }
        )

    def build(self) -> Models:
        objects = [self._object(model) for model in self._ordered()]
        enums = [
            self._enum(model) for _, model in sorted(self._models.items()) if _is(model, "enum")
        ]
        return Models(enums, objects)

    def _ordered(self) -> list[Json]:
        ordered: dict[str, Json] = {}
        open_names: list[str] = []

        def visit(name: str) -> None:
            if name in ordered or not _is(self._models[name], "object"):
                return
            if name in open_names:
                raise ValueError(f"{name} holds itself: {' > '.join([*open_names, name])}.")
            open_names.append(name)
            for held in _held_by(self._models[name]):
                visit(self._known(held))
            ordered[open_names.pop()] = self._models[name]

        for name in sorted(self._models):
            visit(name)
        return list(ordered.values())

    # Models

    def _enum(self, model: Json) -> Enum:
        name = model["name"]
        constants = {names.identifier(value): value for value in model["values"]}
        names.check_distinct(name, [*map(names.identifier, model["values"]), *_MEMBERS_OF_AN_ENUM])
        holders = [holder for holder in self._models.values() if name in _held_by(holder)]
        return Enum(
            name=name,
            doc=self._doc(model),
            constants=constants,
            sent=_is_sent(model),
            returned=_is_returned(model),
            written=any(map(_is_sent, holders)),
            read=any(map(_is_returned, holders)),
        )

    def _object(self, model: Json) -> Object:
        fields = model["fields"]
        needed = model["required_arguments"]
        ordered = [
            *(field for name in needed for field in fields if field["name"] == name),
            *(field for field in fields if field["name"] not in needed),
        ]
        describe = self._given if _is_sent(model) else self._returned
        members = tuple(describe(model, field) for field in ordered)
        names.check_distinct(model["name"], (member.name for member in members))
        return Object(
            name=model["name"],
            doc=self._doc(model),
            members=members,
            sent=_is_sent(model),
            returned=_is_returned(model),
        )

    def _doc(self, model: Json) -> tuple[str, ...]:
        early = _EARLY_ACCESS if model["stage"] == "early-access" else ""
        return (self._texts.paragraph(model["doc"]), early)

    # Fields

    def _given(self, model: Json, field: Json) -> Member:
        """Describes a field of a model that is sent, and maybe also returned."""
        where, key = f"{model['name']}.{field['name']}", (model["name"], field["name"])
        kind, name = self._kind(model, field), names.identifier(field["sdk_name"])
        if field["refuses"] and (field["refuses"] != ["blank"] or kind != "std::string"):
            raise ValueError(f"{where} refuses a value, and no code does that.")
        argument = field["name"] in model["required_arguments"]
        method, more, says = "add", "", self._default_of(model, field)
        if argument:
            says = ""
        elif key in _ALWAYS_SENT:
            method, more = "add_or", f", {_literal(field['default'])}"
            says = f"Sent as `{_literal(field['default'])}` if it is not set."
        elif field["required"] and field["clears"]:
            method = "add_required"
            says = (
                "The call throws std::invalid_argument if it is not set: assign a value, or"
                " `nullptr` to clear it."
            )
        elif field["required"]:
            if not field["nullable"]:
                raise ValueError(f"{where} is required, but no argument of the constructor.")
            method = "add_or_null"
            says = "" if "then sends null" in field["doc"] else "Sent as null if it is not set."
        elif field["clears"] and key not in _SAYS and "null to clear" not in field["doc"]:
            says = " ".join(filter(None, [says, "`nullptr` clears it."]))
        write = f'out.{method}("{field["name"]}", value.{name}{more});'
        checks: list[str] = []
        if field["refuses"]:
            says = " ".join(filter(None, [says, _NOT_BLANK]))
            checks = [f'out.require_text("{field["name"]}", value.{name});']
        declared, start = f"{'ClearableField' if field['clears'] else 'Field'}<{kind}>", "{}"
        if argument:
            declared, start = kind, self._empty(kind) if _is_returned(model) else ""
        read = f'in.{"required" if argument else "optional"}("{field["name"]}", value.{name});'
        if field["type"]["kind"] == "union" and kind == _TEXTS:
            where_ = f'Where{{"{model["name"]}", "{field["name"]}"}}'
            read = f"read_texts(in, {where_}, value.{name});"
        return Member(
            json=field["name"],
            name=name,
            kind=kind,
            declared=declared,
            start=start,
            doc=self._text_of(field, says),
            read=read,
            write=(*checks, write),
            argument=argument,
            hidden=field["secret"] or field["redacted"],
        )

    def _returned(self, model: Json, field: Json) -> Member:
        """Describes a field of a model that only a reply has."""
        kind, name = self._kind(model, field), names.identifier(field["sdk_name"])
        declared, start = f"std::optional<{kind}>", "{}"
        if field["required"] and field["nullable"]:
            method = "required_or_null"
        elif field["required"]:
            method, declared, start = "required", kind, self._empty(kind)
        elif field["default"] is None or field["only_some_calls"]:
            method = "optional"
        else:
            method, declared, start = "defaulted", kind, self._start(field)
        return Member(
            json=field["name"],
            name=name,
            kind=kind,
            declared=declared,
            start=start,
            doc=self._text_of(field, ""),
            read=f'in.{method}("{field["name"]}", value.{name});',
            write=(),
            hidden=field["secret"] or field["redacted"],
        )

    def _kind(self, model: Json, field: Json) -> str:
        """Returns the type of a value in C++."""
        kind = field["type"]
        try:
            if kind["kind"] == "union" and kind["name"] == "ProxyConfigSecret":
                return "ProxyConfigSecret"
            if kind["kind"] == "union" and kind["options"] == _ONE_OR_MORE and field["clears"]:
                return _TEXTS
            if field["secret"]:
                if kind["kind"] != "string":
                    raise ValueError("a credential that is no text")
                return "Secret"
            return self._type(kind)
        except ValueError as error:
            raise ValueError(f"{model['name']}.{field['name']}: {error}") from error

    def _type(self, kind: Json) -> str:
        match kind:
            case {"kind": "enum" | "model", "name": name}:
                return self._known(name)
            case {"kind": "map", "values": {"kind": "any"}}:
                return "JsonObject"
            case {"kind": "map", "values": values}:
                return f"std::map<std::string, {self._type(values)}>"
            case {"kind": "list", "items": items}:
                return f"std::vector<{self._type(items)}>"
            case {"kind": name} if name in _SIMPLE:
                return _SIMPLE[name]
        raise ValueError(f"unknown type {json.dumps(kind)}")

    def _known(self, name: str) -> str:
        if name not in self._models:
            raise ValueError(f"{name} is no model that is generated")
        return name

    def _empty(self, kind: str) -> str:
        """Returns how a member starts that has no value yet."""
        is_enum = kind in self._models and _is(self._models[kind], "enum")
        return '{""}' if is_enum or kind == "Secret" else "{}"

    def _start(self, field: Json) -> str:
        """Returns how a member starts that has a default."""
        kind, default = field["type"], field["default"]
        if default in ([], {}, ""):
            return "{}"
        if kind["kind"] == "enum":
            values = self._models[kind["name"]]["values"]
            return f" = {kind['name']}::{names.identifier(values[values.index(default)])}"
        return f" = {_literal(default)}"

    # Texts

    def _text_of(self, field: Json, says: str) -> str:
        shown = "Printed as `[REDACTED]`." if field["secret"] or field["redacted"] else ""
        text = field["doc"] if re.search("[A-Za-z]", field["doc"]) else _without_a_text(field)
        return self._texts.paragraph(text, says, shown)

    def _default_of(self, model: Json, field: Json) -> str:
        """Returns a sentence about what the API does without the field."""
        default, key = field["default"], (model["name"], field["name"])
        if key in _SAYS:
            return _SAYS[key]
        if default is None or default in ([], {}) or "leave it out" in field["doc"]:
            return ""
        # A change can keep the stored value in place of the default.
        if self._methods[model["name"]] & {"PATCH", "PUT"} or isinstance(default, list):
            return ""
        shown = default if isinstance(default, str) else json.dumps(default)
        return f"If it is not set, the API takes `{shown}`."


def _is(model: Json, kind: str) -> bool:
    return bool(model["kind"] == kind)


def _is_sent(model: Json) -> bool:
    return model["direction"] in ("request", "both")


def _is_returned(model: Json) -> bool:
    return model["direction"] in ("reply", "both")


def _held_by(model: Json) -> Iterator[str]:
    """Yields the models and enums in the fields of a model."""
    for field in model.get("fields", []):
        yield from _named_in(field["type"])


def _named_in(kind: Json) -> Iterator[str]:
    if kind["kind"] in ("enum", "model"):
        yield kind["name"]
    for inner in (kind.get("items"), kind.get("values"), *kind.get("options", [])):
        if inner:
            yield from _named_in(inner)


def _methods_that_send(ir: Json) -> dict[str, set[str]]:
    """Returns the HTTP methods of the calls that send a model, also as a part of another one."""
    models = {model["name"]: model for model in ir["models"]}
    found: dict[str, set[str]] = {name: set() for name in models}

    def visit(held: Iterable[str], method: str) -> None:
        for name in held:
            if method not in found[name]:
                found[name].add(method)
                visit(_held_by(models[name]), method)

    for operation in ir["operations"]:
        if operation["body"]:
            visit(_named_in(operation["body"]["type"]), operation["http_method"])
    return found


def _without_a_text(field: Json) -> str:
    name = field["sdk_name"]
    if name in _WITHOUT_A_TEXT:
        return _WITHOUT_A_TEXT[name]
    words = " ".join(
        {"id": "ID", "jwks": "JWKS", "pdp": "PDP", "url": "URL"}.get(w, w) for w in name.split("_")
    )
    counts = field["type"]["kind"] == "integer" and name.endswith("s")
    return f"The number of {words}." if counts else f"The {words}."


def _literal(value: Any) -> str:
    """Returns a default as C++."""
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, int):
        return str(value)
    raise ValueError(f"no C++ for the default {json.dumps(value)}")
