"""What each C++ sample of the documents has to do. `samples_test.py` runs them."""

from collections.abc import Mapping, Sequence
from dataclasses import dataclass, field
from typing import Any

from stand_in import Reply, Turns

FACTS = "/v2/facts/p/e"
SCHEMA = "/v2/schema/p/e"

ALLOW = {"allow": True}
DENY = {"allow": False}


@dataclass(frozen=True)
class Case:
    """How to run a sample, and what it has to do."""

    # The whole output, also that for errors. A time such as `12 ms` can be any.
    output: str = ""
    # Each request, such as `GET /v2/x` or that with its body, without the one for the scope.
    requests: Sequence[str | tuple[str, Any]] = ()
    # What the server knows, as `stand_in.reply_to` takes it.
    answers: Mapping[str, Any] = field(default_factory=dict)
    # Headers that one of the requests has.
    headers: Mapping[str, str] = field(default_factory=dict)
    # Code that uses the sample, if the sample only declares something.
    call: str = ""


def check_body(user: Any, action: str, key: str | None, tenant: str, **more: Any) -> Any:
    """Returns the body of a check of a document. `more` has further fields of the resource."""
    resource: dict[str, Any] = {"type": "document", "tenant": tenant, "context": {"tenant": tenant}}
    if key:
        resource["key"] = key
    resource |= more
    return {
        "user": {"key": user} if isinstance(user, str) else user,
        "action": action,
        "resource": resource,
    }


ALICE_READS = ("POST /allowed", check_body("alice", "read", None, "default"))
MAY_READ = 'may_read(client, "alice", permit::Resource("document", "report-7"))'
TWO_USERS = [
    {"key": "alice", "email": "alice@example.com"},
    {"key": "bob", "email": None},
]
SAFE_CHECK = Case(
    call=f"std::cout << {MAY_READ};",
    answers={"POST /allowed": Reply(403, {"detail": "wrong key"})},
    requests=["POST /allowed"],
    output="No access, because the check failed: check: status 403: wrong key. Check that the PDP "
    "runs with the same API key as this client\n0",
)
ALICE_IN_FINANCE = {"key": "alice", "attributes": {"department": "finance"}}

COPY = "/v2/projects/shop/envs/staging/copy/async"

# By the page, the heading, and the number of the sample under it. In a header, the heading is the
# name of the class or the method.
CASES: dict[tuple[str, str, int], Case] = {
    ("README.md", "Check your first permission", 1): Case(
        output="Allowed\n", requests=[ALICE_READS]
    ),
    ("README.md", "Check your first permission", 2): Case(call='make_client("a-key").close();'),
    ("README.md", "Permission checks", 1): Case(
        output="Alice may read the report\n",
        requests=[
            (
                "POST /allowed",
                check_body(ALICE_IN_FINANCE, "read", "report-7", "acme")
                | {"context": {"ip": "192.0.2.7"}},
            )
        ],
    ),
    ("README.md", "When a call fails", 1): SAFE_CHECK,
    ("README.md", "When a call fails", 2): Case(),
    ("README.md", "Users and roles", 1): Case(
        output="Welcome!\n",
        requests=[
            (
                f"PUT {FACTS}/users/alice",
                {"key": "alice", "email": "alice@example.com", "first_name": "Alice"},
            ),
            (f"POST {FACTS}/users/alice/roles", {"role": "viewer", "tenant": "default"}),
        ],
    ),
    ("README.md", "Users and roles", 2): Case(
        requests=[(f"PATCH {FACTS}/users/alice", {"first_name": "Ann", "last_name": None})]
    ),
    ("README.md", "Users and roles", 3): Case(
        output="alice: alice@example.com\nbob: no email\n",
        answers={f"GET {FACTS}/users": TWO_USERS},
        requests=[
            f"GET {FACTS}/users?page=1&per_page=100",
            f"GET {FACTS}/users?page=2&per_page=100",
        ],
    ),
    ("README.md", "Tests of your application", 1): Case(
        call='std::cout << PermitAccess(client).may_read("alice", "report-7")\n'
        '          << FixedAccess(false).may_read("alice", "report-7");',
        output="10",
        requests=[("POST /allowed", check_body("alice", "read", "report-7", "acme"))],
    ),
    ("docs/getting-started.md", "1. Make the project", 1): Case(
        output="alice reads report-7\nbob may not read report-7\n",
        answers={"POST /allowed": Turns([ALLOW, DENY])},
        requests=[
            ("POST /allowed", check_body("alice", "read", "report-7", "default")),
            ("POST /allowed", check_body("bob", "read", "report-7", "default")),
        ],
    ),
    ("docs/getting-started.md", "3. Create the policy", 1): Case(
        requests=[
            (
                f"POST {SCHEMA}/resources",
                {"key": "document", "name": "Document", "actions": {"read": {"name": "Read"}}},
            ),
            (
                f"POST {SCHEMA}/roles",
                {"key": "viewer", "name": "Viewer", "permissions": ["document:read"]},
            ),
            (f"PUT {FACTS}/users/alice", {"key": "alice"}),
            (f"POST {FACTS}/users/alice/roles", {"role": "viewer", "tenant": "default"}),
        ],
    ),
    ("docs/checks.md", "One object", 1): Case(
        output="Alice may read the report\n",
        requests=[
            (
                "POST /allowed",
                check_body(
                    ALICE_IN_FINANCE,
                    "read",
                    "report-7",
                    "acme",
                    attributes={"classification": "internal"},
                )
                | {"context": {"ip": "192.0.2.7"}},
            )
        ],
    ),
    ("docs/checks.md", "A list of objects", 1): Case(
        output="Budget\n",
        answers={"POST /allowed/bulk": [ALLOW, DENY]},
        requests=[
            (
                "POST /allowed/bulk",
                [check_body("alice", "read", key, "acme") for key in ("report-7", "report-8")],
            )
        ],
    ),
    ("docs/checks.md", "Different checks with one request", 1): Case(
        output="read: 1, delete: 0\n",
        answers={"POST /allowed/bulk": [ALLOW, DENY]},
        requests=[
            (
                "POST /allowed/bulk",
                [check_body("alice", what, "report-7", "default") for what in ("read", "delete")],
            )
        ],
    ),
    ("docs/checks.md", "What a user may do", 1): Case(
        output="__tenant:acme: document:read\n",
        answers={"POST /user-permissions": {"__tenant:acme": {"permissions": ["document:read"]}}},
        requests=[("POST /user-permissions", {"user": {"key": "alice"}, "tenants": ["acme"]})],
    ),
    ("docs/checks.md", "The tenants of a user", 1): Case(
        output="a role in acme\nmay read in acme\n",
        answers={
            "POST /user-tenants": [{"key": "acme", "attributes": {}}],
            "POST /allowed/all-tenants": [{"allow": True, "tenant": {"key": "acme"}}],
        },
        requests=[
            ("POST /user-tenants", {"user": {"key": "alice"}}),
            "POST /allowed/all-tenants",
        ],
    ),
    ("docs/checks.md", "Who may do something", 1): Case(
        output="alice by document#viewer\n",
        answers={
            "POST /authorized_users": {
                "users": {
                    "alice": [
                        {
                            "user": "alice",
                            "tenant": "acme",
                            "resource": "document:report-7",
                            "role": "document#viewer",
                        }
                    ]
                }
            }
        },
        requests=["POST /authorized_users"],
    ),
    ("docs/checks.md", "An HTTP request", 1): Case(
        output="No access\n",
        answers={"POST /allowed_url": DENY},
        requests=[
            (
                "POST /allowed_url",
                {
                    "user": {"key": "alice"},
                    "http_method": "GET",
                    "url": "https://app.example.com/documents/report-7",
                    "tenant": "acme",
                },
            )
        ],
    ),
    ("docs/checks.md", "The role assignments of the PDP", 1): Case(
        output="alice is viewer\n",
        answers={"GET /local/role_assignments": [{"user": "alice", "role": "viewer"}]},
        requests=[
            "GET /local/role_assignments?page=1&per_page=100&tenant=acme",
            "GET /local/role_assignments?page=2&per_page=100&tenant=acme",
        ],
    ),
    ("docs/checks.md", "AuthZEN", 1): Case(
        output="Alice may read the report\n",
        requests=[
            (
                "POST /access/v1/evaluation",
                {
                    "subject": {"type": "user", "id": "alice"},
                    "action": {"name": "read"},
                    "resource": {
                        "type": "document",
                        "id": "report-7",
                        "properties": {"tenant": "acme"},
                    },
                },
            )
        ],
    ),
    ("docs/users-and-roles.md", "Save a user when they log in", 1): Case(
        output="alice is new\n", requests=[f"PUT {FACTS}/users/alice"]
    ),
    ("docs/users-and-roles.md", "Give a role in a tenant", 1): Case(
        output="viewer in acme\n",
        answers={
            f"GET {FACTS}/role_assignments": [{"user": "alice", "role": "viewer", "tenant": "acme"}]
        },
        requests=[
            (f"POST {FACTS}/tenants", {"key": "acme", "name": "Acme Inc."}),
            (f"POST {FACTS}/users/alice/roles", {"role": "viewer", "tenant": "acme"}),
            f"GET {FACTS}/role_assignments?page=1&per_page=1000&user=alice",
            f"GET {FACTS}/role_assignments?page=2&per_page=1000&user=alice",
        ],
    ),
    ("docs/users-and-roles.md", "Give a role in a tenant", 2): Case(
        requests=[(f"DELETE {FACTS}/users/alice/roles", {"role": "viewer", "tenant": "acme"})]
    ),
    ("docs/users-and-roles.md", "Many at once", 1): Case(
        requests=[
            (
                f"POST {FACTS}/role_assignments/bulk?missing_user_policy=fail",
                [{"role": "viewer", "user": user, "tenant": "acme"} for user in ("alice", "bob")],
            )
        ],
    ),
    ("docs/users-and-roles.md", "Resources and roles in code", 1): Case(
        requests=[
            (
                f"POST {SCHEMA}/resources",
                {
                    "key": "invoice",
                    "name": "Invoice",
                    "actions": {"read": {"name": "Read"}, "pay": {"name": "Pay"}},
                },
            ),
            (
                f"POST {SCHEMA}/roles",
                {"key": "accountant", "name": "Accountant", "permissions": ["invoice:read"]},
            ),
            (f"POST {SCHEMA}/roles/accountant/permissions", {"permissions": ["invoice:pay"]}),
        ],
    ),
    ("docs/users-and-roles.md", "Attributes", 1): Case(
        output="level 3\n",
        requests=[
            (
                f"PUT {FACTS}/users/alice",
                {
                    "key": "alice",
                    "attributes": {
                        "level": 3,
                        "teams": ["finance", "audit"],
                        "address": {"country": "NL"},
                    },
                },
            )
        ],
    ),
    ("docs/users-and-roles.md", "Another project or environment", 1): Case(
        output="alice\n", requests=["GET /v2/facts/my-project/staging/users/alice"]
    ),
    ("docs/users-and-roles.md", "Personal data and secrets", 1): Case(
        output="UserCreate{key=alice, email=[REDACTED]}\n"
    ),
    ("docs/users-and-roles.md", "Personal data and secrets", 2): Case(
        requests=[("POST /v2/auth/elements_login_as", {"user_id": "alice", "tenant_id": "acme"})]
    ),
    ("docs/errors.md", "No decision means no access", 1): SAFE_CHECK,
    ("docs/errors.md", "The exceptions", 1): Case(
        call='std::cout << find_user(client, "alice").has_value();',
        answers={f"GET {FACTS}/users/alice": Reply(404, {"message": "no such user"})},
        requests=[f"GET {FACTS}/users/alice"],
        output="0",
    ),
    ("docs/errors.md", "What an error of the API says", 1): Case(
        answers={
            f"POST {FACTS}/users": Reply(
                422,
                {
                    "detail": [
                        {
                            "loc": ["body", "email"],
                            "msg": "not a valid email address",
                            "type": "value_error",
                        }
                    ]
                },
            )
        },
        requests=[
            (f"POST {FACTS}/users", {"key": "alice", "email": "alice at example"}),
        ],
        output="body.email: not a valid email address\n",
    ),
    ("docs/errors.md", "Time limits", 1): Case(output="Allowed\n", requests=[ALICE_READS]),
    ("docs/errors.md", "Cancel a call", 1): Case(
        output="No decision\n", answers={"POST /allowed": Reply(200, ALLOW, delay=2)}
    ),
    ("docs/errors.md", "Repeats", 1): Case(),
    ("docs/settings.md", "Settings", 1): Case(),
    ("docs/settings.md", "One client for the application", 1): Case(
        call='std::cout << Reports(client).may_open("alice", "report-7");',
        output="1",
        requests=[("POST /allowed", check_body("alice", "read", "report-7", "default"))],
    ),
    ("docs/settings.md", "One client for the application", 2): Case(
        output="project p, environment e\n"
    ),
    ("docs/settings.md", "Project and environment", 1): Case(
        output="alice\n", requests=["GET /v2/facts/my-project/staging/users/alice"]
    ),
    ("docs/settings.md", "Default tenant", 1): Case(output="A tenant is missing\n"),
    ("docs/settings.md", "Proxies and certificates", 1): Case(),
    ("docs/settings.md", "Proxies and certificates", 2): Case(),
    ("docs/lists.md", "One page", 1): Case(
        output="alice\nbob\n2 of 2\n",
        answers={f"GET {FACTS}/users": TWO_USERS},
        requests=[f"GET {FACTS}/users?page=1&per_page=50&role=viewer"],
    ),
    ("docs/lists.md", "All pages", 1): Case(
        output="alice: alice@example.com\nbob: no email\n",
        answers={f"GET {FACTS}/users": TWO_USERS},
        requests=[
            f"GET {FACTS}/users?page=1&per_page=100",
            f"GET {FACTS}/users?page=2&per_page=100",
        ],
    ),
    ("docs/lists.md", "All pages", 2): Case(
        output="2 users\n",
        answers={f"GET {FACTS}/users": TWO_USERS},
        requests=[
            f"GET {FACTS}/users?page=1&per_page=100",
            f"GET {FACTS}/users?page=2&per_page=100",
        ],
    ),
    ("docs/lists.md", "Filters", 1): Case(
        output="alice is viewer\n",
        answers={
            f"GET {FACTS}/role_assignments": [{"user": "alice", "role": "viewer", "tenant": "acme"}]
        },
        requests=[
            f"GET {FACTS}/role_assignments?page={page}&per_page=1000"
            "&role=viewer&role=editor&tenant=acme"
            for page in (1, 2)
        ],
    ),
    ("docs/null-and-not-set.md", "In a request", 1): Case(
        requests=[(f"PATCH {FACTS}/users/alice", {"first_name": "Ann", "last_name": None})]
    ),
    ("docs/null-and-not-set.md", "A value that may be missing", 1): Case(output="0 1\n"),
    ("docs/null-and-not-set.md", "In a reply", 1): Case(
        output="no email\n",
        answers={f"GET {FACTS}/users/alice": {"email": None}},
        requests=[f"GET {FACTS}/users/alice"],
    ),
    ("docs/null-and-not-set.md", "In a reply", 2): Case(
        output="0 permissions\n",
        answers={f"GET {SCHEMA}/roles/editor": {"permissions": None}},
        requests=[f"GET {SCHEMA}/roles/editor"],
    ),
    ("docs/null-and-not-set.md", "In attributes", 1): Case(
        requests=[
            (
                f"PUT {FACTS}/users/alice",
                {"key": "alice", "attributes": {"manager": None, "level": 3}},
            )
        ]
    ),
    ("docs/logging.md", "Logging", 1): Case(
        output="debug: check POST /allowed 200 12 ms attempt 1\nAllowed\n", requests=[ALICE_READS]
    ),
    ("docs/logging.md", "The line of a request", 1): Case(
        output="get_api_key_scope GET /v2/api-key/scope 200 40 ms attempt 1\n"
        "get_user GET /v2/facts/{proj_id}/{env_id}/users/{user_id} 503 21 ms attempt 1\n"
        "get_user GET /v2/facts/{proj_id}/{env_id}/users/{user_id} 200 35 ms attempt 2\n",
        answers={f"GET {FACTS}/users/alice": Turns([Reply(503), {}])},
        requests=[f"GET {FACTS}/users/alice", f"GET {FACTS}/users/alice"],
    ),
    ("docs/logging.md", "Secrets and personal data", 1): Case(
        output="read the user alice\n", requests=[f"GET {FACTS}/users/alice"]
    ),
    ("docs/facts-through-the-pdp.md", "Facts through the PDP", 1): Case(
        output="Allowed\n",
        requests=[
            ("POST /facts/users/alice/roles", {"role": "viewer", "tenant": "default"}),
            ALICE_READS,
        ],
        headers={"X-Wait-Timeout": "5", "X-Timeout-Policy": "fail"},
    ),
    ("docs/facts-through-the-pdp.md", "How long it waits", 1): Case(
        requests=[("PUT /facts/users/alice", {"key": "alice"})],
        headers={"X-Wait-Timeout": "10"},
    ),
    ("include/permit/checks.h", "Resource", 1): Case(),
    ("include/permit/checks.h", "User", 1): Case(),
    ("include/permit/checks.h", "UserPermissionsQuery", 1): Case(),
    ("include/permit/client.h", "Client", 1): Case(),
    ("include/permit/client.h", "bulk_check", 1): Case(
        answers={"POST /allowed/bulk": [ALLOW, DENY]},
        requests=[
            (
                "POST /allowed/bulk",
                [check_body("alice", what, "report-7", "default") for what in ("read", "delete")],
            )
        ],
    ),
    ("include/permit/client.h", "check", 1): Case(
        output="Here is the report\n",
        requests=[("POST /allowed", check_body("alice", "read", "report-7", "acme"))],
    ),
    ("include/permit/errors.h", "Error", 1): Case(
        output="There is no such user",
        answers={f"GET {FACTS}/users/alice": Reply(404, {"message": "no such user"})},
        requests=[f"GET {FACTS}/users/alice"],
    ),
    ("include/permit/json.h", "Json", 1): Case(),
    ("include/permit/page.h", "Paged", 1): Case(
        output="alice\nbob\n",
        answers={f"GET {FACTS}/users": TWO_USERS},
        requests=[
            f"GET {FACTS}/users?page=1&per_page=100",
            f"GET {FACTS}/users?page=2&per_page=100",
        ],
    ),
    ("include/permit/services/auth_zen.h", "evaluation", 1): Case(
        requests=[
            (
                "POST /access/v1/evaluation",
                {
                    "subject": {"type": "user", "id": "john"},
                    "action": {"name": "read"},
                    "resource": {
                        "type": "document",
                        "id": "budget",
                        "properties": {"tenant": "acme"},
                    },
                },
            )
        ],
    ),
    ("include/permit/services/environments.h", "start_copy", 1): Case(
        answers={f"POST {COPY}": {"status": "processing", "task_id": "task-1"}},
        requests=[
            (f"POST {COPY}", {"target_env": {"new": {"key": "test", "name": "Test"}}}),
            f"GET {COPY}/task-1/result?wait=20",
        ],
    ),
    ("include/permit/services/users.h", "all", 1): Case(
        output="alice alice@example.com\nbob no email\n",
        answers={f"GET {FACTS}/users": TWO_USERS},
        requests=[
            f"GET {FACTS}/users?page=1&per_page=100",
            f"GET {FACTS}/users?page=2&per_page=100",
        ],
    ),
    ("include/permit/services/users.h", "assign_role", 1): Case(
        requests=[(f"POST {FACTS}/users/alice/roles", {"role": "viewer", "tenant": "acme"})]
    ),
    ("include/permit/services/users.h", "list", 1): Case(
        output="alice\nbob\n",
        answers={f"GET {FACTS}/users": TWO_USERS},
        requests=[f"GET {FACTS}/users?page=1&per_page=50&role=viewer"],
    ),
    ("include/permit/services/users.h", "sync", 1): Case(
        output="alice is new\n",
        requests=[(f"PUT {FACTS}/users/alice", {"key": "alice", "email": "alice@example.com"})],
    ),
}

# More answers for the programs in examples/, for those that need them.
EXAMPLES: dict[str, Mapping[str, Any]] = {
    # The example asks for this one after it deleted it.
    "resource_instances": {f"GET {FACTS}/resource_instances/document:report-8": Reply(404)},
}
