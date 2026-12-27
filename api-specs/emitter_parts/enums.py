"""Writes a class for each enum. It also holds a value that this version does not know."""

from collections.abc import Iterator

from emitter_parts import files, names
from emitter_parts.plan import Enum, Models
from emitter_parts.texts import comment


def header(models: Models) -> str:
    """Returns include/permit/models/enums.h."""
    return files.header(
        "PERMIT_MODELS_ENUMS_H",
        "<iosfwd>\n<string>\n<utility>",
        "permit",
        ["\n\n".join("\n".join(_class(enum)) for enum in models.enums)],
    )


def source(models: Models) -> str:
    """Returns src/generated/enums.cpp."""
    return files.source(
        "<permit/models/enums.h>\n\n<algorithm>\n<array>\n<cstddef>\n<ostream>\n<string_view>"
        '\n\n"json/text.h"',
        "permit",
        [
            "namespace {",
            "",
            "// The constants of each enum, in their order.",
            *(line for enum in models.enums for line in _values(enum)),
            "",
            "template <std::size_t Size>",
            "bool has(const std::array<std::string_view, Size>& values, std::string_view value) {",
            "  return std::find(values.begin(), values.end(), value) != values.end();",
            "}",
            "",
            "}  // namespace",
            "",
            "\n\n".join("\n".join(_functions(enum)) for enum in models.enums),
        ],
    )


def _class(enum: Enum) -> Iterator[str]:
    name, both = enum.name, [f"const {enum.name}& left", f"const {enum.name}& right"]
    yield from comment("", *enum.doc)
    yield from (
        f"class {name} {{",
        " public:",
        "  /// The values that this version of the SDK knows.",
        "  enum Known {",
        *_constants(enum),
        "  };",
        "",
        "  /// Takes a known value.",
        f"  {name}(Known value);",
        "  /// Takes any value, also one that this version does not know.",
        f"  explicit {name}(std::string value) : value_(std::move(value)) {{}}",
        "",
        "  /// Returns the text that the API uses.",
        "  [[nodiscard]] const std::string& value() const noexcept { return value_; }",
        "  /// Returns whether this version of the SDK knows the value.",
        "  [[nodiscard]] bool is_known() const noexcept;",
        "",
        *files.fitted("  friend bool operator==(", both, ") {"),
        "    return left.value_ == right.value_;",
        "  }",
        *files.fitted("  friend bool operator!=(", both, ") {"),
        "    return !(left == right);",
        "  }",
        "",
        " private:",
        "  std::string value_;",
        "};",
        f"std::ostream& operator<<(std::ostream& out, const {name}& value);",
        f"std::ostream& operator<<(std::ostream& out, {name}::Known value);",
    )


def _constants(enum: Enum) -> Iterator[str]:
    last = list(enum.constants)[-1]
    for constant, text in enum.texts.items():
        yield from comment("    ", text)
        yield f"    {constant}" if constant == last else f"    {constant},"


def _values(enum: Enum) -> list[str]:
    start = f"constexpr std::array<std::string_view, {len(enum.constants)}> {_list(enum)}{{"
    return files.fitted(start, [f'"{value}"' for value in enum.constants.values()], "};")


def _functions(enum: Enum) -> tuple[str, ...]:
    name = enum.name
    return (
        f"{name}::{name}(Known value)",
        f"    : value_({_list(enum)}.at(static_cast<std::size_t>(value))) {{}}",
        f"bool {name}::is_known() const noexcept {{",
        f"  return has({_list(enum)}, value_);",
        "}",
        f"std::ostream& operator<<(std::ostream& out, const {name}& value) {{",
        "  return out << detail::one_line(value.value());",
        "}",
        f"std::ostream& operator<<(std::ostream& out, {name}::Known value) {{",
        f"  return out << {name}(value);",
        "}",
    )


def _list(enum: Enum) -> str:
    return f"values_of_{names.snake(enum.name)}"
