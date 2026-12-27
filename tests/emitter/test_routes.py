"""Tests the routes."""

import unittest

from small_ir import files, operation, part


def _routes(*operations: dict[str, object]) -> str:
    return files(operations=operations)["src/generated/routes.h"]


class RouteTest(unittest.TestCase):
    """The Route of an operation."""

    def test_it_has_everything_that_the_client_needs(self) -> None:
        create = operation(
            "create_pet",
            method="createOne",
            container_path="/pets",
            waits_for_sync=True,
            resend={"rule": "if_failed_or_conflict", "exceptions": []},
        )
        self.assertEqual(
            part(_routes(create), "/// pets"),
            "/// pets.createOne\n"
            "inline constexpr Route create_pet{\n"
            '    "create_pet", "POST",\n'
            '    "/v2/pets/{pet_id}",\n'
            '    "/pets",\n'
            "    Resend::if_failed_or_conflict, true, false};",
        )

    def test_a_route_can_be_of_the_container_only(self) -> None:
        text = _routes(operation("sync_pets", container_only="Only the PDP container has it."))
        self.assertIn('    "",\n    Resend::if_refused, false, true};', text)

    def test_routes_are_sorted_by_name(self) -> None:
        text = _routes(operation("b"), operation("a"))
        self.assertLess(text.index("Route a{"), text.index("Route b{"))

    def test_a_long_path_is_one_text_on_several_lines(self) -> None:
        path = "/v2" + "/a_long_part_of_a_path" * 7
        lines = part(_routes(operation("get_pet", path=path)), "/// pets").splitlines()
        texts = [line.strip() for line in lines if '"/' in line]
        self.assertGreater(len(texts), 1)
        self.assertEqual("".join(text.strip('",') for text in texts), path)
        self.assertEqual(
            [text.endswith(",") for text in texts], [False] * (len(texts) - 1) + [True]
        )
        self.assertLessEqual(max(map(len, lines)), 100)

    def test_a_rule_that_depends_on_the_body_stops_the_emitter(self) -> None:
        exceptions = [{"field": "a", "value": "b", "rule": "never"}]
        resend = {"rule": "if_refused", "exceptions": exceptions}
        with self.assertRaisesRegex(ValueError, "create_pet is sent again by a rule"):
            _routes(operation("create_pet", resend=resend))
        self.assertIn("Route assign_role{", _routes(operation("assign_role", resend=resend)))

    def test_two_operations_cannot_have_one_name(self) -> None:
        with self.assertRaisesRegex(ValueError, "routes.h would have the name get_pet twice"):
            _routes(operation("get_pet"), operation("get_pet"))


if __name__ == "__main__":
    unittest.main()
