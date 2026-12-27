"""Writes how the tests turn JSON into the arguments of a call, and a result into JSON.

It uses the reader of nlohmann, so that a mistake in the reader of the SDK cannot hide itself.
"""

from collections.abc import Iterator

from emitter_parts import files
from emitter_parts.plan import Models, Object

_INCLUDES = '<permit/models.h>\n\n"conformance/values.h"'


def arguments_header(models: Models) -> str:
    """Returns tests/generated/arguments.h."""
    return files.header(
        "PERMIT_TESTS_GENERATED_ARGUMENTS_H",
        _INCLUDES,
        "permit::test",
        [
            f"template <>\nstruct Argument<{model.name}> {{\n"
            f"  static {model.name} read(const nlohmann::json& json);\n}};"
            for model in (*models.enums, *models.objects)
            if model.sent
        ],
    )


def arguments(models: Models) -> str:
    """Returns tests/generated/arguments.cpp."""
    functions = [
        f"{_reads(enum.name)}\n  return {enum.name}(Argument<std::string>::read(json));\n}}"
        for enum in models.enums
        if enum.sent
    ]
    functions += ["\n".join(_argument(model)) for model in models.objects if model.sent]
    return files.source('"generated/arguments.h"', "permit::test", ["\n\n".join(functions)])


def results_header(models: Models) -> str:
    """Returns tests/generated/results.h."""
    return files.header(
        "PERMIT_TESTS_GENERATED_RESULTS_H",
        _INCLUDES,
        "permit::test",
        [
            f"template <>\nstruct Returned<{model.name}> {{\n"
            f"  static nlohmann::json write(const {model.name}& value);\n}};"
            for model in (*models.enums, *models.objects)
            if model.returned
        ],
    )


def results(models: Models) -> str:
    """Returns tests/generated/results.cpp."""
    functions = [
        f"{_writes(enum.name)}\n  return value.value();\n}}"
        for enum in models.enums
        if enum.returned
    ]
    functions += ["\n".join(_result(model)) for model in models.objects if model.returned]
    return files.source('"generated/results.h"', "permit::test", ["\n\n".join(functions)])


def _reads(name: str) -> str:
    start = f"{name} Argument<{name}>::read("
    return "\n".join(files.fitted(start, ["const nlohmann::json& json"], ") {"))


def _writes(name: str) -> str:
    start = f"nlohmann::json Returned<{name}>::write("
    return "\n".join(files.fitted(start, [f"const {name}& value"], ") {"))


def _argument(model: Object) -> Iterator[str]:
    name = model.name
    yield _reads(name)
    yield f'  FieldsOf in(json, "{name}");'
    if model.arguments:
        yield f"  {name} value("
        given = [f'      in.required<{each.kind}>("{each.json}")' for each in model.arguments]
        yield ",\n".join(given) + ");"
    else:
        yield f"  {name} value;"
    for member in model.by_json_name:
        if not member.argument:
            yield f'  in.field("{member.json}", value.{member.name});'
    yield "  in.finish();"
    yield "  return value;"
    yield "}"


def _result(model: Object) -> Iterator[str]:
    yield _writes(model.name)
    yield "  nlohmann::json object = nlohmann::json::object();"
    for member in model.by_json_name:
        yield f'  put(object, "{member.json}", value.{member.name});'
    yield "  return object;"
    yield "}"
