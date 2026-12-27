"""Tests what an enum becomes."""

import re
import unittest

from small_ir import enum, field, files, model, part


class EnumTest(unittest.TestCase):
    """The class of an enum."""

    def test_a_constant_has_the_value_in_snake_case(self) -> None:
        status = enum("PetStatus", "reply", "IN_CARE", "Basic", "bool", "no-id")
        text = files(status)
        constants = re.findall(r"^    (\w+),?$", part(text["enums.h"], "class PetStatus"), re.M)
        self.assertEqual(constants, ["in_care", "basic", "bool_", "no_id"])
        self.assertIn(
            "constexpr std::array<std::string_view, 4> "
            'values_of_pet_status{"IN_CARE", "Basic", "bool", "no-id"};',
            text["src/generated/enums.cpp"],
        )

    def test_a_constant_has_the_text_of_its_value(self) -> None:
        texts = {"NEW": "Seen by [[Pet.owner]] only.", "old": ""}
        status = enum("PetStatus", "reply", "NEW", "old", value_docs=texts)
        self.assertIn(
            "  enum Known {\n    /// Seen by Pet::owner only.\n    new_,\n    old\n  };",
            files(status, model("Pet", "reply", field("owner")))["enums.h"],
        )

    def test_the_class_takes_a_constant_and_any_text(self) -> None:
        text = files(enum("PetStatus", "request", "new"))
        self.assertIn("  PetStatus(Known value);", text["enums.h"])
        self.assertIn("  explicit PetStatus(std::string value)", text["enums.h"])
        self.assertIn(
            "bool PetStatus::is_known() const noexcept {\n"
            "  return has(values_of_pet_status, value_);\n}",
            text["src/generated/enums.cpp"],
        )

    def test_a_constant_prints_as_its_value(self) -> None:
        text = files(enum("PetStatus", "reply", "IN_CARE"))
        start = "std::ostream& operator<<(std::ostream& out, PetStatus::Known value)"
        self.assertIn(f"{start};", text["enums.h"])
        self.assertIn(
            f"{start} {{\n  return out << PetStatus(value);\n}}", text["src/generated/enums.cpp"]
        )

    def test_a_constant_cannot_have_the_name_of_a_member(self) -> None:
        for values in (["value"], ["is_known"], ["a-b", "a_b"]):
            with self.subTest(values), self.assertRaisesRegex(ValueError, "PetStatus would have"):
                files(enum("PetStatus", "reply", *values))

    def test_a_value_that_is_no_name_stops_the_emitter(self) -> None:
        for value in ("", "1st", "*", "größe"):
            with self.subTest(value), self.assertRaisesRegex(ValueError, "is no name in C"):
                files(enum("PetStatus", "reply", value))

    def test_a_long_list_of_values_has_several_lines(self) -> None:
        values = [f"A_VALUE_WITH_A_LONG_NAME_{letter}" for letter in "abcdef"]
        text = files(enum("PetStatus", "reply", *values))
        for name in ("enums.h", "src/generated/enums.cpp"):
            self.assertLessEqual(max(map(len, text[name].splitlines())), 100)
        self.assertIn(
            '"A_VALUE_WITH_A_LONG_NAME_c",\n    "A_VALUE_WITH_A_LONG_NAME_d",',
            text["src/generated/enums.cpp"],
        )


class CodecTest(unittest.TestCase):
    """Which functions an enum needs."""

    def test_only_a_model_needs_a_codec(self) -> None:
        kind = {"kind": "enum", "name": "PetStatus"}
        status = enum("PetStatus", "both", "new")
        alone = files(status)
        self.assertNotIn("Codec<PetStatus>", alone["src/generated/codecs.h"])
        sent = files(status, model("Pet", "request", field("a", {"kind": "list", "items": kind})))
        self.assertEqual(
            part(sent["src/generated/codecs.h"], "struct Codec<PetStatus>").splitlines()[:3],
            [
                "struct Codec<PetStatus> {",
                "  static Json write(const PetStatus& value);",
                "};",
            ],
        )
        returned = files(status, model("Pet", "reply", field("a", kind)))["src/generated/codecs.h"]
        self.assertIn("  static PetStatus read(const Json& json, const Where& where);", returned)
        self.assertNotIn("write(const PetStatus&", returned)

    def test_the_tests_can_give_it_and_compare_it(self) -> None:
        for direction, given, returned in (
            ("request", True, False),
            ("reply", False, True),
            ("both", True, True),
        ):
            with self.subTest(direction):
                text = files(enum("PetStatus", direction, "new"))
                self.assertEqual("PetStatus" in text["tests/generated/arguments.h"], given)
                self.assertEqual("PetStatus" in text["tests/generated/arguments.cpp"], given)
                self.assertEqual("PetStatus" in text["tests/generated/results.h"], returned)
                self.assertEqual("PetStatus" in text["tests/generated/results.cpp"], returned)


if __name__ == "__main__":
    unittest.main()
