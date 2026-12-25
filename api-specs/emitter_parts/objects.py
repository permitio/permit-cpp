"""Writes a struct for each object, how it is read and sent, and how it is compared and printed."""

from collections.abc import Iterator

from emitter_parts import files
from emitter_parts.plan import Enum, Member, Models, Object
from emitter_parts.texts import WIDTH, comment


def header(models: Models) -> str:
    """Returns include/permit/models/objects.h."""
    return files.header(
        "PERMIT_MODELS_OBJECTS_H",
        "<cstdint>\n<iosfwd>\n<map>\n<optional>\n<string>\n<type_traits>\n<utility>\n<vector>"
        "\n\n<permit/field.h>\n<permit/json.h>\n<permit/models/enums.h>"
        "\n<permit/proxy_config_secret.h>\n<permit/secret.h>\n<permit/timestamp.h>",
        "permit",
        ["\n\n".join("\n".join(_struct(model)) for model in models.objects)],
    )


def codecs_header(models: Models) -> str:
    """Returns src/generated/codecs.h."""
    return files.header(
        "PERMIT_GENERATED_CODECS_H",
        '<permit/models.h>\n\n"json/codec.h"',
        "permit::detail",
        [
            *(_codec(enum.name, enum.read, enum.written) for enum in _in_a_codec(models)),
            *(_codec(model.name, model.returned, model.sent) for model in models.objects),
        ],
    )


def codecs(models: Models) -> str:
    """Returns src/generated/codecs.cpp."""
    return files.source(
        '"generated/codecs.h"\n\n"models/unions.h"',
        "permit::detail",
        [
            "\n\n".join(
                "\n".join(function)
                for functions in (
                    *map(_codec_of_enum, _in_a_codec(models)),
                    *map(_codec_of_object, models.objects),
                )
                for function in functions
            )
        ],
    )


def text(models: Models) -> str:
    """Returns src/generated/text.cpp."""
    return files.source(
        '<ostream>\n\n<permit/models.h>\n\n"json/print.h"',
        "permit",
        ["\n\n".join("\n".join(_text(model)) for model in models.objects)],
    )


# The struct


def _struct(model: Object) -> Iterator[str]:
    name = model.name
    yield from comment("", *model.doc)
    yield f"struct {name} {{"
    if model.arguments:
        if model.returned:
            yield "  /// Creates one without values, which a reply fills."
            yield f"  {name}() = default;"
        yield "  /// Takes the fields that the API needs."
        yield from _constructor(model)
        yield from _only_a_bool(model)
        yield ""
    for member in model.members:
        yield from comment("  ", member.doc)
        yield f"  {member.declared} {member.name}{member.start};"
    yield "};"
    yield from files.fitted("bool operator==(", _both(name), ");")
    yield from files.fitted("bool operator!=(", _both(name), ");")
    yield f"std::ostream& operator<<(std::ostream& out, const {name}& value);"


def _constructor(model: Object) -> list[str]:
    arguments = model.arguments
    start = f"  {'explicit ' if len(arguments) == 1 else ''}{model.name}("
    parameters = [f"{member.kind} {_parameter(member)}" for member in arguments]
    values = [f"{member.name}({_moved(member)})" for member in arguments]
    line = f"{start}{', '.join(parameters)}) : {', '.join(values)} {{}}"
    if len(line) <= WIDTH:
        return [line]
    first, *others = values
    return [
        *files.fitted(start, parameters, ")"),
        f"      : {first}" + "".join(f",\n        {value}" for value in others) + " {}",
    ]


def _only_a_bool(model: Object) -> list[str]:
    """Returns a constructor that keeps another type, such as a text, from becoming a flag."""
    flags = [member for member in model.arguments if member.kind == "bool"]
    if not flags:
        return []
    if len(flags) > 1:
        raise ValueError(f"{model.name} has more than one flag as an argument.")
    parameters = [
        f"{'T' if member in flags else member.kind} {_parameter(member)}"
        for member in model.arguments
    ]
    return [
        f"  /// Does not compile: `{flags[0].name}` takes only a bool.",
        "  template <class T, std::enable_if_t<!std::is_same_v<T, bool>, int> = 0>",
        *files.fitted(f"  {model.name}(", parameters, ") = delete;"),
    ]


def _parameter(member: Member) -> str:
    # Two underscores in a row are reserved, so `operator_` becomes `operator_value`.
    return f"{member.name.rstrip('_')}_value"


def _moved(member: Member) -> str:
    value = _parameter(member)
    return f"std::move({value})" if member.moved else value


# The codecs


def _in_a_codec(models: Models) -> list[Enum]:
    """Returns the enums that a model holds. The others are only filters."""
    return [enum for enum in models.enums if enum.read or enum.written]


def _codec(name: str, read: bool, write: bool) -> str:
    lines = ["template <>", f"struct Codec<{name}> {{"]
    if read:
        lines.append(f"  static {name} read(const Json& json, const Where& where);")
    if write:
        lines.append(f"  static Json write(const {name}& value);")
    return "\n".join([*lines, "};"])


def _codec_of_enum(enum: Enum) -> Iterator[list[str]]:
    name = enum.name
    if enum.read:
        yield [
            *files.fitted(
                f"{name} Codec<{name}>::read(", ["const Json& json", "const Where& where"], ") {"
            ),
            f"  return {name}(Codec<std::string>::read(json, where));",
            "}",
        ]
    if enum.written:
        yield [
            f"Json Codec<{name}>::write(const {name}& value) {{",
            "  return value.value();",
            "}",
        ]


def _codec_of_object(model: Object) -> Iterator[list[str]]:
    name = model.name
    if model.returned:
        yield [
            *files.fitted(
                f"{name} Codec<{name}>::read(",
                ["const Json& json", "const Where& /*where*/"],
                ") {",
            ),
            f'  const ObjectReader in(json, "{name}");',
            f"  {name} value;",
            *(f"  {member.read}" for member in model.by_json_name),
            "  return value;",
            "}",
        ]
    if model.sent:
        yield [
            f"Json Codec<{name}>::write(const {name}& value) {{",
            f'  ObjectWriter out("{name}");',
            *(f"  {line}" for member in model.by_json_name for line in member.write),
            "  return out.finish();",
            "}",
        ]


# The operators


def _both(name: str) -> list[str]:
    return [f"const {name}& left", f"const {name}& right"]


def _text(model: Object) -> Iterator[str]:
    name = model.name
    pairs = (f"left.{member.name} == right.{member.name}" for member in model.members)
    yield from (
        *files.fitted("bool operator==(", _both(name), ") {"),
        "  return " + " &&\n         ".join(pairs) + ";",
        "}",
        *files.fitted("bool operator!=(", _both(name), ") {"),
        "  return !(left == right);",
        "}",
        f"std::ostream& operator<<(std::ostream& out, const {name}& value) {{",
        f'  return out << detail::ModelText("{name}")',
    )
    for member in model.members:
        method = "hide" if member.hidden else "add"
        yield f'        .{method}("{member.name}", value.{member.name})'
    yield "        .finish();"
    yield "}"
