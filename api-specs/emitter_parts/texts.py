"""Turns the texts of the IR into comments for Doxygen."""

import re
import textwrap

from permit_specs.references import render

from emitter_parts import names

WIDTH = 100
"""The longest line of a generated file."""

FIXED_SPACE = "\N{NO-BREAK SPACE}"
"""Stands for a space where a line may not end."""
_CODE = r"`[^`]*`"
# Doxygen would read these as a command, a tag or a link. It links the key of a resource instance
# such as file:my_file too, unless the key is in quotes.
_MARKUP = re.compile(rf'{_CODE}|(?P<key>(?<!")\bfile:\w+)|[\\@<>#%]')
# At the start of a line, Markdown reads these as a list, a quote or a heading.
_NOT_FIRST = re.compile(r" (?=(?:[-+*=>]+|\d+[.)]) )")


class Texts:
    """Writes the comments of the generated code."""

    def __init__(self, fields: dict[str, dict[str, str]]) -> None:
        """Takes the C++ name of each field by its name in JSON, for each model of the IR."""
        self._fields = fields

    def paragraph(self, text: str, *more: str) -> str:
        """Returns a text of the IR, and sentences of the emitter after it, as one paragraph."""
        parts = [_sentence(part) for part in re.split(r"\n\s*\n", text)]
        shown = render(_MARKUP.sub(_escaped, " ".join(filter(None, parts))), self._link)
        return " ".join(filter(None, [shown, *more]))

    def _link(self, owner: str, member: str | None) -> str:
        if member and owner == "permit":
            return f"Client::{names.method(member)}"
        if member and owner[0].islower():
            return f"{names.pascal(owner)}Service::{names.method(member)}"
        if owner not in self._fields:
            raise ValueError(f"A text links to {owner}, which is no model.")
        return f"{owner}::{self._fields[owner][member]}" if member else owner


def comment(indent: str, *paragraphs: str) -> list[str]:
    """Returns the lines of a comment, with an empty one between its paragraphs."""
    lines: list[str] = []
    for paragraph in filter(None, paragraphs):
        if lines:
            lines.append(f"{indent}///")
        lines += [f"{indent}/// {line}" for line in _wrapped(paragraph, WIDTH - len(indent) - 4)]
    if any(line.endswith("\\") for line in lines):
        raise ValueError(f"A comment would go on after the backslash: {paragraphs}")
    return lines


def _sentence(text: str) -> str:
    """Returns a paragraph in one line that starts and ends as a sentence."""
    text = " ".join(text.split())
    if not any(character.isalpha() for character in text):
        return ""
    if "_" not in text.split()[0]:
        text = text[0].upper() + text[1:]
    return text if text[-1] in ".:,;!?" else f"{text}."


def _escaped(match: re.Match[str]) -> str:
    if match["key"]:
        return f'"{match["key"]}"'
    return match[0] if len(match[0]) > 1 else f"\\{match[0]}"


def _wrapped(text: str, width: int) -> list[str]:
    text = re.sub(_CODE, lambda code: code[0].replace(" ", FIXED_SPACE), text)
    lines = textwrap.wrap(
        _NOT_FIRST.sub(FIXED_SPACE, text), width, break_long_words=False, break_on_hyphens=False
    )
    return [line.replace(FIXED_SPACE, " ") for line in lines]
