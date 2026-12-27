"""Names in C++: PascalCase for types, and snake_case for everything else."""

import re
from collections.abc import Iterable

_KEYWORDS = frozenset(
    """
    alignas alignof and and_eq asm auto bitand bitor bool break case catch char char16_t char32_t
    char8_t class co_await co_return co_yield compl concept const const_cast consteval constexpr
    constinit continue decltype default delete do double dynamic_cast else enum explicit export
    extern false float for friend goto if inline int long mutable namespace new noexcept not not_eq
    nullptr operator or or_eq private protected public register reinterpret_cast requires return
    short signed sizeof static static_assert static_cast struct switch template this thread_local
    throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while
    xor xor_eq
    """.split()
)
# Macros of windows.h, of the C library and of compilers. Those in capitals can't be a name here.
_MACROS = frozenset(
    "environ errno far interface linux max min near small stderr stdin stdout unix".split()
)
_NAME = re.compile(r"[a-z][a-z0-9]*(_[a-z0-9]+)*")


def snake(name: str) -> str:
    """Returns `bulk_assign` for `bulkAssign`, and `invalid_input` for `INVALID_INPUT`."""
    if not name.isupper():
        name = re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", name)
    return re.sub(r"[-_ ]+", "_", name.lower())


def pascal(name: str) -> str:
    """Returns `ApiKeys` for `apiKeys`."""
    return name[:1].upper() + name[1:]


def identifier(name: str) -> str:
    """Returns the name of a member or a constant, with a `_` at the end if C++ has the word."""
    name = snake(name)
    if not _NAME.fullmatch(name):
        raise ValueError(f"{name!r} is no name in C++.")
    return f"{name}_" if name in _KEYWORDS or name in _MACROS else name


def method(name: str) -> str:
    """Returns the name of a method. `delete` is the only one that changes."""
    return "remove" if name == "delete" else snake(name)


def check_distinct(owner: str, names: Iterable[str]) -> None:
    """Raises an error if one type would have a name twice."""
    seen: set[str] = set()
    for name in names:
        if name in seen:
            raise ValueError(f"{owner} would have the name {name} twice.")
        seen.add(name)
