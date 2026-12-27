"""Tests the comments and the names."""

import unittest

from emitter_parts import names
from emitter_parts.texts import Texts, comment

_TEXTS = Texts({"Pet": {"name": "name", "object": "object_key"}})


class ParagraphTest(unittest.TestCase):
    """The text of a comment."""

    def test_it_is_made_of_sentences(self) -> None:
        self.assertEqual(
            _TEXTS.paragraph("the name\nof the pet\n\n ... \n\nIt has one", "It is short."),
            "The name of the pet. It has one. It is short.",
        )
        self.assertEqual(_TEXTS.paragraph("Is it new?"), "Is it new?")
        self.assertEqual(_TEXTS.paragraph(""), "")

    def test_a_name_at_the_start_keeps_its_letters(self) -> None:
        self.assertEqual(_TEXTS.paragraph("pet_id:toy_id"), "pet_id:toy_id.")

    def test_a_link_has_the_name_in_cpp(self) -> None:
        for link, expected in (
            ("pets.bulkCreate", "PetsService::bulk_create"),
            ("pets.delete", "PetsService::remove"),
            ("permit.checkUrl", "Client::check_url"),
            ("Pet", "Pet"),
            ("Pet.object", "Pet::object_key"),
        ):
            self.assertEqual(_TEXTS.paragraph(f"See [[{link}]]."), f"See {expected}.")

    def test_a_link_to_no_model_stops_the_emitter(self) -> None:
        with self.assertRaisesRegex(ValueError, "links to Toy, which is no model"):
            _TEXTS.paragraph("See [[Toy]].")

    def test_doxygen_reads_a_text_as_it_is(self) -> None:
        self.assertEqual(
            _TEXTS.paragraph("Use <id> or a\\b, 5 % of @all, and `a <b> \\ c`."),
            "Use \\<id\\> or a\\\\b, 5 \\% of \\@all, and `a <b> \\ c`.",
        )

    def test_a_key_that_looks_like_a_url_is_in_quotes(self) -> None:
        self.assertEqual(
            _TEXTS.paragraph('The key (i.e: file:my_file), or "file:my_file".'),
            'The key (i.e: "file:my_file"), or "file:my_file".',
        )


class CommentTest(unittest.TestCase):
    """The lines of a comment."""

    def test_it_is_wrapped(self) -> None:
        lines = comment("  ", "word " * 40, "", "Next.")
        self.assertLessEqual(max(map(len, lines)), 100)
        self.assertEqual(lines[-2:], ["  ///", "  /// Next."])
        self.assertEqual(" ".join(line.strip(" /") for line in lines[:-2]), "word " * 39 + "word")

    def test_code_stays_on_one_line(self) -> None:
        lines = comment("", "x" * 85 + " `one two three` end")
        self.assertEqual(lines[1], "/// `one two three` end")

    def test_no_line_starts_as_a_list(self) -> None:
        lines = comment("", "a " + "x" * 93 + " - y")
        self.assertEqual(lines, ["/// a", "/// " + "x" * 93 + " -", "/// y"])

    def test_a_backslash_at_the_end_stops_the_emitter(self) -> None:
        with self.assertRaisesRegex(ValueError, "after the backslash"):
            comment("", "x \\")


class NameTest(unittest.TestCase):
    """Names in C++."""

    def test_snake_case(self) -> None:
        for name, expected in (
            ("bulkAssign", "bulk_assign"),
            ("ApiKeyRead", "api_key_read"),
            ("NOT_FOUND", "not_found"),
            ("not-found", "not_found"),
            ("env_id", "env_id"),
        ):
            self.assertEqual(names.snake(name), expected)

    def test_a_word_of_cpp_gets_a_line_at_its_end(self) -> None:
        for word in ("delete", "bool", "constinit", "near", "stdin", "DELETE", "ERRNO"):
            self.assertEqual(names.identifier(word), f"{word.lower()}_")
        self.assertEqual(names.identifier("deleted"), "deleted")

    def test_a_method_is_called_remove_in_place_of_delete(self) -> None:
        self.assertEqual(names.method("delete"), "remove")
        self.assertEqual(names.method("bulkDelete"), "bulk_delete")


if __name__ == "__main__":
    unittest.main()
