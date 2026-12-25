"""Tests what the fields of an object become."""

import unittest
from typing import Any

from small_ir import TEXT, enum, field, files, model, operation, part

_ONE_OR_MORE = {
    "kind": "union",
    "name": None,
    "options": [TEXT, {"kind": "list", "items": TEXT}],
}
_CREDENTIAL = {
    "kind": "union",
    "name": "ProxyConfigSecret",
    "options": [{"kind": "map", "values": TEXT}, TEXT],
}


def _struct(*models: dict[str, Any], name: str = "Pet") -> str:
    return part(files(*models)["objects.h"], f"struct {name} ")


def _statements(*models: dict[str, Any], function: str) -> list[str]:
    lines = part(files(*models)["src/generated/codecs.cpp"], function).splitlines()
    return [line.strip() for line in lines if '"' in line and '"Pet")' not in line]


def _writes(*models: dict[str, Any]) -> list[str]:
    return _statements(*models, function="Json Codec<Pet>::write(")


def _reads(*models: dict[str, Any]) -> list[str]:
    return _statements(*models, function="Pet Codec<Pet>::read(")


class RequestTest(unittest.TestCase):
    """A model that is only sent."""

    def test_a_required_argument_stands_first_and_goes_into_the_constructor(self) -> None:
        pet = model(
            "Pet",
            "request",
            field("age", {"kind": "integer"}),
            field("name", required=True),
            required_arguments=["name"],
        )
        self.assertEqual(
            _struct(pet),
            "struct Pet {\n"
            "  /// Takes the fields that the API needs.\n"
            "  explicit Pet(std::string name_value) : name(std::move(name_value)) {}",
        )
        text = files(pet)["objects.h"]
        self.assertLess(
            text.index("  std::string name;"), text.index("  Field<std::int64_t> age{};")
        )
        self.assertNotIn("Pet() = default;", text)
        self.assertEqual(
            _writes(pet), ['out.add("age", value.age);', 'out.add("name", value.name);']
        )
        self.assertNotIn("read(", files(pet)["src/generated/codecs.h"])

    def test_the_constructor_takes_the_arguments_in_the_order_of_the_ir(self) -> None:
        pet = model(
            "Pet",
            "request",
            field("a_flag", {"kind": "boolean"}, required=True),
            field("status", {"kind": "enum", "name": "PetStatus"}, required=True),
            field("the_name_that_the_owner_gave_to_it", required=True),
            required_arguments=["status", "the_name_that_the_owner_gave_to_it", "a_flag"],
        )
        self.assertIn(
            "  Pet(PetStatus status_value, std::string the_name_that_the_owner_gave_to_it_value,\n"
            "      bool a_flag_value)\n"
            "      : status(std::move(status_value)),\n"
            "        the_name_that_the_owner_gave_to_it("
            "std::move(the_name_that_the_owner_gave_to_it_value)),\n"
            "        a_flag(a_flag_value) {}",
            _struct(enum("PetStatus", "request", "new"), pet),
        )

    def test_an_argument_that_is_a_flag_takes_only_a_bool(self) -> None:
        pet = model(
            "Pet",
            "request",
            field("name", required=True),
            field("tame", {"kind": "boolean"}, required=True),
            required_arguments=["name", "tame"],
        )
        self.assertIn(
            "  /// Does not compile: `tame` takes only a bool.\n"
            "  template <class T, std::enable_if_t<!std::is_same_v<T, bool>, int> = 0>\n"
            "  Pet(std::string name_value, T tame_value) = delete;",
            _struct(pet),
        )

    def test_no_argument_has_a_name_that_is_reserved(self) -> None:
        pet = model(
            "Pet", "request", field("operator", required=True), required_arguments=["operator"]
        )
        self.assertIn(
            "  explicit Pet(std::string operator_value) : operator_(std::move(operator_value)) {}",
            _struct(pet),
        )

    def test_two_flags_as_arguments_stop_the_emitter(self) -> None:
        flags = [field(name, {"kind": "boolean"}, required=True) for name in "ab"]
        with self.assertRaisesRegex(ValueError, "Pet has more than one flag as an argument"):
            files(model("Pet", "request", *flags, required_arguments=["a", "b"]))

    def test_only_a_field_that_can_be_cleared_takes_null(self) -> None:
        pet = model("Pet", "request", field("a"), field("b", nullable=True, clears=True))
        self.assertIn("  Field<std::string> a{};", _struct(pet))
        self.assertIn("`nullptr` clears it.\n  ClearableField<std::string> b{};", _struct(pet))
        self.assertEqual(_writes(pet), ['out.add("a", value.a);', 'out.add("b", value.b);'])

    def test_a_required_field_that_can_be_null_is_always_sent(self) -> None:
        pet = model("Pet", "request", field("a", required=True, nullable=True))
        self.assertIn("Sent as null if it is not set.\n  Field<std::string> a{};", _struct(pet))
        self.assertEqual(_writes(pet), ['out.add_or_null("a", value.a);'])

    def test_a_required_field_that_can_be_cleared_has_to_be_set(self) -> None:
        pet = model("Pet", "request", field("a", required=True, nullable=True, clears=True))
        self.assertIn("The call throws std::invalid_argument if it is not set:", _struct(pet))
        self.assertEqual(_writes(pet), ['out.add_required("a", value.a);'])

    def test_a_text_that_says_what_is_sent_is_enough(self) -> None:
        text = "Leave it out for a stray. The SDK then sends null."
        pet = model("Pet", "request", field("a", required=True, nullable=True, doc=text))
        self.assertIn(f"  /// {text}\n  Field<std::string> a{{}};", _struct(pet))

    def test_a_key_that_is_blank_is_refused_before_it_is_written(self) -> None:
        blank: dict[str, Any] = {"refuses": ["blank"]}
        null: dict[str, Any] = {"nullable": True}
        pet = model(
            "Pet",
            "request",
            field("a", required=True, **blank),
            field("b", **blank, **null),
            field("c", required=True, **blank, **null),
            field("d", required=True, clears=True, **blank, **null),
            required_arguments=["a"],
        )
        says = "A blank one throws std::invalid_argument."
        self.assertEqual(files(pet)["objects.h"].count(says), 4)
        self.assertEqual(
            _writes(pet),
            [
                'out.require_text("a", value.a);',
                'out.add("a", value.a);',
                'out.require_text("b", value.b);',
                'out.add("b", value.b);',
                'out.require_text("c", value.c);',
                'out.add_or_null("c", value.c);',
                'out.require_text("d", value.d);',
                'out.add_required("d", value.d);',
            ],
        )

    def test_the_one_flag_that_the_api_needs_is_sent_as_false(self) -> None:
        flag = field("no_direct_roles_on_object", {"kind": "boolean"}, default=False)
        text = files(model("RoleDerivationSettings", "both", flag))
        self.assertIn("Sent as `false` if it is not set.", text["objects.h"])
        self.assertIn(
            'out.add_or("no_direct_roles_on_object", value.no_direct_roles_on_object, false);',
            text["src/generated/codecs.cpp"],
        )

    def test_a_default_is_only_a_sentence(self) -> None:
        pet = model("Pet", "request", field("kind", default="cat"), field("tags", default=[]))
        text = files(pet, operations=(operation("create", "Pet"),))["objects.h"]
        self.assertIn("If it is not set, the API takes `cat`.\n  Field<std::string> kind{};", text)
        self.assertIn("  /// The tags of the pet.\n  Field<std::string> tags{};", text)

    def test_a_change_does_not_name_a_default(self) -> None:
        pet = model("Pet", "request", field("kind", default="cat"))
        change = operation("update", "Pets", http_method="PATCH")
        pets = model("Pets", "request", field("all", {"kind": "list", "items": _named("Pet")}))
        self.assertNotIn("`cat`", files(pet, pets, operations=(change,))["objects.h"])

    def test_the_mechanism_of_a_proxy_comes_from_its_secret(self) -> None:
        mechanism = field("auth_mechanism", nullable=True, clears=True, default="Bearer")
        text = files(model("ProxyConfigCreate", "request", mechanism))["objects.h"]
        self.assertIn("If it is not set, the call sends the one of `secret`.", text)
        self.assertNotIn("`Bearer`", text)
        self.assertNotIn("`nullptr`", text)


class ReplyTest(unittest.TestCase):
    """A model that is only returned."""

    def test_a_required_field_has_to_be_there(self) -> None:
        pet = model("Pet", "reply", field("a", required=True))
        self.assertIn("  std::string a{};", _struct(pet))
        self.assertEqual(_reads(pet), ['in.required("a", value.a);'])
        self.assertNotIn("write(", files(pet)["src/generated/codecs.h"])

    def test_a_required_field_can_be_null(self) -> None:
        pet = model("Pet", "reply", field("a", required=True, nullable=True))
        self.assertIn("  std::optional<std::string> a{};", _struct(pet))
        self.assertEqual(_reads(pet), ['in.required_or_null("a", value.a);'])

    def test_another_field_can_be_empty(self) -> None:
        pet = model("Pet", "reply", field("a"), field("b", default=1, only_some_calls=True))
        self.assertIn("  std::optional<std::string> a{};", _struct(pet))
        self.assertIn("  std::optional<std::string> b{};", _struct(pet))
        self.assertEqual(_reads(pet), ['in.optional("a", value.a);', 'in.optional("b", value.b);'])

    def test_a_field_with_a_default_has_it(self) -> None:
        pet = model(
            "Pet",
            "reply",
            field("age", {"kind": "integer"}, default=7),
            field("alive", {"kind": "boolean"}, default=True, nullable=True),
            field("data", {"kind": "map", "values": {"kind": "any"}}, default={}),
            field("name", default=""),
            field("status", {"kind": "enum", "name": "PetStatus"}, default="IN_CARE"),
            field("tags", {"kind": "list", "items": TEXT}, default=[]),
        )
        struct = _struct(enum("PetStatus", "reply", "NEW", "IN_CARE"), pet)
        for line in (
            "std::int64_t age = 7;",
            "bool alive = true;",
            "JsonObject data{};",
            "std::string name{};",
            "PetStatus status = PetStatus::in_care;",
            "std::vector<std::string> tags{};",
        ):
            self.assertIn(f"  {line}\n", struct + "\n")
        reads = _reads(enum("PetStatus", "reply", "NEW", "IN_CARE"), pet)
        self.assertEqual({read.partition("(")[0] for read in reads}, {"in.defaulted"})

    def test_a_field_without_a_value_yet_claims_nothing(self) -> None:
        pet = model(
            "Pet",
            "reply",
            field("chip", secret=True, required=True),
            field("status", {"kind": "enum", "name": "PetStatus"}, required=True),
        )
        struct = _struct(enum("PetStatus", "reply", "new"), pet)
        self.assertIn('  Secret chip{""};', struct)
        self.assertIn('  PetStatus status{""};', struct)

    def test_a_default_that_has_no_form_here_stops_the_emitter(self) -> None:
        with self.assertRaisesRegex(ValueError, "no C\\+\\+ for the default"):
            files(model("Pet", "reply", field("tags", default=["a"])))


class BothDirectionsTest(unittest.TestCase):
    """A model that a request and a reply have."""

    def test_it_is_a_request_that_can_be_read(self) -> None:
        pet = model(
            "Pet",
            "both",
            field("name", required=True),
            field("note", nullable=True, clears=True),
            required_arguments=["name"],
        )
        struct = part(files(pet)["objects.h"], "struct Pet ")
        self.assertIn("  Pet() = default;", struct)
        self.assertIn("  explicit Pet(std::string name_value)", struct)
        self.assertIn("  std::string name{};", files(pet)["objects.h"])
        self.assertIn("  ClearableField<std::string> note{};", files(pet)["objects.h"])
        self.assertEqual(
            _reads(pet), ['in.required("name", value.name);', 'in.optional("note", value.note);']
        )
        self.assertEqual(
            _writes(pet), ['out.add("name", value.name);', 'out.add("note", value.note);']
        )


def _named(name: str) -> dict[str, str]:
    return {"kind": "model", "name": name}


class TypeTest(unittest.TestCase):
    """The types of the values."""

    def test_each_kind_has_a_type(self) -> None:
        toy = model("Toy", "request", field("a"))
        kinds: list[tuple[dict[str, Any], str]] = [
            (TEXT, "std::string"),
            ({"kind": "uuid"}, "std::string"),
            ({"kind": "integer"}, "std::int64_t"),
            ({"kind": "boolean"}, "bool"),
            ({"kind": "date-time"}, "Timestamp"),
            ({"kind": "any"}, "Json"),
            ({"kind": "map", "values": {"kind": "any"}}, "JsonObject"),
            ({"kind": "map", "values": {"kind": "boolean"}}, "std::map<std::string, bool>"),
            ({"kind": "list", "items": {"kind": "any"}}, "std::vector<Json>"),
            ({"kind": "list", "items": _named("Toy")}, "std::vector<Toy>"),
        ]
        for kind, expected in kinds:
            with self.subTest(expected):
                struct = _struct(toy, model("Pet", "request", field("a", kind)))
                self.assertIn(f"  Field<{expected}> a{{}};", struct)

    def test_a_credential_is_a_secret(self) -> None:
        self.assertIn(
            "  Field<Secret> a{};", _struct(model("Pet", "request", field("a", secret=True)))
        )

    def test_one_text_or_several_are_a_list(self) -> None:
        pet = model("Pet", "both", field("a", _ONE_OR_MORE, nullable=True, clears=True))
        self.assertIn("  ClearableField<std::vector<std::string>> a{};", _struct(pet))
        self.assertEqual(_reads(pet), ['read_texts(in, Where{"Pet", "a"}, value.a);'])
        self.assertEqual(_writes(pet), ['out.add("a", value.a);'])

    def test_the_credential_of_a_proxy_has_its_own_type(self) -> None:
        pet = model("Pet", "request", field("a", _CREDENTIAL, secret=True))
        self.assertIn("  Field<ProxyConfigSecret> a{};", _struct(pet))

    def test_an_unknown_type_stops_the_emitter(self) -> None:
        for kind in (
            {"kind": "number"},
            {"kind": "decimal"},
            {"kind": "union", "name": None, "options": [TEXT, {"kind": "boolean"}]},
            {"kind": "list", "items": {"kind": "number"}},
        ):
            with self.subTest(kind), self.assertRaisesRegex(ValueError, "^Pet.a: unknown type"):
                files(model("Pet", "request", field("a", kind)))
        with self.assertRaisesRegex(ValueError, "^Pet.a: a credential that is no text"):
            files(model("Pet", "request", field("a", {"kind": "integer"}, secret=True)))


class StopTest(unittest.TestCase):
    """What nobody decided yet stops the emitter."""

    def test_a_new_model_of_the_pdp(self) -> None:
        with self.assertRaisesRegex(ValueError, "Toy is a new model of the PDP. Write it by hand"):
            files(model("Toy", "reply", field("a"), spec="pdp-cloud"))

    def test_an_unknown_kind_of_model(self) -> None:
        with self.assertRaisesRegex(ValueError, "Pet is of the unknown kind tuple"):
            files(model("Pet", "reply", field("a"), kind="tuple"))

    def test_a_required_field_that_the_constructor_does_not_take(self) -> None:
        with self.assertRaisesRegex(ValueError, "Pet.a is required, but no argument"):
            files(model("Pet", "request", field("a", required=True)))

    def test_a_value_that_the_sdk_has_to_refuse(self) -> None:
        tags = {"kind": "list", "items": TEXT}
        for refused in (
            field("a", refuses=["colon"]),
            field("a", refuses=["blank", "empty"]),
            field("a", tags, refuses=["blank"]),
            field("a", secret=True, refuses=["blank"]),
        ):
            with self.assertRaisesRegex(ValueError, "Pet.a refuses a value"):
                files(model("Pet", "request", refused))

    def test_two_equal_names(self) -> None:
        with self.assertRaisesRegex(ValueError, "Pet would have the name b twice"):
            files(model("Pet", "request", field("a", sdk_name="b"), field("b")))

    def test_a_model_that_holds_itself(self) -> None:
        pet = model("Pet", "reply", field("toys", {"kind": "list", "items": _named("Toy")}))
        toy = model("Toy", "reply", field("owner", _named("Pet")))
        with self.assertRaisesRegex(ValueError, "Pet holds itself: Pet > Toy > Pet"):
            files(pet, toy)

    def test_a_model_that_is_not_generated(self) -> None:
        with self.assertRaisesRegex(ValueError, "User is no model that is generated"):
            files(
                model("Pet", "reply", field("owner", _named("User"))),
                model("User", "request", field("a"), spec="pdp-cloud"),
            )


class FileTest(unittest.TestCase):
    """The files with the objects."""

    def test_a_model_stands_after_those_that_it_holds(self) -> None:
        text = files(
            model("Ant", "reply", field("nest", _named("Nest"))),
            model("Bee", "reply", field("a")),
            model("Nest", "reply", field("place", {"kind": "list", "items": _named("Place")})),
            model("Place", "reply", field("a")),
        )["objects.h"]
        order = [line.split()[1] for line in text.splitlines() if line.startswith("struct ")]
        self.assertEqual(order, ["Place", "Nest", "Ant", "Bee"])

    def test_internal_models_and_those_of_the_pdp_are_not_written(self) -> None:
        written = files(
            model("Pet", "reply", field("a")),
            model("Hidden", "reply", field("a"), internal=True),
            model("User", "request", field("a"), spec="pdp-cloud"),
        )
        for path, text in written.items():
            with self.subTest(path):
                self.assertNotIn("Hidden", text)
                self.assertNotIn("User", text)

    def test_the_wire_keeps_the_name_that_the_sdk_changes(self) -> None:
        pet = model("Pet", "both", field("object", sdk_name="object_key"))
        self.assertIn("  Field<std::string> object_key{};", _struct(pet))
        self.assertEqual(_writes(pet), ['out.add("object", value.object_key);'])
        self.assertEqual(_reads(pet), ['in.optional("object", value.object_key);'])

    def test_it_is_compared_and_printed_field_by_field(self) -> None:
        pet = model(
            "Pet",
            "reply",
            field("chip", secret=True),
            field("name"),
            field("owner", redacted=True),
        )
        text = part(files(pet)["src/generated/text.cpp"], "bool operator==")
        self.assertEqual(
            text,
            "bool operator==(const Pet& left, const Pet& right) {\n"
            "  return left.chip == right.chip &&\n"
            "         left.name == right.name &&\n"
            "         left.owner == right.owner;\n"
            "}\n"
            "bool operator!=(const Pet& left, const Pet& right) {\n"
            "  return !(left == right);\n"
            "}\n"
            "std::ostream& operator<<(std::ostream& out, const Pet& value) {\n"
            '  return out << detail::ModelText("Pet")\n'
            '        .hide("chip", value.chip)\n'
            '        .add("name", value.name)\n'
            '        .hide("owner", value.owner)\n'
            "        .finish();\n"
            "}",
        )
        struct = _struct(pet)
        self.assertEqual(struct.count("Printed as `[REDACTED]`."), 2)

    def test_early_access_stands_in_the_text(self) -> None:
        text = files(model("Pet", "reply", field("a"), stage="early-access"))["objects.h"]
        self.assertIn(
            "/// About Pet.\n///\n/// Early access: it can change in any version.\nstruct Pet {",
            text,
        )

    def test_a_field_without_a_text_gets_one(self) -> None:
        integer = {"kind": "integer"}
        struct = _struct(
            model(
                "Pet",
                "reply",
                field("created_at", {"kind": "date-time"}, doc=""),
                field("owner_id", doc=""),
                field("toys", integer, doc="..."),
            )
        )
        self.assertIn("  /// When it was created.\n  std::optional<Timestamp> created_at", struct)
        self.assertIn("  /// The owner ID.\n  std::optional<std::string> owner_id", struct)
        self.assertIn("  /// The number of toys.\n  std::optional<std::int64_t> toys", struct)


class TestCodeTest(unittest.TestCase):
    """The code that turns JSON into arguments, and results into JSON."""

    def test_an_argument_is_read_field_by_field(self) -> None:
        pet = model(
            "Pet",
            "request",
            field("age", {"kind": "integer"}),
            field("object", sdk_name="object_key", required=True),
            required_arguments=["object"],
        )
        self.assertEqual(
            part(files(pet)["tests/generated/arguments.cpp"], "Pet Argument<Pet>::read"),
            "Pet Argument<Pet>::read(const nlohmann::json& json) {\n"
            '  FieldsOf in(json, "Pet");\n'
            "  Pet value(\n"
            '      in.required<std::string>("object"));\n'
            '  in.field("age", value.age);\n'
            "  in.finish();\n"
            "  return value;\n"
            "}",
        )
        self.assertNotIn("Pet", files(pet)["tests/generated/results.h"])

    def test_a_result_has_the_names_of_the_api(self) -> None:
        pet = model("Pet", "reply", field("age"), field("object", sdk_name="object_key"))
        self.assertEqual(
            part(files(pet)["tests/generated/results.cpp"], "nlohmann::json Returned<Pet>::write"),
            "nlohmann::json Returned<Pet>::write(const Pet& value) {\n"
            "  nlohmann::json object = nlohmann::json::object();\n"
            '  put(object, "age", value.age);\n'
            '  put(object, "object", value.object_key);\n'
            "  return object;\n"
            "}",
        )
        self.assertNotIn("Pet", files(pet)["tests/generated/arguments.h"])


if __name__ == "__main__":
    unittest.main()
